# Shared Uzebox player code

UzeMOD maintains the canonical copy. Each repository carries identical sources
so it builds independently with the unmodified upstream kernel. UzeMOD, UzePSG,
UzeGBP, UzeVBP, UzeWSP, UzePOKEY and Uze2A03 share this directory and the vendored
UNFS client. UzeSID uses only `title_scroll.h`; its specialized mixer remains.

- `vgm_metadata.h`: bounded GD3 decoding through a caller-supplied byte reader.
  All eleven fields use the same UTF-16LE conversion and filename fallback.
- `title_scroll.h`: 18-column titles, 120-frame hold, eight-frame steps and a
  three-space gap. The player owns its title storage and four counter bytes.
- `player_pcm_mixer.s`: common PCM output and a balanced 24-cycle UART hook.
  Chip synthesis and command interpretation remain in each player.
- `player_network.c` and `player_network_adapter.h`: six-row browser, search,
  download validation and player-specific prepare/start/recovery hooks.
- `player_network_platform.c`: saved UNTool link, bounded UART reception and
  foreground transfers. Credentials and persistent ESP settings stay in UNTool.
- `player.mk`: channel-free kernel flags, feature selection, resource guards
  and one padded UZE containing its complete bundled payload.

Open the SD browser and press **R** for Network. A/Y selects, X searches, Start
accepts the search, Select clears it and B returns. Search supports `author:`,
`composer:`, `game:`, `collection:`, `system:`, `tag:`, `title:` and `name:`.
The server indexes embedded metadata and optional curated CSV descriptions.

Build with `PLAYER_NETWORK=0` to omit the SDK and UART buffers, or
`PLAYER_NETWORK_BAUD=9600` to avoid the temporary 115200-baud switch. The default
network build uses RX128/TX8, 96-byte packets and 64-byte reads. It continuously
services reception and polls controls once per video frame. Audio is silent
during transfer. The existing mixing scratch area is reused; VGM browser rows
live in the SPI prefix below the song. No heap is used. Cancellation before an
overwrite preserves playback; a partial download reloads the bundled fallback.

LIST requests optionally advertise the available download capacity, so the
server can omit oversized files while retaining directories. An older server's
BAD_REQUEST triggers a legacy LIST retry. Wire replies and HELLO are unchanged.
The client still checks OPEN size, packet CRC16 and complete-file CRC32.

Only the padded `.uze` is needed on the SD card. Native packrom `dependency=`
appends the selected asset payload after the 60-KiB program area. Loose music
files remain optional browser inputs, never installation dependencies.

Synchronize copies from UzeMOD:

```sh
tools/sync-player-common.sh --write ../UzePSG ../UzeGBP ../UzeVBP ../UzeWSP ../UzePOKEY ../Uze2A03Mixer
tools/sync-player-common.sh --check ../UzePSG ../UzeGBP ../UzeVBP ../UzeWSP ../UzePOKEY ../Uze2A03Mixer
```

`tests/player_network_integration.py` exercises the real C service through an
emulated UART bridge. Supply `--project`, `--emulator` and `--server-tree`.
`--legacy` checks old-server LIST fallback; `--corrupt` checks retry recovery; `--cancel connect|browse|download` checks
cancellation and bundled fallback. Emulator transfer rates are not hardware
throughput measurements. UzePSG's `make -C default test-common` checks metadata
bounds and scrolling with host sanitizers. These tests do not modify the kernel.
