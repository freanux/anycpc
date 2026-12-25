# AnyCPC

**A modern Amstrad CPC emulator.**

AnyCPC is a desktop emulator for the classic Amstrad CPC family, developed by Philippe Widmer (Flynn). It focuses on hardware timing, performance, visual fidelity and comprehensive debugging tools.

Built on an emulation core whose history dates back to the late 1990s, AnyCPC combines the experience of the original machines with a modern Qt 6 desktop application.

![AnyCPC in action](docs/media/screenshots/anycpc-main.png)
![Flynn xmas 2026 demo](docs/media/screenshots/anycpc-flynn-xmas-2026.png)

## Features

### Hardware emulation

- Z80 CPU emulation with documented and undocumented instructions, interrupts and timed memory and I/O operations.
- Classic Gate Array, PPI 8255 and selectable CRTC types 0, 1 and 2.
- 64, 128 and 576 KiB RAM configurations.
- Configurable lower firmware ROM and 16 upper ROM slots.
- AY-3-8912 sound emulation, including tone, noise and envelope generation, with OpenAL Soft audio output.
- Configurable emulation speed from 25% to 500%, plus unrestricted **Insane mode**.
- Remappable keyboard layouts, joystick support and automatic typing of pasted BASIC text.
- Printer output to a file and Digiblaster audio emulation.

### Video and rendering

- OpenGL 3.3 rendering.
- Raster-oriented video emulation, including mid-screen palette and mode changes, overscan and the undocumented classic Gate Array mode 3.
- Colour (CTM644), green (GT65), grayscale and amber monitor profiles.
- Configurable CRT effects, including scanlines, screen curvature, picture distortion and RGB shift.
- **Phosphor persistence:** an optional linear-light blend of consecutive emulated frames, preserving the visual appearance of frame-alternating effects.
- Resizable display, fullscreen and configurable scaling.
- Raw and rendered PNG screenshot export.

### Media and storage

- Two floppy disk drives with standard and extended DSK support, write protection, blank disk creation and write-back.
- FDC emulation with rotational and sector timing, including selected weak-sector layouts.
- Recorded floppy motor and head-seek sounds.
- Cassette playback from CDT/TZX images.
- SNA snapshot loading and saving for supported 64 and 128 KiB layouts.
- BIN loading with AMSDOS header detection or manual load address.
- ZIP archive member selection for supported media formats.

ZIP-contained disk images are mounted read-only. SNA support covers conventional contiguous memory dumps; general chunked version 3 snapshots and 576 KiB snapshots are not supported. Cassette support is for playback, not recording, and does not cover every TZX block type.

### Integrated debugger

AnyCPC is designed for CPC software development as well as everyday emulation.

- Editable Z80 registers and memory, including physical memory-bank inspection.
- Disassembly with Z80 or 8080-style mnemonics and an inline assembler.
- Pause, continue, step into, step over and step out.
- Instruction breakpoints with WinCPC-compatible breakpoint file import and export.
- Stack and memory dump inspection, binary import and export.
- Hardware register inspection, including CRTC, Gate Array, PPI and PSG.
- Disk inspection and a video beam overlay for raster debugging.

## Supported hardware

AnyCPC focuses exclusively on the original Amstrad CPC hardware generation.

| Model | Standard RAM | Firmware preset |
| --- | ---: | --- |
| Amstrad CPC 464 | 64 KiB | OS and BASIC |
| Amstrad CPC 664 | 64 KiB | OS, BASIC and AMSDOS |
| Amstrad CPC 6128 | 128 KiB | OS, BASIC and AMSDOS (default model) |

Custom configurations allow up to 576 KiB RAM and individually configurable ROM slots.

The stock CPC 464 preset does not include AMSDOS by default.

### CRTC implementations

| Type | Controller |
| --- | --- |
| 0 | UMC UM6845 (default) |
| 1 | UMC UM6845R |
| 2 | Motorola MC6845 |

The CRTC selection is independent of the machine preset and takes effect on reset.

**Out of scope:** Amstrad CPC Plus, GX4000 and ASIC-specific hardware, including CRTC types 3 and 4. AnyCPC is deliberately dedicated to the classic CPC family.

## Development history

AnyCPC is the result of several generations of development, spanning different programming languages, operating systems and technologies.

### vbCPC — Visual Basic

The project began in the late 1990s as vbCPC, an Amstrad CPC emulator written in Visual Basic. It was the starting point of a long journey into the inner workings of the CPC.

### WinCPC — Delphi

As the emulation became more complex, vbCPC was ported to Delphi and became WinCPC. The project continued to evolve over several years, adding emulation features and debugging tools.

### MacCPC — C / Objective-C

The emulator was subsequently ported to C and Objective-C for Mac OS X. The emulation core was implemented in C, with Objective-C providing the basis for the Mac application.

### CPC++ — C++

A hard disk crash resulted in the loss of the original WinCPC source code. Fortunately, the MacCPC emulation core survived.

Rather than starting from scratch, the surviving core was rewritten from C to C++, becoming CPC++ — the foundation of today's emulator.

### AnyCPC — Qt

In 2026, the C++ core was integrated into a modern Qt desktop application, initially developed as QtCPC and briefly named LinCPC before becoming AnyCPC.

This new development phase included:

- Restoration and modernization of the original emulator and debugger functionality.
- Z80 core refactoring and optimization.
- Refinement of CPU, CRTC, Gate Array, FDC, cassette and PSG timing.
- Native Qt 6 rendering on X11 and Wayland.
- OpenGL and CRT rendering improvements, including phosphor persistence.
- Extensive automated regression and compatibility testing.

The result is not a new emulator written from scratch, but the continuation of a development journey that began with vbCPC.

## Building on Linux

Linux is the currently verified platform. AnyCPC has been built in both Debug and Release configurations on Arch Linux (x86-64), and the desktop application has been tested with both X11/XCB and native Wayland.

### Requirements

- C++17-compatible compiler and GNU Make
- Qt 6.9 or later (Core, Gui, Widgets and the required runtime plugins, including SVG support)
- qmake6
- pkg-config
- SDL2
- OpenGL 3.3 core profile and a compatible graphics driver
- OpenAL Soft 1.21 or later, with the `AL_SOFT_events` extension
- zlib

Install the corresponding development packages and Qt platform plugins for your distribution.

### Release build

From the repository root:

```bash
mkdir -p build/release
cd build/release
qmake6 ../../AnyCPC.pro CONFIG+=release
make -j"$(nproc)"
./anycpc
```

### Debug build

From the repository root:

```bash
mkdir -p build/debug
cd build/debug
qmake6 ../../AnyCPC.pro CONFIG+=debug
make -j"$(nproc)"
./anycpc
```

### Installation

To install the Release build for the current user, run the following from the repository root:

```bash
mkdir -p build/install
cd build/install
qmake6 ../../AnyCPC.pro CONFIG+=release \
    PREFIX="$HOME/.local" \
    DATADIR="${XDG_DATA_HOME:-$HOME/.local/share}"
make -j"$(nproc)"
make install
```

The executable is installed as `~/.local/bin/anycpc`, along with the desktop launcher and application icon in the configured data directory. Ensure that `~/.local/bin` is in your desktop session's `PATH`.

### X11 and Wayland

Qt normally selects the appropriate platform automatically. To select a backend explicitly:

```bash
QT_QPA_PLATFORM=xcb ./anycpc
QT_QPA_PLATFORM=wayland ./anycpc
```

Run these commands from the build directory. The corresponding Qt platform plugin must be installed.

## Windows

AnyCPC's emulation core and Qt frontend provide a foundation for a future native Windows port. However, Windows is not currently a verified or supported release platform.

The remaining porting work includes:

- Windows-native keyboard scan-code mapping.
- Portable OpenGL function loading and context initialization.
- Native dependency and build configuration for Qt, SDL2, OpenAL Soft and zlib.
- Unicode filesystem paths and reliable disk image replacement.
- Verification of audio, controller input, threading and shutdown behaviour on Windows.
- Packaging, deployment and testing on a clean Windows installation.

A native Windows build and runtime must be verified before Windows support can be announced.

## Demo showcase

**CPC PERSONAL MEMORIES — FLYNN / CHRISTMAS 2026**

An original CPC 6128 production and a personal tribute to the machine that inspired this project.

Project website: [wincpc.ch](https://wincpc.ch/)

## Firmware ROMs

The original CPC firmware ROMs remain the copyrighted property of their respective rights holders, including Amstrad plc and Locomotive Software.

Historical statements from Amstrad and Locomotive describe permission for distribution of CPC ROMs with emulators, subject to their applicable conditions. These include retention of copyright notices and restrictions on charging for the firmware. Locomotive's statement also addresses formal permission for CPC BASIC.

See the [original rights-holder correspondence](https://groups.google.com/g/comp.sys.amstrad.8bit/c/HtpBU2Bzv_U/m/HhNDSU3MksAJ).

The firmware is separate from the AnyCPC source code licence and remains subject to its own applicable permissions. No third-party ROM is relicensed under the GPL by this project.

## License

Copyright © 1998–2026 Philippe Widmer (Flynn).

AnyCPC's original source code and original floppy drive sound recordings are free software licensed under the **GNU General Public License, version 3 or any later version** (`GPL-3.0-or-later`).

See [LICENSE](LICENSE) for the full licence text.

Third-party software, firmware and assets retain their respective copyrights and licence terms.

## Acknowledgements

Special thanks to:

- Amstrad and Locomotive Software for the original CPC hardware and firmware.
- The Amstrad CPC demoscene and its programmers, artists and musicians, who continue to explore the limits of this remarkable machine.
- The CPCWiki and wider CPC preservation communities for their technical documentation and research.
- Logon System for its CRTC research and SHAKER hardware tests.
- The developers of [Qt](https://www.qt.io/), [SDL](https://www.libsdl.org/), [OpenAL Soft](https://openal-soft.org/) and [zlib](https://zlib.net/).

And to everyone who continues to create, explore and preserve software for the Amstrad CPC.

---

**AnyCPC — Keeping the Amstrad CPC alive.**
