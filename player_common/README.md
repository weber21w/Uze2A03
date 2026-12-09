# Shared Uzebox player code

UzeMOD maintains the canonical copy. Each repository carries identical sources
so it builds independently with the unmodified upstream kernel. UzeMOD, UzePSG,
UzeGBP, UzeVBP, UzeWSP, UzePOKEY and Uze2A03 share this directory and the vendored
UNFS client. UzeSID shares the title scroller and input module; its specialized mixer remains.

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

## Shared input

`player_input.c/.h`, `player_keyboard.c/.h` and `player_input.mk` are also used
by UzeSID. Joypads and mice work on both controller ports; the Uzebus keyboard
uses port 2. Keyboard polling is confined to the post-VSync callback and a bus
ownership guard protects the full mouse read. The compact set-2 decoder supports
independent Shift keys, Caps Lock, extended navigation and the stock ASCII key
values. Newer keyboard interface IDs and legacy zero-ID replies are accepted.

Mouse buttons are normalized to `PLAYER_BTN_MOUSE_LEFT/RIGHT`, separate from
the raw SNES bit positions that overlap joypad X/A. Signed motion and clamping
are shared too. Keyboard arrows move by one tile; Enter/Space activate, O opens
the file browser and Escape cancels. In Network, S searches, N opens Network
from SD and Page Up/Page Down page. Physical text entry supports Backspace/Delete,
Enter to accept and Escape to roll back the current edit.

Run `make -C default test-input` for the decoder's sanitizer checks. For the real
AVR controller/keyboard bus integration test, build the player and run:

```sh
python3 player_common/tests/player_input_integration.py UzeMOD --project . --emulator-tree /path/to/cuzebox-ex
```

The fixture uses the emulator's native core in an isolated directory containing
only the UZE. It exercises keyboard make/break decoding, key repeat, both mouse
ports, separate click events, mixed devices, hotplug, pointer bounds and the
keyboard Open/Escape controls. `--harness` reuses a previously built native
fixture. The UNFS integration fixture's `--keyboard` option checks direct search
entry, deletion and edit cancellation through the live player UI.

## Live server validation

`tests/player_network_live.py` runs a built AVR player against the real Room
server through a small ESP UART/AT shim. Application traffic is forwarded
unchanged over verified TLS; there is no local UNFS service or synthetic file
response. Supply an existing member development identity and a query selecting
one compatible file from that player's live export:

```sh
python3 player_common/tests/player_network_live.py UzeMOD --project . \
  --emulator /path/to/cuzebox --cert /private/client.crt \
  --key /private/client.key --ca /private/server-ca.crt --query name:agression_keygen_1
```

The test uses 128 KiB SPI RAM and only the player's padded UZE in its initial SD
folder. It exercises keyboard Open/Network/search/select events, checks live
packet and file CRCs, compares the complete SPI payload with the TLS replies,
and verifies timer progress and non-silent mixer output. Keyboard events enter
after decoding; the separate native input fixture checks the keyboard wire
protocol. TLS keys remain on the host and are excluded from logs and reports.
The shim coalesces outgoing application frames and drains OpenSSL's internally
buffered records, independently of OS socket readiness. The default endpoint is
`uzenet.us:34567`; `--host`/`--port` permit another deployed service.

For a search returning multiple tracks, pass `--expected-count N` (one to six);
`--result-index` chooses a particular row (zero-based). The default selects
the first result. The fixture waits for the actual LIST page to
complete, including a cold server-side archive lookup, before checking results.
