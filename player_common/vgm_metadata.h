/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UZE_PLAYER_VGM_METADATA_H
#define UZE_PLAYER_VGM_METADATA_H
#include <stdint.h>

/* Reader addresses are absolute; offsets within VGM/GD3 remain file-relative.
 * Release any persistent SPI sequential read before calling this interface. */
typedef uint8_t (*VgmMetadataRead8)(uint32_t address);
enum {
    VGM_GD3_TRACK_EN = 0, VGM_GD3_TRACK_JA = 1,
    VGM_GD3_GAME_EN = 2, VGM_GD3_GAME_JA = 3,
    VGM_GD3_SYSTEM_EN = 4, VGM_GD3_SYSTEM_JA = 5,
    VGM_GD3_AUTHOR_EN = 6, VGM_GD3_AUTHOR_JA = 7,
    VGM_GD3_DATE = 8, VGM_GD3_CREATOR = 9, VGM_GD3_NOTES = 10
};

static inline uint32_t VgmMetadataRead32(VgmMetadataRead8 read8, uint32_t pos){
    uint32_t value = read8(pos);
    value |= (uint32_t)read8(pos + 1UL) << 8;
    value |= (uint32_t)read8(pos + 2UL) << 16;
    value |= (uint32_t)read8(pos + 3UL) << 24;
    return value;
}

/* Returns the displayed length, or zero for absent/invalid/empty metadata.
 * Output is always terminated when capacity > 0. UTF-16LE code units outside
 * the printable ASCII tile font become '?'; long fields are truncated. */
static inline uint8_t VgmGd3ReadField(VgmMetadataRead8 read8,
        uint32_t base, uint32_t size, uint8_t field, char *out, uint8_t capacity){
    uint32_t pos, bytes;
    uint8_t length = 0;
    if(!capacity) return 0;
    out[0] = 0;
    if(size < 0x20UL || size > UINT32_MAX - base || field > VGM_GD3_NOTES)
        return 0;
    if(VgmMetadataRead32(read8, base) != 0x206D6756UL) return 0; /* Vgm */
    pos = VgmMetadataRead32(read8, base + 0x14UL);
    if(!pos || pos > size - 0x20UL) return 0;
    pos += 0x14UL;
    if(VgmMetadataRead32(read8, base + pos) != 0x20336447UL) return 0; /* Gd3 */
    bytes = VgmMetadataRead32(read8, base + pos + 8UL);
    pos += 12UL;
    if(bytes > size - pos || (bytes & 1UL)) return 0;
    pos += base;
    while(bytes >= 2UL){
        uint8_t lo = read8(pos++);
        uint8_t hi = read8(pos++);
        bytes -= 2UL;
        if(field){
            if(!lo && !hi) field--;
        }else{
            if(!lo && !hi){ out[length] = 0; return length; }
            if(length == (uint8_t)(capacity - 1U)){
                out[length] = 0;
                return length;
            }
            out[length++] = (!hi && lo >= 32U && lo < 127U) ? (char)lo : '?';
        }
    }
    out[0] = 0; /* Unterminated field: let the caller use its filename fallback. */
    return 0;
}
#endif
