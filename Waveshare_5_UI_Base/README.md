# Waveshare 5 UI Base

Base version **1.0.0**. Standalone PlatformIO/Arduino project for the **Waveshare ESP32-S3-Touch-LCD-5B, 1024 x 600 capacitive touch version**. The 800 x 480 model named `ESP32-S3-Touch-LCD-5` requires a different configuration.

This folder is independently buildable and can be copied out of its enclosing workspace. It contains no application protocols or vehicle features. Keep the base focused on display, touch, widgets and navigation; build future applications in copies or branches.

## Hardware source of truth

Verified against Waveshare repository commit `a7b179dbfccea8121c88770d8a3c53e5a84b1024`:

- [Official 5B board configuration](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-5/blob/a7b179dbfccea8121c88770d8a3c53e5a84b1024/examples/Arduino/libraries/ESP32_Display_Panel/src/board/supported/waveshare/BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_5_B.h)
- [Official CH422G driver](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-5/blob/a7b179dbfccea8121c88770d8a3c53e5a84b1024/examples/Arduino/libraries/ESP32_IO_Expander/src/port/esp_io_expander_ch422g.c)
- [Official GT911 driver](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-5/blob/a7b179dbfccea8121c88770d8a3c53e5a84b1024/examples/Arduino/libraries/ESP32_Display_Panel/src/drivers/touch/port/esp_lcd_touch_gt911.c)
- [Official SD pin inventory](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-5/blob/a7b179dbfccea8121c88770d8a3c53e5a84b1024/examples/Arduino/examples/03_SD_Test/waveshare_sd_card.h)
- [Official USB routing example](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-5/blob/a7b179dbfccea8121c88770d8a3c53e5a84b1024/examples/Arduino/examples/03_SD_Test/03_SD_Test.ino)
- [Product/model table](https://www.waveshare.com/product/mcu-tools/esp32-s3-touch-lcd-5.htm) and [hardware resources/schematic](https://docs.waveshare.com/ESP32-S3-Touch-LCD-5/Resources-And-Documents)

All board values are centralized in `include/BoardConfig.h`. PlatformIO must additionally specify the flash/PSRAM build settings before C++ compilation.

| Function | Configuration |
| --- | --- |
| Module | ESP32-S3-WROOM-1-N16R8; 16 MB QIO flash, 8 MB octal PSRAM |
| LCD | ST7262, parallel RGB, RGB565, 1024 x 600, no SPI command channel |
| RGB D0..D15 | GPIO 14, 38, 18, 17, 10, 39, 0, 45, 48, 47, 21, 1, 2, 42, 41, 40 |
| HSYNC / VSYNC / DE / PCLK | GPIO 46 / 3 / 5 / 7 |
| RGB timings | 21 MHz, falling-edge PCLK; H pulse/back/front 24/160/160; V 2/23/12 |
| Shared I2C | SDA GPIO8, SCL GPIO9, 400 kHz |
| Touch | GT911 at 0x5D; INT GPIO4; reset CH422G IO1 |
| LCD reset | CH422G IO3, active low |
| Backlight | CH422G IO2, active high, digital switch only |
| USB routing | CH422G IO5 held low for USB |
| SD inventory only | MOSI GPIO11, SCK GPIO12, MISO GPIO13; CS CH422G IO4, held high |

The CH422G's register commands use distinct 7-bit I2C addresses: 0x24 for output mode and 0x38 for IO0..7 output values. The library's nominal 0x20 address is not an ordinary register-addressed device interface. `BoardIo` owns the output shadow so backlight writes preserve reset and selection signals.

Startup configures PSRAM through Arduino, verifies physical chip capacity and a 64 KiB allocation with two address-dependent patterns, initializes I2C/expander with backlight off, resets LCD low 10 ms/high 100 ms, and starts RGB scanout. Touch reset drives INT low for 10 ms, reset low for 100 ms, then high for 200 ms before releasing INT to input. The GT911 product ID and configured coordinate dimensions are read before accepting touch. There is no additional display power-enable signal in the official board sequence. Backlight turns on after hardware initialization, immediately before rendering the demo.

## Build and upload

Open **this folder** as the PlatformIO project:

```powershell
pio run
pio run -t upload --upload-port COMx
pio device monitor --port COMx --baud 115200
```

Use the board's **UART-labelled USB-C port** for upload and serial debugging through its USB serial bridge. This firmware uses Serial only for debug text. USB CDC on boot is disabled. No application UART protocol is present. A board upload was not performed during creation.

Dependencies are pinned in `platformio.ini`: pioarduino 55.03.312-1 (Arduino ESP32 3.3.12 / ESP-IDF 5.5.5), Adafruit GFX 1.12.4, Adafruit BusIO 1.17.4, and bundled Wire/esp_lcd. The modern Arduino core supplies RGB bounce-buffer support; the older PlatformIO Arduino 2 core is not a drop-in substitute.

On Windows ARM, use x64 Python for the build tools if native ARM Python attempts to compile missing dependency wheels. Use a short PlatformIO core directory to avoid SDK extraction path limits. Set `UV_LINK_MODE=copy` when cloud storage rejects hard links. An optional isolated cache can be configured as follows; choose a location suitable for your machine:

```powershell
$env:PLATFORMIO_CORE_DIR = 'C:\pio-cache'
$env:UV_LINK_MODE = 'copy'
pio run
```

## Public interfaces and integration

- `DisplayManager`: `begin(BoardIo&)`, `clear()`, `setRotation(0..3)`, `width()`, `height()`, `drawText()`, `fillRect()`, `drawRect()` and GFX drawing primitives. The RGB controller and framebuffer remain internal.
- `TouchInput`: `begin(BoardIo&, DisplayManager&)`, `update()`, `isPressed()`, `justPressed()`, `justReleased()`, `x()`, `y()`. Read edge flags immediately after each update. A packet with no new sample preserves the previous state. A bus/protocol error returns false and the base stops interaction.
- `BacklightManager`: `begin(BoardIo&)`, `setBacklightPercent(int)`, `requestedPercent()`, `effectivePercent()`.
- `UiScreens`: `begin()`, `handleTouch()`, `update()`, `setRotation()` and `setNumericValue()`.
- `UiWidgets`: generic header, card, value card, button, progress bar, connection indicator and message box functions.
- `StatusBar` and `NavigationBar`: reusable health indicators and three generic tabs.
- `UiTypes.h`: `ConnectionState`, `StatusState`, `NumericValue`, `TextValue`, `ProgressState`, `Bounds`.

The UI uses GFX's built-in bitmap font with configured scales. Theme colors are centralized in `UiTheme.cpp`; dimensions, spacing, scheduling, font scales and version information are in `UiConfig.h`.

### Rotation and touch coordinates

Default rotation 0 is landscape: X 0..1023, Y 0..599. Rotation 2 retains those bounds. Rotations 1 and 3 are portrait: X 0..599, Y 0..1023. Touch follows the display rotation automatically. Do not independently rotate touch in application code. Use `UiScreens::setRotation()` for the supplied demo so its layout is rebuilt too.

Raw GT911 coordinates are normalized from its reported configuration to panel pixels, then transformed with the inverse of the drawing transform. Official swap/invert defaults are all false. No calibration file is required. The first reported contact is exposed; multi-touch gestures and stable contact tracking are not implemented.

### Backlight limitation

This hardware has no ESP32 PWM backlight pin. **Requested 80% means effective 100% ON.** Requests are clamped to 0..100; 0 turns the light off and every nonzero request turns it on. The demo reports both request and effective output. There is no low-frequency I2C software PWM, which would cause flicker and bus contention. True dimming requires different hardware or a verified hardware modification.

### Scheduling and application data

Touch polling runs every 10 ms. Dirty UI regions are processed every 50 ms (20 Hz). Timing uses unsigned `millis()` subtraction for rollover safety. Reset waits occur only at boot; the normal loop contains no `delay()`. Full redraws occur at startup, tab changes, rotation changes and fatal error display. RGB scanout itself necessarily runs continuously.

Provide a derived application's own data and call, for example:

```cpp
screens.setNumericValue({"VALUE", 42.5f, "units", true});
```

The setter copies formatted strings, flags only changed data, and renders the value on PAGE 2. PAGE 2 also demonstrates a static progress bar and a disconnected indicator; there is no networking. PAGE 3 is a placeholder. PAGE 1 has three press counters, four corner test regions, live coordinates, hardware status and brightness information.

## Validation and limitations

Hardware initialization failures stop subsequent stages. A fatal error is printed on Serial and displayed if the framebuffer is available. PSRAM failure precedes display creation, so an on-screen message cannot be guaranteed in that case. RGB has no readback channel: a successful driver start does not prove the glass or cable is working. Backlight I2C acknowledgement likewise cannot verify emitted light.

The framebuffer consumes 1,228,800 bytes of PSRAM; two 10-line bounce buffers need approximately 40 KiB of internal RAM. Dynamic allocations are additional to the static RAM reported by the linker. A single framebuffer keeps the base small; updates are not synchronized to VSync, so tearing can occur. Hardware responsiveness, drift resistance, mapping orientation and sustained update performance must be checked on the actual board before calling this a known-good base.

Hardware acceptance checklist:

1. Confirm PCB/model is the 1024 x 600 touch 5B variant; connect stable power.
2. Capture boot output. Confirm PSRAM, Display, Touch and Backlight all report OK and `UI Base Ready` appears.
3. Inspect colors, edges and text; leave it running to check for drift/flicker.
4. Press/release each corner region and button. Verify correct region, coordinates, release response and counters.
5. Switch all tabs. Exercise rotations 0, 1, 2 and 3 and verify corners again.
6. Test backlight requests 0, 80 and 100; verify documented on/off behavior.
7. Feed changing generic values at 10-20 Hz and check touch response during updates.
8. Only after these pass, tag/copy this folder as your proven base.

## Files created

```text
Waveshare_5_UI_Base/
  .gitignore
  platformio.ini
  README.md
  include/
    BoardConfig.h
    UiConfig.h
    UiTypes.h
    core/
      BoardIo.h
      CoordinateMapping.h
      DisplayManager.h
      TouchInput.h
      BacklightManager.h
      SystemStatus.h
    ui/
      UiTheme.h
      UiWidgets.h
      UiScreens.h
      StatusBar.h
      NavigationBar.h
  src/
    main.cpp
    core/
      BoardIo.cpp
      DisplayManager.cpp
      TouchInput.cpp
      BacklightManager.cpp
      SystemStatus.cpp
    ui/
      UiTheme.cpp
      UiWidgets.cpp
      UiScreens.cpp
      StatusBar.cpp
      NavigationBar.cpp
  tests/
    coordinate_mapping.cpp
```

29 source/configuration/documentation files. Build products and downloaded project libraries are under ignored `.pio/`.

## Build result — 2026-10-13

| Check | Result |
| --- | --- |
| Initial PlatformIO scaffold | PASS |
| Display/touch/expander/backlight/PSRAM stage compilation | PASS |
| Complete UI/demo/navigation compilation | PASS |
| Final physical-PSRAM-capacity correction compilation | PASS |
| Coordinate compile-time assertions | PASS: sampled inverse mappings in all four rotations, known corners, raw-resolution scaling and clipping |
| Flash program usage | 373,904 / 6,553,600 bytes (5.7% of application partition) |
| Static RAM usage | 24,440 / 327,680 bytes (7.5%); excludes dynamic framebuffer/bounce buffers |
| Application binary file size | 379,952 bytes |
| Binary headers and hashes | ESP32-S3, 16 MB, 80 MHz; image checksums and validation hashes valid |
| Physical PSRAM result | NOT RUN ON BOARD; capacity and allocation/readback checks implemented |
| Physical display, touch, backlight tests | NOT RUN ON BOARD |
| Firmware upload | Not performed |

The generic PlatformIO board profile retains an N8/no-PSRAM label in its build banner. This project overrides that profile with 16 MB flash and `qio_opi`. The selected SDK confirms octal PSRAM at 80 MHz and QIO flash. Image headers use DIO for initial boot, as deliberately selected by the platform's QIO boot-image builder.

Generated artifacts:

- `.pio/build/waveshare_5b/firmware.bin`: application image; PlatformIO handles the correct upload offsets.
- `.pio/build/waveshare_5b/firmware.factory.bin`: combined bootloader/partition/application image for offset 0.
- `.pio/build/waveshare_5b/firmware.elf`: symbols and linked firmware.
- `.pio/build-final.log`: final successful build output.

Run the compile-time coordinate tests from this project directory using the build toolchain:

```powershell
$pioCoreDir = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' }
& (Join-Path $pioCoreDir 'packages/toolchain-xtensa-esp-elf/bin/xtensa-esp32s3-elf-g++.exe') -std=c++17 -Iinclude -c tests/coordinate_mapping.cpp -o .pio/mapping.o
```

This is a **compile-validated foundation awaiting hardware acceptance**, not yet a hardware-proven release. No claims of physical PSRAM/display/touch/backlight success or measured 20 Hz responsiveness are made.
