{{Gameinfo
|title          = Uze2A03
|image          = Image:Uze2A03Screen.png
|caption        = NES and Famicom music player for Uzebox
|genres         =
|genre          = Music Player / Utility
|developers     =
|developer      = Lee Weber (D3thAdd3r)
|code licenses  =
|code license   = [[Image:Gplv3.png|GNU General Public License version 3]] <span style="color:red"><br/>or (at your option) any later version.</span>
|media licenses =
|media license  =
|engines        =
|engine         = Uzebox 3.0
|video modes    =
|video mode     = 3
|latest release =
|release date   = 3/25/26
|languages      =
|language       = English
}}

'''Uze2A03''' is an NES and Famicom music player for the Uzebox.

It plays compatible VGM music captured from the Nintendo 2A03 audio processing unit used by the NTSC Nintendo Entertainment System and Famicom.

Uze2A03 uses a custom 2A03 sound synthesizer designed for the ATmega644. VGM files are loaded from an SD card into SPI expansion RAM and played at the native Uzebox audio rate.

Uze2A03 does not emulate the NES CPU or directly play NSF files. Compatible uncompressed VGM register logs can be copied directly to the SD card and selected from the built-in file browser.

==Current Features==

* Plays compatible NES and Famicom VGM music
* Native approximately 15.72 kHz audio output
* Two pulse channels
* Triangle channel
* Noise channel
* DPCM sample channel
* Pulse duty-cycle support
* Volume envelopes
* Length counters
* Pulse sweep units
* Triangle linear counter
* Short-mode and long-mode noise
* DPCM sample looping
* Four-step and five-step frame-counter timing
* VGM timing command support
* VGM loop playback
* GD3 song-title display
* Automatic scrolling for long song titles
* Eight-bar audio visualizer
* Playback timer
* Direct playback without desktop conversion
* FAT16 and FAT32 SD-card support
* Root-directory and subdirectory browsing
* Pause, play, and fast-forward controls
* Master-volume adjustment
* SNES controller support
* Super Mouse cursor support
* Automatic SPI RAM capacity detection
* Support for 128 KiB and larger SPI RAM configurations
* Interface color-mask selection
* Persistent display preferences

==VGM Compatibility==

Uze2A03 is intended for uncompressed VGM files containing register writes for the standard NES 2A03 APU.

Compatibility can depend on:

* VGM version
* NES APU clock
* Commands used by the file
* DPCM sample layout
* Available SPI RAM
* File size
* Whether the song uses expansion audio
* Whether the file is compressed

The following are not currently supported:

* Compressed VGZ files
* NSF and NSFe files
* PAL 2A07 clock emulation
* Famicom Disk System audio
* Konami VRC6 audio
* Konami VRC7 audio
* Nintendo MMC5 audio
* Namco 163 audio
* Sunsoft 5B audio
* Other cartridge expansion sound hardware

VGZ files must be decompressed into ordinary VGM files before being copied to the SD card.

VGM files containing commands for additional sound chips may load, but only standard NES 2A03 APU register writes are reproduced.

==Audio Playback==

Uze2A03 emulates the five standard NES audio channels:

* Two pulse-wave channels
* One triangle-wave channel
* One noise channel
* One DPCM sample channel

The pulse channels support the standard NES duty cycles, envelopes, length counters, and frequency sweep effects.

The triangle channel supports its length and linear counters. The noise channel supports both feedback modes, while the DPCM channel plays sample data stored in the VGM file.

Audio is generated at approximately 15.72 kHz, matching the normal Uzebox audio output rate.

==Controls==

* '''D-pad''' — Move the cursor
* '''R shoulder button''' — Move the cursor more slowly
* '''Super Mouse movement''' — Move the cursor
* '''Y''' — Activate the selected control
* '''Super Mouse left button''' — Activate the selected control
* '''START + SELECT + Y + B''' — Reset the Uzebox

The functional player controls include:

* Pause
* Play
* Fast-forward
* File browser
* Volume down
* Volume up
* Previous display-color mask
* Next display-color mask
* Save display preference

Fast-forward remains active while its control is held.

The previous-song, restart, and next-song controls are reserved for future playlist support.

==Hardware Requirements==

* Uzebox with an ATmega644
* Uzenet-compatible SPI expansion RAM
  ** 128 KiB minimum
  ** Larger SPI RAM configurations support larger VGM files
* FAT16 or FAT32 SD card
* Uzebox bootloader or ISP programmer

Most of the detected SPI RAM is available for the currently loaded VGM file.

A standard 128 KiB expansion can load VGM files slightly smaller than 128 KiB. Larger SPI RAM configurations permit larger songs and DPCM data.

==SD Card Layout==

A typical SD-card layout is:

<pre>
/
├── UZE2A03.UZE
├── SMB1-TITLE.VGM
├── ZELDA-OVERWORLD.VGM
├── CONTRA-STAGE1.VGM
├── MUSIC/
│   ├── BATMAN.VGM
│   ├── NINJAGAIDEN.VGM
│   └── TMNT.VGM
└── other NES VGM files...
</pre>

UZE2A03.UZE and the selected VGM files are the only required files.

VGM files may be stored in the root directory or organized into subdirectories.

No conversion database, cached register stream, NSF file, or external sample pack is required.

==Building==

Place the project under:

<pre>
uzebox-master/demos/Uze2A03/
</pre>

Navigate to:

<pre>
cd uzebox-master/demos/Uze2A03/default
</pre>

===Default build===

<pre>
make
</pre>

This builds the Uze2A03 program and packages it as:

<pre>
Uze2A03.uze
</pre>

===Clean build===

<pre>
make clean
make
</pre>

The resulting Uze2A03.uze file can be copied to the SD card and launched using the Uzebox bootloader.

The project can also be flashed directly using Uze2A03.hex and an ISP programmer.

==Emulation==

Uze2A03 can be tested in emulators that support Uzebox SPI expansion RAM and SD-card access.

* [https://github.com/Jubatian/cuzebox CUzeBox]
* [https://github.com/weber21w/cuzebox-8266 CUzeBoxESP8266]

The configured emulated SPI RAM capacity determines the largest VGM file that can be loaded.

An SD-card image or emulated SD directory containing UZE2A03.UZE and the desired VGM files must also be configured.

==ROM==

[https://uzebox.org/forums/viewtopic.php?t=11501 Download Uze2A03 from the Uzebox forums]

==Source==

[https://github.com/weber21w/Uze2A03 Uze2A03 source repository]

==Credits==

* '''Lee Weber (D3thAdd3r)''' — Uze2A03 development and 2A03 sound emulation
* '''Alec Bourque''' — Uzebox kernel and original mixer infrastructure
* '''Connor Nishijima''' — Inspiration for the initial APU structure and variable organization
* '''danboid''' — Hardware testing and development feedback

==Development Notes==

Uze2A03 uses a custom sound mixer because the standard Uzebox audio channels cannot directly reproduce NES APU register logs and DPCM sample playback.

The player temporarily reduces active rendering while generating the next audio buffer. Normal interface rendering is restored before controller, mouse, visualizer, and interface processing.

Separate read caches are used for the VGM command stream and DPCM sample data. This reduces SPI RAM seeking when songs rapidly alternate between register commands and sample playback.

This allows five-channel NES audio synthesis and the graphical player interface to operate together within the CPU and memory limits of the ATmega644.

[[Category:Applications]]
[[Category:Music]]
[[Category:Uzebox software]]
[[Category:Games licensed under the GNU GPL v3]]
[[Category:Free software]]
