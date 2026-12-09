/* UNFS application file service v1; separate from the raw boot protocol.
 * GPL-3.0-or-later. All integers on the wire are little-endian. */
#ifndef UZENET_UNFS_PROTOCOL_H
#define UZENET_UNFS_PROTOCOL_H
#include <stdint.h>
#define UF_TUNNEL 10
#define UF_VERSION 1
#define UF_PACKET_MAX 96
#define UF_HEADER 8
#define UF_DATA_MAX 64
#define UF_QUERY_MAX 40
#define UF_LABEL_MAX 40
#define UF_AUTHOR_MAX 20
#define UF_HELLO 1
#define UF_MOUNT 2
#define UF_LIST 3
#define UF_OPEN 4
#define UF_READ 5
#define UF_CLOSE 6
#define UF_UNMOUNT 7
#define UF_CANCEL 8
#define UF_OK 0
#define UF_UNSUPPORTED 1
#define UF_UNAVAILABLE 2
#define UF_NOT_FOUND 3
#define UF_DENIED 4
#define UF_STALE 5
#define UF_BAD_REQUEST 6
#define UF_TOO_LARGE 7
#define UF_NO_SPACE 8
#define UF_IO_ERROR 9
#define UF_CANCELLED 10
#define UF_BAD_CRC 11
#define UF_TIMEOUT 12
#define UF_PENDING 255
#define UF_FILE 0
#define UF_DIRECTORY 1
static inline uint16_t uf_get16(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static inline uint32_t uf_get32(const uint8_t *p){return uf_get16(p)|((uint32_t)uf_get16(p+2)<<16);}
static inline void uf_put16(uint8_t *p,uint16_t v){p[0]=v;p[1]=v>>8;}
static inline void uf_put32(uint8_t *p,uint32_t v){uf_put16(p,v);uf_put16(p+2,v>>16);}
static inline uint16_t uf_crc16(const uint8_t *p,uint8_t n){
    uint16_t crc=0;while(n--){crc^=(uint16_t)*p++<<8;for(uint8_t i=0;i<8;i++)crc=crc&0x8000?(crc<<1)^0x1021:crc<<1;}return crc;
}
static inline uint32_t uf_crc32_byte(uint32_t crc,uint8_t byte){
    crc^=byte;for(uint8_t i=0;i<8;i++)crc=crc&1?(crc>>1)^0xedb88320UL:crc>>1;return crc;
}
#endif
