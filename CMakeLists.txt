#
# frank-micro — BBC Micro / Master 128 emulator (b-em) for RP2350, on frank-sdk
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# https://github.com/rh1tech/frank-micro
# SPDX-License-Identifier: GPL-3.0-or-later
#
# ./build.sh [BOARD] [hid] [cmake options]
#
# The boards are frank-sdk's with a picture: M1 M2 NA NB FZ FN Z0 PC AF OL
# (TW is unstable in frank-sdk, -DFRANK_ALLOW_UNSTABLE=ON to build it). The
# emulation core is b-em's (src/bem, kilograham's pico port with the Thumb
# 6502); the board code is frank-sdk's (the frank-sdk submodule): clocks,
# PSRAM, the console, recovery, the microSD, USB, PS/2, NES pads, HDMI, VGA,
# composite and the sound outputs. PSRAM is not needed.
#
cmake_minimum_required(VERSION 3.19)

set(MICRO_BOARDS M1 M2 PB NA NB FZ FN Z0 OP TW AF OL)
set(FRANK_BOARD "M2" CACHE STRING "Board: ${MICRO_BOARDS}")
string(TOUPPER "${FRANK_BOARD}" FRANK_BOARD)
if(FRANK_BOARD STREQUAL "NX")   # FRANK Next rev A, before rev B came
    set(FRANK_BOARD NA CACHE STRING "Board: ${MICRO_BOARDS}" FORCE)
endif()
if(FRANK_BOARD STREQUAL "PC")   # Olimex PICO-PC: frank-sdk's OP since PC went to another board
    set(FRANK_BOARD OP CACHE STRING "Board: ${MICRO_BOARDS}" FORCE)
endif()
if(NOT FRANK_BOARD IN_LIST MICRO_BOARDS)
    message(FATAL_ERROR "frank-micro: FRANK_BOARD must be one of ${MICRO_BOARDS}")
endif()

# The USB ports (frank-c64's). Where the native port is the only USB host
# (M1, M2, PB, OP, NA, NB, TW, OL) it stays the keyboard/gamepad host: no console
# on M1/M2/PB/OP (their UART pins are the PS/2 mouse's), the UART on NA/NB/TW/OL.
# A bench build takes -DFRANK_CONSOLE=usb (build.sh's default): the native
# port is then the console, PS/2 and NES pads the input. Z0, FN, FZ, AF keep
# the SDK's choice.
if(NOT DEFINED FRANK_CONSOLE)
    if(FRANK_BOARD MATCHES "^(M1|M2|PB|OP)$")
        set(FRANK_CONSOLE none CACHE STRING "Console: usb, uart or none")
    elseif(FRANK_BOARD MATCHES "^(NA|NB|TW|OL)$")
        set(FRANK_CONSOLE uart CACHE STRING "Console: usb, uart or none")
    endif()
endif()
if(NOT DEFINED FRANK_USB_HOST AND FRANK_BOARD MATCHES "^(M1|M2|PB|OP|NA|NB|TW|OL)$")
    if(FRANK_CONSOLE STREQUAL "usb")
        set(FRANK_USB_HOST none CACHE STRING "USB host: native, pio or none")
    else()
        set(FRANK_USB_HOST native CACHE STRING "USB host: native, pio or none")
    endif()
endif()

if(NOT FRANK_SDK)
    set(FRANK_SDK ${CMAKE_CURRENT_LIST_DIR}/frank-sdk)
endif()
include(${FRANK_SDK}/cmake/board.cmake)
if(FRANK_BOARD_VIDEO_BACKEND STREQUAL "")
    message(FATAL_ERROR "frank-micro: ${FRANK_BOARD} has no video output")
endif()

# The video output (frank-sdk FRANK_VIDEO_OUT): HDMI everywhere, VGA on M1,
# M2, PB and OP, composite PAL on M2, the one-pin composite (cvbs) on PB.
set(FRANK_VIDEO_OUT "hdmi" CACHE STRING "Video output: hdmi, vga, composite or cvbs")
if(FRANK_VIDEO_OUT STREQUAL "vga" AND NOT FRANK_BOARD MATCHES "^(M1|M2|PB|OP)$")
    message(FATAL_ERROR "frank-micro: VGA is on M1, M2, PB and OP")
endif()
if(FRANK_VIDEO_OUT STREQUAL "cvbs" AND NOT FRANK_BOARD STREQUAL "PB")
    message(FATAL_ERROR "frank-micro: the one-pin composite (cvbs) is on PB")
endif()
if(FRANK_VIDEO_OUT STREQUAL "composite" AND NOT FRANK_BOARD STREQUAL "M2")
    message(FATAL_ERROR "frank-micro: composite is on M2")
endif()

# The clock: 252 or 504 MHz (every 640x480 output wants a multiple of 126;
# PIO HDMI a multiple of 252). 378 is a setting (F12), not an image.
# Composite runs at 504 only (frank-sdk gotchas/composite-504-only).
set(MICRO_MHZ "252" CACHE STRING "clk_sys in MHz: 252 or 504")
if(FRANK_VIDEO_OUT STREQUAL "composite" AND MICRO_MHZ LESS 504)
    message(STATUS "frank-micro: composite runs at 504 MHz")
    set(MICRO_MHZ 504)
endif()
if(FRANK_VIDEO_OUT STREQUAL "cvbs")
    # 315 exact; 444 and 501 within 1.1 kHz on the subcarrier (frank-sdk cvbs.c)
    set(MICRO_MHZ 501)
    set(FRANK_CPU_MHZ ${MICRO_MHZ})   # or frank-sdk sets its own 315
endif()
if(FRANK_BOARD STREQUAL "TW" AND MICRO_MHZ GREATER 378)
    set(MICRO_MHZ 378)
endif()
if(MICRO_MHZ GREATER_EQUAL 500)   # 504, and the one-pin composite's 501
    set(MICRO_VREG VREG_VOLTAGE_1_65)
elseif(MICRO_MHZ GREATER_EQUAL 378)
    set(MICRO_VREG VREG_VOLTAGE_1_50)
else()
    set(MICRO_VREG VREG_VOLTAGE_1_10)
endif()

# the image's name: <board>_frank-micro_<output>_<MHz>.uf2 (vgapio: VGA on
# PIO; dvi: frank-sdk's murm, plain DVI over PIO)
set(MICRO_OUT_NAME ${FRANK_VIDEO_OUT})
if(FRANK_VIDEO_OUT STREQUAL "vga" AND FRANK_VGA_BACKEND STREQUAL "pio")
    set(MICRO_OUT_NAME vgapio)
endif()
if(FRANK_VIDEO_OUT STREQUAL "hdmi" AND FRANK_HDMI_BACKEND STREQUAL "murm")
    set(MICRO_OUT_NAME dvi)
endif()
set(MICRO_IMAGE frank-micro_${MICRO_OUT_NAME}_${MICRO_MHZ})

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

include(${FRANK_SDK}/pico_sdk_import.cmake)
project(frank-micro C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# version.txt holds "MAJOR MINOR" (release.sh writes it): "1 1" is 1.01
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/version.txt)
file(READ "${CMAKE_CURRENT_LIST_DIR}/version.txt" MICRO_VERSION_RAW)
string(STRIP "${MICRO_VERSION_RAW}" MICRO_VERSION_RAW)
string(REGEX REPLACE "[ \t.]+" ";" MICRO_VERSION_PARTS "${MICRO_VERSION_RAW}")
list(GET MICRO_VERSION_PARTS 0 MICRO_VERSION_MAJOR)
list(GET MICRO_VERSION_PARTS 1 MICRO_VERSION_MINOR)
math(EXPR MICRO_VERSION_MINOR "${MICRO_VERSION_MINOR}")
if(MICRO_VERSION_MINOR LESS 10)
    set(MICRO_VERSION "${MICRO_VERSION_MAJOR}.0${MICRO_VERSION_MINOR}")
else()
    set(MICRO_VERSION "${MICRO_VERSION_MAJOR}.${MICRO_VERSION_MINOR}")
endif()
message(STATUS "frank-micro ${MICRO_VERSION}: ${FRANK_BOARD} (${FRANK_BOARD_NAME}), ${FRANK_VIDEO_OUT}, ${MICRO_MHZ} MHz, console ${FRANK_CONSOLE}")

# a failed allocation returns NULL (b-em checks), no panic nobody sees
add_compile_definitions(PICO_MALLOC_PANIC=0)

pico_sdk_init()
add_subdirectory(${FRANK_SDK} frank-sdk)

# ── BBC Micro (b-em) engine sources ────────────────────────────────────────
set(BEM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/bem)

# The hand-written Thumb-assembly 6502 + hw_event scheduler (fast path).
# OFF falls back to the portable C interpreter (src/bem/6502.c).
option(USE_THUMB_CPU "Use thumb_cpu asm 6502 + hw_event scheduler" ON)

set(THUMB_DIR ${BEM_DIR}/thumb_cpu)
set(THUMB_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/thumb_gen)

if(USE_THUMB_CPU)
    file(MAKE_DIRECTORY ${THUMB_GEN_DIR})
    find_program(RUBY_EXECUTABLE ruby REQUIRED)
    add_custom_command(
        OUTPUT ${THUMB_GEN_DIR}/6502_asm.inl ${THUMB_GEN_DIR}/6502_c.inl
        DEPENDS ${THUMB_DIR}/gen/gen_asm.rb
        WORKING_DIRECTORY ${THUMB_DIR}
        COMMAND ${RUBY_EXECUTABLE} gen/gen_asm.rb
                ${THUMB_GEN_DIR}/6502_asm.inl ${THUMB_GEN_DIR}/6502_c.inl
        COMMENT "Generating thumb_cpu 6502 tables"
        VERBATIM
    )
    set(CPU_SOURCES
        ${THUMB_DIR}/src/cpu/cpu.c
        ${THUMB_DIR}/src/cpu/cpu_asm.S
        ${THUMB_DIR}/src/cpu_mem.c
        ${THUMB_DIR}/src/adapter.c
        ${THUMB_GEN_DIR}/6502_asm.inl
        ${THUMB_GEN_DIR}/6502_c.inl
    )
else()
    set(CPU_SOURCES ${BEM_DIR}/6502.c)
endif()

set(BBC_ENGINE
    ${CPU_SOURCES}
    # b-em core (subset; unused features compiled out via NO_USE_* guards)
    ${BEM_DIR}/acia.c
    ${BEM_DIR}/adc.c
    ${BEM_DIR}/cmos.c
    ${BEM_DIR}/compactcmos.c
    ${BEM_DIR}/compact_joystick.c
    ${BEM_DIR}/compat_wrappers.c
    ${BEM_DIR}/config.c
    ${BEM_DIR}/csw.c
    ${BEM_DIR}/ddnoise.c
    ${BEM_DIR}/disc.c
    ${BEM_DIR}/fdi.c
    ${BEM_DIR}/fdi2raw.c
    ${BEM_DIR}/i8271.c
    ${BEM_DIR}/ide.c
    ${BEM_DIR}/joystick.c
    ${BEM_DIR}/keyboard.c
    ${BEM_DIR}/logging.c
    ${BEM_DIR}/main.c
    ${BEM_DIR}/mem.c
    ${BEM_DIR}/model.c
    ${BEM_DIR}/mouse.c
    ${BEM_DIR}/music2000.c
    ${BEM_DIR}/music4000.c
    ${BEM_DIR}/music5000.c
    ${BEM_DIR}/pal.c
    ${BEM_DIR}/scsi.c
    ${BEM_DIR}/sdf-acc.c
    ${BEM_DIR}/sdf-geo.c
    ${BEM_DIR}/serial.c
    ${BEM_DIR}/sn76489.c
    ${BEM_DIR}/sysacia.c
    ${BEM_DIR}/sysvia.c
    ${BEM_DIR}/tape.c
    ${BEM_DIR}/tapenoise.c
    ${BEM_DIR}/uef.c
    ${BEM_DIR}/uservia.c
    ${BEM_DIR}/via.c
    ${BEM_DIR}/wd1770.c
    ${BEM_DIR}/win.c
    # pico glue: CRTC/ULA timing + rasteriser (X_GUI raw-row path)
    ${BEM_DIR}/pico/video/video.c
    ${BEM_DIR}/pico/video/display.c
    ${BEM_DIR}/pico/video/pixels.S
    ${BEM_DIR}/pico/video/gui_stub.c
    ${BEM_DIR}/pico/audio/audio.c
    ${BEM_DIR}/pico/sector_read/sector_read.c
    ${BEM_DIR}/pico/stub_allegro5/al_stub.cpp
    # embedded ROMs (Model B: os12, basic2, dfs226; Master 128: mos320)
    ${BEM_DIR}/pico/roms/embedded_roms.c
)

# ── the frank port layer, on frank-sdk ───────────────────────────────────────
set(PICO_PORT
    src/frank/main.c             # boot, console, the per-frame hook
    src/frank/micro_video.c            # the BBC framebuffer on frank-sdk's video output
    src/frank/frank_gui.c        # x_gui_* hooks: b-em's rows -> 8bpp framebuffer
    src/frank/micro_audio.c           # SN76489 -> frank_audio, frame pacing
    src/frank/micro_input.c           # keyboards and pads -> b-em key matrix, hotkeys
    src/frank/frank_stubs.c      # host-symbol stubs (midi, wav, garbage mem)
    src/frank/frank_disc.c       # disc images from the SD card -> b-em
    src/frank/frank_loader.c     # SD directory scanner
    src/frank/frank_settings.c   # settings, frank-micro.ini, the clocks guard
    src/frank/frank_screenshot.c # PrintScreen -> BMP on the SD card
    # the menus (src/ui/, frank-build's, frank-idtech1's, frank-c64's and
    # frank-cpc's, in MODE 7's look): the welcome screen, the file browser, the
    # menu over the paused BBC, the settings; their screen the emulator's
    # SRAM (micro_mem.c)
    src/frank/micro_mem.c
    src/frank/micro_ui.c
    src/frank/ui_hal_pico.c
    src/ui/gfx.c
    src/ui/palette.c
    src/ui/fonts.c
    src/ui/pixfont.c
    src/ui/theme.c
    src/ui/ui_core.c
    src/ui/bbcinfo.c
    src/ui/browser_view.c
    src/ui/browser.c
    src/ui/settings_ui.c
    src/ui/ingame.c
    src/ui/welcome.c
)

add_executable(frank-micro ${BBC_ENGINE} ${PICO_PORT})

# the CRT look: frank-sdk's, on HSTX HDMI only
set(MICRO_CRT 0)
if(FRANK_VIDEO_OUT STREQUAL "hdmi" AND NOT FRANK_HDMI_BACKEND MATCHES "pio|murm" AND NOT FRANK_BOARD_VIDEO_BACKEND STREQUAL "pio")
    set(MICRO_CRT 1)
endif()

target_include_directories(frank-micro PRIVATE
    src
    src/frank
    src/ui
    src/frank/vendor
    src/bem
    src/bem/pico
    src/bem/pico/video
    src/bem/pico/audio
    src/bem/pico/x_gui
    src/bem/pico/stub_allegro5/include
    src/bem/pico/roms
    src/bem/pico/sector_read
    src/bem/thumb_cpu/src
    src/bem/thumb_cpu/src/cpu
)

target_compile_definitions(frank-micro PRIVATE
    FRANK_CPU_MHZ=${MICRO_MHZ}
    FRANK_VREG=${MICRO_VREG}
    MICRO_VERSION="${MICRO_VERSION}"
    MICRO_BOARD_ID="${FRANK_BOARD}"
    MICRO_BOARD_NAME="${FRANK_BOARD_NAME}"
    PICO_BUILD=1
    PICO_ON_DEVICE=1
    FRANK_PERF_TIMING_HACKS=1
    LSB_FIRST=1
    # the sound rings: b-em hands over 882 samples (28 ms) at a time
    FRANK_AUDIO_RING=4096
    FRANK_HDMI_AUDIO_RING=4096
    # the menus are 640x480 (frank-sdk's line buffers that wide, no wider);
    # the CRT look on HSTX HDMI (7 KB of tables)
    FRANK_VIDEO_MAX_W=640
    FRANK_VIDEO_CRT=${MICRO_CRT}
    FRANK_CONSOLE_LINE=256
    # malloc: the BBC's 64K RAM and 16K sideways RAM banks stay in SRAM
    # (frank-sdk sends blocks over 14K to PSRAM by default)
    FRANK_SRAM_SMALL=131072
    # ── b-em build config ───────────────────────────────────────────────
    BEM
    USE_MEMORY_POINTER
    HAVE_STPCPY
    VERSION=\"frank-micro\"
    X_GUI                 # use x_gui.h raw 16bpp row abstraction (not scanvideo)
    SINGLE_CORE           # core 1 is the video output; no core-1 video
    FRANK_MAIN            # disable al_stub main(); frank provides main()
    MODEL_MASTER          # boot as BBC Master 128 by default
    NO_USE_KEYCODE_MAP
    # feature trims (match kilograham pico defaults)
    NO_USE_TUBE NO_USE_DEBUGGER NO_USE_SID NO_USE_SAVE_STATE NO_USE_VDFS
    NO_USE_UEF NO_USE_CSW NO_USE_MMB NO_USE_IDE NO_USE_ADC NO_USE_MOUSE
    NO_USE_MUSIC5000 NO_USE_SCSI NO_USE_FDI NO_USE_I8271 NO_USE_ALLEGRO_GUI
    NO_USE_JOYSTICK NO_USE_PAL NO_USE_COMPACT NO_USE_CMD_LINE
    NO_USE_SOUND_FILTER NO_USE_SET_SPEED NO_USE_NULA_ATTRIBUTE
    NO_USE_NULA_PIXEL_HSCROLL NO_USE_DD_NOISE NO_USE_WRITABLE_CONFIG
    NO_USE_CLOSE NO_USE_CMOS_SAVE NO_USE_RAM_ROMS NO_USE_MIDI
    # rasteriser options (match kilograham)
    TILE8 MODE7_TILE8 USE_CRTC0_0_OPTIMIZATION LOOK_MA_NO_MA
    USE_MEM_DDNOISE USE_DDNOISE_8
    NO_USE_KEY_LOOKUP NO_USE_DISC_WRITE SHORTCIRCUIT_KEYBOARD_POLL
    USE_SECTOR_READ       # disc images streamed sector-by-sector from SD
    FRANK_INDEX_PIXELS=1  # rows carry BBC colour numbers, not RGB555 (frank_gui.c)
    PIOC_PRINTF_SUPPORT_FLOAT=0 PIOC_PRINTF_SUPPORT_LONG_LONG=0
)

if(USE_THUMB_CPU)
    target_compile_definitions(frank-micro PRIVATE
        USE_PICO_CPU
        USE_HW_EVENT
        THUMB_CPU_BEEB
        THUMB_CPU_USE_ASM=1
        CPU_ASM_INLINE_BREAKOUT
    )
    target_include_directories(frank-micro PRIVATE ${THUMB_GEN_DIR})
    target_link_libraries(frank-micro hardware_interp)
endif()

target_compile_options(frank-micro PRIVATE
    -O2
    -ffunction-sections -fdata-sections
    -fno-strict-aliasing
    -Wno-unused-parameter
    -Wno-unused-variable
    -Wno-unused-function
    -Wno-unused-but-set-variable
    -Wno-sign-compare
    -Wno-missing-braces
    -Wno-implicit-fallthrough
    -Wno-pointer-sign
    -Wno-incompatible-pointer-types
    -Wno-char-subscripts
    -Wno-format
    -Wno-parentheses
)
# code core 1 runs from SRAM must not become calls to memcpy in flash
set_source_files_properties(src/frank/micro_video.c
    PROPERTIES COMPILE_OPTIONS "-fno-tree-loop-distribute-patterns")

target_link_libraries(frank-micro
    pico_stdlib pico_multicore hardware_dma hardware_pio hardware_clocks
    hardware_interp hardware_sync
    frank_video frank_audio frank_storage frank_input
)

# frank-sdk: the platform, the console, the image
frank_firmware(frank-micro NAME ${MICRO_IMAGE})
