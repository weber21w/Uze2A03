#ifndef UZENET_ROM_IDENTITY_H
#define UZENET_ROM_IDENTITY_H

#include <stdint.h>
#include <avr/pgmspace.h>

#define UZENET_ROM_IDENTITY_MAGIC "UZROMID1"
#define UZENET_ROM_IDENTITY_BYTES 20u

typedef struct __attribute__((packed)) {
    char magic[8];
    char room_rom_id[8];
    uint8_t build_le[4];
} UzenetRomIdentityMarker;

typedef char uzenet_rom_identity_must_be_20_bytes[
    (sizeof(UzenetRomIdentityMarker) == UZENET_ROM_IDENTITY_BYTES) ? 1 : -1];

static inline uint32_t UzenetRomIdentityBuildP(const UzenetRomIdentityMarker *marker){
    return (uint32_t)pgm_read_byte(&marker->build_le[0]) |
        ((uint32_t)pgm_read_byte(&marker->build_le[1]) << 8) |
        ((uint32_t)pgm_read_byte(&marker->build_le[2]) << 16) |
        ((uint32_t)pgm_read_byte(&marker->build_le[3]) << 24);
}

/* room_id_literal must contain exactly eight printable bytes plus its C NUL.
 * build_value is serialized explicitly little-endian, independent of host ABI. */
#define UZENET_ROM_IDENTITY_DEFINE(symbol, room_id_literal, build_value) \
    typedef char symbol##_room_id_must_be_8_bytes[(sizeof(room_id_literal) == 9u) ? 1 : -1]; \
    static const UzenetRomIdentityMarker symbol PROGMEM = { \
        UZENET_ROM_IDENTITY_MAGIC, room_id_literal, { \
            (uint8_t)((uint32_t)(build_value)), \
            (uint8_t)((uint32_t)(build_value) >> 8), \
            (uint8_t)((uint32_t)(build_value) >> 16), \
            (uint8_t)((uint32_t)(build_value) >> 24) \
        } \
    }

/* Create a real flash reference so --gc-sections cannot discard the marker. */
#define UZENET_ROM_IDENTITY_KEEP(symbol) do { \
    volatile uint8_t uzenet_rom_identity_keep_byte = \
        pgm_read_byte(&(symbol).magic[0]); \
    (void)uzenet_rom_identity_keep_byte; \
} while(0)

#endif
