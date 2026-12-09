/* SPDX-License-Identifier: GPL-3.0-or-later
 * Included once, after the player's own declarations and player_config.h. */
#if PLAYER_NETWORK
#include "player_network.h"
#include "player_text.h"
#include "uzenet_rom_identity.h"
static void SilenceBuffer(void);
static void UpdateCursor(u8 ylimit);
static void PlayerPrepareNetwork(void);
static uint8_t PlayerStartNetworkFile(uint32_t size);
static void PlayerRestoreBundledFile(void);
static PlayerNetworkResult player_network_result;
UZENET_ROM_IDENTITY_DEFINE(player_rom_identity, PLAYER_ROM_ID, 1);
static const char player_network_mount[] PROGMEM = PLAYER_NETWORK_MOUNT;
static const PlayerNetworkConfig player_network_config PROGMEM = {
    (const uint8_t *)player_rom_identity.room_rom_id, player_network_mount,
    PLAYER_LOAD_BASE, 0, PLAYER_MINIMUM_FILE_SIZE
};
typedef char player_network_workspace_fits[
    sizeof(PlayerNetworkWorkspace) <= sizeof(PLAYER_WORKSPACE) ? 1 : -1];
uint16_t PlayerNetworkPollInput(void){
    UpdateCursor(120);
    return pad & (uint16_t)~oldpad;
}
void PlayerNetworkDownloadStarted(void){play_state = 0;}
static void PlayerBrowseNetwork(void){
    PlayerPrepareNetwork();
    SilenceBuffer();
    UZENET_ROM_IDENTITY_KEEP(player_rom_identity);
    if(PlayerNetworkBrowse(PLAYER_WORKSPACE, &player_network_config,
            detected_ram - PLAYER_LOAD_BASE - PLAYER_RESERVED_TOP,
            &player_network_result)){
        if(!PlayerStartNetworkFile(player_network_result.size)){
            player_network_result.loaded = 0;
            PlayerRestoreBundledFile();
        }
    }else if(player_network_result.dirty){
        player_network_result.loaded = 0;
        PlayerRestoreBundledFile();
    }
    play_state &= (uint8_t)~PS_DRAWN;
}
#endif
