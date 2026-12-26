<a href="https://frank2350.com/"><img src="https://raw.githubusercontent.com/rh1tech/frank/master/.github/frank-banner.svg" alt="FRANK: small boards that run old computers and consoles. frank2350.com, rh1.tech, by Mikhail Matveev" width="100%"></a>

<p align="center"><a href="https://frank2350.com/"><b>frank2350.com</b></a> · <a href="https://frank2350.com/firmware">All firmware</a> · <a href="https://rh1.tech/">rh1.tech</a></p>

# FRANK MICRO

BBC Microcomputer (Model B / Master 128) emulator for the FRANK RP2350 boards, built on
[frank-sdk](https://github.com/rh1tech/frank-sdk). HDMI (with sound), VGA or composite
video; sound over HDMI, an I2S DAC or PWM; PS/2 and USB keyboards, NES/SNES and USB
gamepads; disc images (`.SSD`, `.DSD`, `.ADF`, `.ADL`, `.IMG`) from the SD card.

Based on [B-em](https://b-em.bbcmicro.com/) by Tom Walker, with the Raspberry Pi Pico port
by [Graham Sanderson](https://github.com/kilograham/b-em). The BBC's ROMs are not part
of the firmware: it reads them from the SD card (see [SD card](#sd-card)).

> **Code heritage:** B-em provides the emulation core (6502/65C12, 6845 CRTC, Video ULA,
> System/User VIA, 1770 FDC, SN76489 sound). Graham Sanderson's Pico fork contributes the
> Thumb-assembly 6502 core, the raw-row rasteriser, the `x_gui` display abstraction and the
> sector-streaming disc loader. The board code (clocks, PSRAM, console, recovery, video,
> sound, SD card, USB, PS/2, NES pads) is frank-sdk's.

## Screenshots

| | |
|---|---|
| ![Welcome screen](screenshots/welcome.png) | ![Disc browser (F11)](screenshots/files.png) |
| ![The menu (F12)](screenshots/menu.png) | ![Settings](screenshots/settings.png) |
| ![Prince of Persia](screenshots/screen_2.jpg) | ![Chuckie Egg](screenshots/screen_4.jpg) |

The firmware's own screens are 640x480 in 256 colours and look like the BBC's MODE 7: a
teletext page, the SAA5050's letters (rounded as it rounds them) in double height for the
headings, the choice in a yellow band, Fastext's red, green, yellow and cyan. The welcome
screen is a BBC Micro with a Microvitec Cub on it, turning in wireframe.

## Boards

Every frank-sdk target with a picture. The board code is frank-sdk's:
`frank-sdk/docs/boards/<board>.md` has each one's pins.

| Target | Board | Video | Sound | Input |
|---|---|---|---|---|
| `M2` | FRANK M2 / Murmulator 2.0 pinout (FRANK, PGA, MegaFRANK, miniFRANK) | HDMI, VGA, composite | I2S DAC, PWM, HDMI | USB, PS/2, NES |
| `M1` | Murmulator 1.x + Pico 2 | HDMI (PIO), VGA | I2S DAC, PWM, HDMI | USB, PS/2, NES |
| `NA`, `NB` | FRANK Next rev A, rev B | HDMI | TLV320 (I2S), HDMI | USB |
| `FZ` | FRANK Z0 | HDMI | TLV320, PCM5122 HAT, HDMI | PIO-USB |
| `FN` | FRANK Nano | HDMI | HDMI | PIO-USB |
| `Z0` | Waveshare RP2350-PiZero | HDMI (PIO) | PCM5122 HAT, I2S, PWM, HDMI | USB / PIO-USB, PS/2, NES |
| `PB` | FRANK PGA rev B (M2 pinout, one-pin composite) | HDMI, VGA, composite (one pin, 501 MHz) | I2S DAC, PWM, HDMI | USB, PS/2, NES |
| `OP` | Olimex PICO-PC + Pico 2 (`PC` before frank-sdk renamed it) | HDMI, VGA | PWM, HDMI | USB, PS/2, NES |
| `OL` | Olimex RP2350pc | HDMI | ES8311, HDMI | USB |
| `AF` | Adafruit Fruit Jam | HDMI | TLV320, HDMI | PIO-USB |

`TW` (UKTailwind Pico Computer 3) builds from source with `-DFRANK_ALLOW_UNSTABLE=ON`
but is not released: frank-sdk marks it unstable.

PSRAM is not needed: the BBC's RAM, the sideways RAM banks, both framebuffers and the
emulator's state live in the RP2350's SRAM.

## Performance

The emulator is paced by the sound output at 50 frames a second, like a PAL BBC. At
252 MHz on an M2, one frame of emulation takes about 8 ms in Prince of Persia's
graphics mode and 13 ms in MODE 7, out of the 20 ms a frame has. `~C stat~` on the
console shows the frame rate and the emulation time per frame.

The 504 MHz images leave more room still (and composite needs 504). 378 MHz can be chosen
in the settings; a clock that fails to start falls back to the build's by itself.

## Usage

### SD card

1. Format an SD card as FAT32 (or exFAT).
2. Put the ROMs in `micro/roms/`. They are not included here: use dumps of your own machine.

   | File | What | Size | CRC32 |
   |---|---|---|---|
   | `os12.rom` | Model B: OS 1.20 | 16 KB | `3c14fc70` |
   | `basic2.rom` | Model B: BASIC II | 16 KB | `79434781` |
   | `dfs226.rom` | Model B: DFS 2.26 | 16 KB | `5ae33e94` |
   | `mos320.rom` | Master 128: MOS 3.20, the whole 128 KB | 128 KB | `0cfad2ce` |

   A card set up for an earlier version works as it is (`basic.rom`, `DFS226`, and the
   Master's eight ROMs in `micro/roms/mos3.20/`). One machine's files are enough: with only
   those there, that machine starts. The Master's ROMs take 128 KB, so it needs PSRAM.
3. Copy disc images into `micro/disk/` (subdirectories are fine).

Without the ROMs the firmware shows which files are missing, and starts when they are there.
A board without PSRAM cannot show that screen: the names are on its serial console only.

### Keys

| Key | Action |
|---|---|
| F11 | Disc browser |
| F12 | The menu (the settings are in it) |
| F1 – F10 | BBC f0 – f9 |
| Pause | BREAK (with SHIFT or CTRL held: SHIFT-BREAK, CTRL-BREAK) |
| Ctrl+Alt+Del | Hard reset of the BBC |
| Print Screen | Screenshot to `/micro/screenshot/BBC_NNNN.BMP` |
| End | COPY |
| ` | the `_` / `£` key |
| Select + Start or Home (gamepad) | The menu |

The welcome screen stays about seven seconds; any button starts the BBC at once (and keeps
drive 0 from being booted at power-on).

### Disc browser (F11)

The folder's disc images on the left; on the right the chosen one as the BBC would show it
on a MODE 7 screen of its own: a DFS disc's `*CAT` (read from the image: its title, boot
option and files), an ADFS disc's root, and how it starts. **Enter** (a pad's A) puts it
into drive 0 and boots it (SHIFT-BREAK); **Insert** (X) puts it into drive 1. **Esc** (B)
goes up a folder, and from the card's root back to the BBC; **F11** (Start) goes back from
anywhere, **F12** to the menu; typing a name's first letters jumps to it. The directory and the discs in the drives are kept in
`/micro/micro.ini`: the discs are back in the drives at power-on, and the BBC starts at BASIC unless **Drives → Autostart** is on.

### The menu and the settings (F12)

The menu over the paused BBC: resume, the disc browser, SHIFT-BREAK (boot drive 0), BREAK,
a hard reset, Settings. In the settings the categories are on the left and their items on
the right, each changed with Left/Right and put to work when the menu closes; saved to
`/micro/micro.ini` then.

| Category | Settings |
|---|---|
| Machine | Model (Model B / Master 128: the board restarts on leaving), start MODE 0–7 |
| Drives | what is in each drive, eject, autostart (off by default) |
| Picture | monitor (colour, green, amber), fit (auto / manual), position; the CRT look (scanlines or an aperture grille, HSTX HDMI) and how dark its lines |
| Sound | output (Board, the default; HDMI; I2S DAC; PWM; and the codec/HAT outputs where the board has them: the picture is plain DVI, which every monitor shows, until the output is HDMI, and Del held at power-on brings DVI back), volume, sound chip, printer-port DAC |
| Controls | gamepad keys (off, cursor keys, Z X : /), CAPS LOCK / CTRL on A / S |
| System | CPU clock (next start: the board restarts on leaving), speed (real / unlimited), the welcome screen, the clocks running, the version |

The menus' 640x480 screen takes 300 KB of SRAM, more than is free while the BBC runs: its
rows are the emulator's own SRAM (the two frames, MODE 7's buffer, the BBC's RAM and its
sideways RAM) and, for the rest, a block of the SRAM heap for as long as they are shown;
the emulator's part is put aside in PSRAM meanwhile (`src/frank/micro_mem.c`). On an output
without 640x480 (composite, VGA through DispHSTX) the menus are halved onto its 320x240.
`tools/host_render.sh` renders them on the desktop (`SD=` a copy of the card).

The BBC draws 256 lines; the output shows 240. **Fit: Auto** shows the lines the
BBC actually displays: centred 1:1 when they fit (MODE 7's 250-line page loses nothing
but border), or all 256 spread over the 240 rows. **Manual** shows 240 lines 1:1 from
**Position**.

### Gamepad

| Button | Z X : / preset | Cursor keys preset |
|---|---|---|
| D-pad | Z, X, :, / | cursor keys |
| A / Y | RETURN | RETURN |
| B / X | SPACE | SPACE |
| Start | RETURN | RETURN |
| Select | ESCAPE | ESCAPE |

## Building

Prerequisites: the [Pico SDK](https://github.com/raspberrypi/pico-sdk) 2.2 (`PICO_SDK_PATH`,
or `~/pico/pico-sdk`), the ARM GCC toolchain, CMake, Ninja and Ruby (the Thumb 6502's
tables are generated at build time).

```bash
git clone --recurse-submodules https://github.com/rh1tech/frank-micro.git
cd frank-micro
./build.sh M2                              # bench build: USB CDC console, PS/2 + NES input
./build.sh M2 hid                          # release build: USB is the keyboard/gamepad host
./build.sh M2 hid -DMICRO_MHZ=504          # at 504 MHz
./build.sh M2 hid -DFRANK_VIDEO_OUT=vga    # VGA (M1, M2, PB, OP)
./build.sh PB hid -DFRANK_VIDEO_OUT=cvbs   # the one-pin composite (PB, 501 MHz)
./build.sh M2 hid -DFRANK_VIDEO_OUT=composite   # composite PAL (M2, 504 MHz)
./build.sh Z0 hid                          # another board
```

Output: `build/<board>[-hid][-options]/<board>_frank-micro_<output>_<MHz>.uf2`.

### Release

```bash
./release.sh 1.01
```

Builds every board × output × clock into `release/` as
`<board>_frank-micro_<output>_<MHz>_<A_BB>.uf2`.

### Flashing

```bash
./flash.sh PGA                     # a board named in ~/.config/frank/bench.yaml
picotool load -v -x build/m2/m2_frank-micro_hdmi_252.uf2   # a board in BOOTSEL
```

`flash.sh` uses frank-sdk's bench tool (`frank-sdk/mcp`, see `frank-sdk/docs/bench.md`):
`~BOOT~` on the board's USB console, then `picotool load`. The bench build's console also
takes commands: `~C help~` lists them (`load`, `mount`, `eject`, `reset`, `stat`, `files`,
`key`, `type`, `shot`, `speed`).

## License

Copyright © 2026 Mikhail Matveev &lt;xtreme@rh1.tech&gt;

The frank-micro port and platform layer are licensed under the
[GNU General Public License v3.0](LICENSE).

| Component | Author | License | Where |
|---|---|---|---|
| B-em (BBC Micro emulation engine) | Tom Walker | GPL-2.0 | `src/bem/` |
| B-em Pico port (Thumb 6502, rasteriser, x_gui, sector_read) | Graham Sanderson | GPL-2.0 | `src/bem/pico/`, `src/bem/thumb_cpu/` |
| reSID-fp (bundled with B-em; SID disabled in this build) | Dag Lem / VICE team | GPL-2.0 | `src/bem/resid-fp/` |
| frank-sdk (board code and drivers; its third-party parts keep their licences) | Mikhail Matveev | MIT | `frank-sdk/` |

> **ROMs:** the BBC OS, BASIC, DFS and MOS ROMs are the copyright of their respective owners
> (Acorn Computers and successors). They are not included.

## Acknowledgments

- **Tom Walker** for [B-em](https://b-em.bbcmicro.com/), and the **stardot** community
  that maintains it.
- **Graham Sanderson** for the [Raspberry Pi Pico port of B-em](https://github.com/kilograham/b-em).
- The **Murmulator** community for hardware designs and testing.
- The **Raspberry Pi Foundation** for the RP2350 and the Pico SDK.

## Author

Mikhail Matveev &lt;xtreme@rh1.tech&gt;

[https://rh1.tech](https://rh1.tech) · [GitHub](https://github.com/rh1tech/frank-micro)
