/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UZE_PLAYER_NETWORK_H
#define UZE_PLAYER_NETWORK_H
#include <stdint.h>
#include "unfs_client.h"
#ifndef PLAYER_NETWORK_SPI_ROWS
#define PLAYER_NETWORK_SPI_ROWS 1
#endif
#ifndef PLAYER_NETWORK_BAUD
#define PLAYER_NETWORK_BAUD 115200UL
#endif
#define PLAYER_NETWORK_ROWS 6U
#define PLAYER_NETWORK_LABEL_BYTES 25U
#define PLAYER_NETWORK_AUTHOR_BYTES 13U
/* Config and pointed-to strings/ROM identity are in program memory. */
typedef struct {
    const uint8_t *rom_id;
    const char *mount;
    uint32_t load_base, row_base;
    uint16_t minimum_size;
} PlayerNetworkConfig;
typedef struct {uint32_t size; uint8_t dirty, loaded, status;} PlayerNetworkResult;
typedef struct {uint32_t id,size; uint8_t kind; char label[25],author[13];} PlayerNetworkRow;
typedef struct {
    uf_client link;
#if PLAYER_NETWORK_SPI_ROWS
    PlayerNetworkRow row;
#else
    PlayerNetworkRow rows[PLAYER_NETWORK_ROWS];
#endif
    char query[UF_QUERY_MAX+1];
    uint32_t parents[6],directory,offset,total,next,capacity;
    const PlayerNetworkConfig *config;
    PlayerNetworkResult *result;
    uint8_t count,selected,depth,fast,cancelled,limited;
} PlayerNetworkWorkspace;
/* Foreground only: stop audio generation and release SPI ownership first.
 * The workspace may overlap playback scratch. SPI rows require a scratch
 * region before the payload, at least 6*sizeof(PlayerNetworkRow) bytes long. */
uint8_t PlayerNetworkBrowse(void *workspace, const PlayerNetworkConfig *config,
                          uint32_t capacity, PlayerNetworkResult *result);
/* Player hooks: poll controllers without waiting; notify before first write. */
uint16_t PlayerNetworkPollInput(void);
void PlayerNetworkDownloadStarted(void);
#endif
