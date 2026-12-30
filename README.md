# Uze2A03 — NES APU (2A03) VGM Player for Uzebox

A lightweight 2A03/NES APU player for **Uzebox**, capable of streaming **.VGM** files directly from SD while mixing audio in real time. DMC sample playback is supported with a dedicated cache to keep SPI seeks low.

See discussion on the [Uzebox forums](https://uzebox.org/forums/viewtopic.php?t=11501)

> **Status:** Working VGM and VGZ (gzip) player.

---

## Features

- 2A03/NES APU emulation: 2× pulse, triangle, noise, and **DMC**.
- Real‑time VGM stream parser (44.1 kHz wait conversion → 15.72 kHz mix).
- **Dual SPI‑RAM caches** (separate VGM/DMC) to minimize SD/PSRAM seeks.
- File browser UI, pause/play/FF, on‑screen timer, skin color cycling.

## Requirements

- **Uzebox** console with **128 KiB SPI RAM** minimum (supports up to 8MB).
- SD card (FAT) readable via Petit FatFs.
- AVR‑GCC toolchain compatible with Uzebox builds.

## Building

1. Make sure your Uzebox SDK/toolchain is installed.
2. Drop the sources into a new project directory.
3. Build as usual (e.g., `make`) to produce the ROM.

## Usage

1. Copy the single padded **`Uze2A03.uze`** to the SD card and boot it. The bundled NES diagnostic plays automatically.
2. Open the browser for optional loose `.VGM` and `.VGZ` tracks or press R for Network. A song may take up the SPI RAM less 17 KiB, unpacked: 111 KiB with 128 KiB. If it does not fit, the player says how much SPI RAM it requires.
3. Controls: pause/play/FF, volume, skin. Timer shows MM:SS:ff.

## Technical Notes

- **Mixer rate:** `262 * 60 = 15720 Hz` (Uzebox line rate).
  CPU cycles per sample ≈ `1789773 / 15720` with remainder carry.
- **VGM timing:** 44.1 kHz “wait” ticks are converted to mixer samples with fractional carry to preserve timing over long runs.
- **DMC:** Implements proper buffer fetch / bit‑shifter behavior, start/loop semantics, and immediate fetch on $4015 enable when the buffer is empty. Uses a **256‑byte** local cache for glitch‑free playback.
- **Frame counter:** 4‑step/5‑step sequencing; envelopes, length, sweep, and triangle linear counter tick at the correct phases.
- **Dual caches:** Separate read‑through caches for VGM stream and DMC payloads so the player rarely seeks back and forth on the medium.

## Roadmap

- Shared GD3 titles and scrolling are implemented.
- More UI polish / playlist support.

## Credits

- Initial APU structure and variable naming inspired by the ESP32 **“cartridge”** 2A03 project by **Connor Nishijima**.
  GitHub: https://github.com/connornishijima
  (Add a direct repo link here if/when confirmed.)
- Uzebox, Petit FatFs, and community resources for platform support.

## License

This repository is licensed under **GPL‑3.0**.
Please retain the credit above to the original author whose ideas and structure inspired this port. If you copy code from any third‑party repository, ensure you also comply with that project’s license.

## Shared networking

Open the SD browser and press **R** to browse the player’s UNFS music mount.
Use UNTool to configure the saved Wi-Fi/account/TLS connection. Search includes
filenames, embedded GD3 metadata and curated server descriptions; for example,
`author:alice` or `game:demo`. Transfers pause audio and validate packet and file
checksums. Cancelling a partial download reloads the bundled fallback.

`make -C default PLAYER_NETWORK=0` omits networking and its UART buffers.
The default uses 115200 baud temporarily; `PLAYER_NETWORK_BAUD=9600` keeps the
saved baud. Build flags, the PCM backend, GD3 decoding, title scrolling and the
network browser are maintained together in [player_common](player_common/README.md).
Every repository includes its own copy and builds with the unmodified upstream
kernel. Deploy only the padded `.uze`; packrom appends its bundled data using
`dependency=`. No separate runtime data file is required.

## Keyboard, mouse and joypad input

Port 1 accepts a joypad or SNES/Hyperkin mouse. Port 2 accepts an Uzebox keyboard
interface, or a second joypad/mouse. Mouse buttons and movement work on either
port; a mouse on port 1 can be used with the keyboard on port 2.

- **Arrows:** move the pointer; **Enter/Space:** activate the pointed control.
- **O:** open the bundled/SD browser; **Escape:** close the browser or cancel.
- **N:** open Network from the SD browser. In Network, **S** opens search
  and **Page Up/Page Down** change pages. Type the query directly; **Enter**
  accepts, **Backspace/Delete** erases, and **Escape** restores the old query.
- Shift and Caps Lock work for text, including punctuation such as `author:`.

Keyboard polling runs once per VSync and cannot relatch the controller bus
between a mouse's standard and extended words. Mouse events use separate UI
bits so a click cannot also become joypad X/A. The input implementation and
decoder are shared in `player_common/player_input.*` and `player_keyboard.*`.
Only the single padded `.uze` is needed on the SD card.
