/* SPDX-License-Identifier: GPL-3.0-or-later
 * Unpack a gzip file (.VGZ) inside the SPI RAM. Include once, like vgm_metadata.h.
 *
 * The packed file is moved to the top of the RAM and unpacked from there to its
 * base, so the unpacked part itself serves as deflate's 32 KB window.
 *
 * VGZ_PROGRESS(kb), if defined, is called every 8 KB with what is left to do. */
#ifndef VGZ_UNPACK_H
#define VGZ_UNPACK_H
#include <string.h>
#define VGZ_OK      0       /* unpacked, or was not packed */
#define VGZ_BAD     1
#define VGZ_TOO_BIG 2
#define VGZ_WORK_BYTES sizeof(VgzWork)

typedef struct {
    uint32_t in, end;       /* next packed byte to fetch, end of the packed data */
    uint32_t base, out;     /* where the output starts, and goes next */
    uint32_t stop;          /* where the output will end */
    uint16_t lcount[16];    /* codes of each length: literals and lengths */
    uint16_t dcount[16];    /* ... distances */
    uint8_t  lsym[288], lsym_hi[36], dsym[30];
    uint8_t  ibuf[48], obuf[32];
    uint8_t  ipos, ilen, olen, bits, nbits, err;
} VgzWork;

static void VgzRam(uint32_t at, uint8_t *p, uint8_t n, uint8_t write){
    while(n){
        uint16_t left = 0 - (uint16_t)at;
        uint8_t c = left && left < n ? left : n;
        if(write) SpiRamWriteFrom((uint8_t)(at>>16), (uint16_t)at, p, c);
        else SpiRamReadInto((uint8_t)(at>>16), (uint16_t)at, p, c);
        at += c; p += c; n -= c;
    }
}
static __attribute__((noinline)) uint8_t VgzByte(VgzWork *w){
    if(w->ipos == w->ilen){
        uint32_t left = w->end - w->in;
        if(!left){ w->err = VGZ_BAD; return 0; }
        w->ilen = left < sizeof(w->ibuf) ? left : sizeof(w->ibuf);
        w->ipos = 0;
        VgzRam(w->in, w->ibuf, w->ilen, 0);
        w->in += w->ilen;
    }
    return w->ibuf[w->ipos++];
}
static inline uint8_t VgzBit(VgzWork *w){
    if(!w->nbits){ w->bits = VgzByte(w); w->nbits = 8; }
    uint8_t b = w->bits & 1;
    w->bits >>= 1; w->nbits--;
    return b;
}
static __attribute__((noinline)) uint16_t VgzBits(VgzWork *w, uint8_t n){
    uint16_t v = 0, m = 1;
    while(n--){ if(VgzBit(w)) v |= m; m <<= 1; }
    return v;
}
static __attribute__((noinline)) void VgzFlush(VgzWork *w){
    if(w->out + w->olen > w->in){ w->err = VGZ_TOO_BIG; w->olen = 0; return; }/* not over what is still packed */
    VgzRam(w->out, w->obuf, w->olen, 1);
    w->out += w->olen; w->olen = 0;
#ifdef VGZ_PROGRESS
    if(!((uint16_t)w->out & 0x1FFF)) VGZ_PROGRESS((w->stop - w->out)>>10);
#endif
}
static inline void VgzPut(VgzWork *w, uint8_t c){
    w->obuf[w->olen++] = c;
    if(w->olen == sizeof(w->obuf)) VgzFlush(w);
}
/* Canonical code: a symbol's place in the table, by code length. at is the first
 * symbol of this length, rem how far the code is past the first code. The bits
 * are in locals, as this is where the time goes. */
static __attribute__((noinline)) uint16_t VgzSymbol(VgzWork *w, uint8_t dist){
    uint16_t rem = 0, at = 0, n;
    const uint16_t *count = (dist ? w->dcount : w->lcount) + 1;
    uint8_t len = 15, bits = w->bits, nbits = w->nbits;
    do{
        if(!nbits){ bits = VgzByte(w); nbits = 8; }
        rem <<= 1;
        if(bits & 1) rem |= 1;
        bits >>= 1; nbits--;
        n = *count++;
        if(rem < n){
            w->bits = bits; w->nbits = nbits;
            at += rem;
            if(dist) return w->dsym[at];
            n = w->lsym[at];
            if(w->lsym_hi[at>>3] >> (at&7) & 1) n |= 256;
            return n;
        }
        at += n; rem -= n;
    }while(--len);
    w->err = VGZ_BAD;
    return 0;
}
static __attribute__((noinline)) void VgzTable(VgzWork *w, const uint8_t *lens, uint16_t n, uint8_t dist){
    uint16_t at = 0, i, k;
    int32_t room = 1;
    if(!dist) memset(w->lsym_hi, 0, sizeof(w->lsym_hi));
    for(uint8_t len = 1; len < 16; len++){
        for(i = k = 0; i < n; i++) if(lens[i] == len){
            if(dist) w->dsym[at] = i;
            else{
                w->lsym[at] = i;
                if(i & 256) w->lsym_hi[at>>3] |= 1 << (at&7);
            }
            at++; k++;
        }
        if(dist) w->dcount[len] = k; else w->lcount[len] = k;
        room = room*2 - k;
        if(room < 0){ w->err = VGZ_BAD; return; }/* more codes than fit */
    }
}
static const uint8_t vgz_order[19] PROGMEM = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
static __attribute__((noinline)) void VgzTables(VgzWork *w, uint8_t fixed){
    uint8_t lens[320];/* only on the stack while the tables are made */
    uint16_t nl = 288, i = 0, all;
    uint8_t nd = 30;
    if(fixed){
        for(; i < 288; i++) lens[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
        for(; i < 318; i++) lens[i] = 5;
    }else{
        nl = VgzBits(w, 5) + 257; nd = VgzBits(w, 5) + 1;
        uint8_t n = VgzBits(w, 4) + 4;
        if(nl > 286 || nd > 30){ w->err = VGZ_BAD; return; }
        memset(lens, 0, 19);
        while(i < n) lens[pgm_read_byte(&vgz_order[i++])] = VgzBits(w, 3);
        VgzTable(w, lens, 19, 0);
        for(i = 0, all = nl + nd; i < all && !w->err; ){
            uint8_t s = VgzSymbol(w, 0), v = 0, rep;
            if(s < 16){ lens[i++] = s; continue; }
            if(s == 16){
                if(!i){ w->err = VGZ_BAD; return; }
                v = lens[i-1]; rep = 3 + VgzBits(w, 2);
            }else rep = s == 17 ? 3 + VgzBits(w, 3) : 11 + VgzBits(w, 7);
            if(i + rep > all){ w->err = VGZ_BAD; return; }
            while(rep--) lens[i++] = v;
        }
        if(w->err) return;
    }
    VgzTable(w, lens, nl, 0);
    VgzTable(w, lens + nl, nd, 1);
}
static void VgzCopy(VgzWork *w, uint16_t dist, uint16_t len){
    if(dist > w->out + w->olen - w->base){ w->err = VGZ_BAD; return; }
    while(len && !w->err){
        uint8_t c = sizeof(w->obuf) - w->olen;
        if(c > len) c = len;
        len -= c;
        if(dist > w->olen){/* starts in the RAM */
            uint16_t back = dist - w->olen;
            if(c > back){ len += c - back; c = back; }
            VgzRam(w->out - back, w->obuf + w->olen, c, 0);
            w->olen += c;
        }else while(c--){ w->obuf[w->olen] = w->obuf[w->olen - dist]; w->olen++; }
        if(w->olen == sizeof(w->obuf)) VgzFlush(w);
    }
}
static void VgzInflate(VgzWork *w){
    uint8_t last;
    do{
        last = VgzBit(w);
        uint8_t type = VgzBits(w, 2);
        if(type == 0){/* stored */
            w->nbits = 0;
            uint16_t n = VgzBits(w, 16);
            if((uint16_t)~n != VgzBits(w, 16)) w->err = VGZ_BAD;
            while(n-- && !w->err) VgzPut(w, VgzByte(w));
        }else if(type == 3) w->err = VGZ_BAD;
        else{
            VgzTables(w, type == 1);
            while(!w->err){
                uint16_t s = VgzSymbol(w, 0), len, d;
                uint8_t x;
                if(w->err || s == 256) break;
                if(s < 256){ VgzPut(w, s); continue; }
                s -= 257;
                if(s > 28){ w->err = VGZ_BAD; break; }
                /* lengths 3..258 and distances 1..32768: a step, then extra bits */
                if(s < 8) len = 3 + s;
                else if(s == 28) len = 258;
                else{ x = (s>>2) - 1; len = 3 + ((4 + (s&3)) << x) + VgzBits(w, x); }
                d = VgzSymbol(w, 1);
                if(d > 29){ w->err = VGZ_BAD; break; }
                if(d < 4) d++;
                else{ x = (d>>1) - 1; d = 1 + ((2 + (d&1)) << x) + VgzBits(w, x); }
                if(!w->err) VgzCopy(w, d, len);
            }
        }
    }while(!last && !w->err);
    if(!w->err) VgzFlush(w);
}
/* work: VGZ_WORK_BYTES of scratch. The file is at base, *size long; top is the
 * end of the RAM it may use. *size becomes the unpacked size, or for VGZ_TOO_BIG
 * the room it needs. */
static uint8_t VgzUnpack(void *work, uint32_t base, uint32_t *size, uint32_t top){
    VgzWork *w = work;
    uint8_t *b = work, flags, i;
    uint32_t n = *size, want, at;
    if(n < 18) return VGZ_OK;
    VgzRam(base, b, 4, 0);
    if(b[0] != 0x1F || b[1] != 0x8B) return VGZ_OK;
    if(b[2] != 8) return VGZ_BAD;
    flags = b[3];
    VgzRam(base + n - 4, (uint8_t *)&want, 4, 0);/* the unpacked size */
    if(want > top - base - 8){ *size = want + 8; return VGZ_TOO_BIG; }
    for(at = n; at; ){/* move up, last part first */
        uint8_t c = at < 128 ? at : 128;
        at -= c;
        VgzRam(base + at, b, c, 0);
        VgzRam(top - n + at, b, c, 1);
    }
    memset(w, 0, sizeof(*w));
    w->base = w->out = base; w->stop = base + want;
    w->in = top - n + 10; w->end = top - 8;
    if(flags & 4) for(at = VgzBits(w, 16); at && !w->err; at--) VgzByte(w);
    for(i = 8; i <= 16; i <<= 1)/* name, comment */
        if(flags & i) while(VgzByte(w) && !w->err);
    if(flags & 2) VgzBits(w, 16);
    if(!w->err) VgzInflate(w);
    if(w->err == VGZ_TOO_BIG) *size = want + n;
    if(w->err) return w->err;
    if(w->out - base != want) return VGZ_BAD;
    *size = want;
    return VGZ_OK;
}
#endif
