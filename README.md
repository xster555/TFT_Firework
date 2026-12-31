English | [简体中文](README_CN.md)

# TFT Firework

A real-time night-sky fireworks show for ESP32-S3 display boards. On power-up, shells automatically launch above a city skyline as building window lights gradually illuminate with the cadence of salvos and a rippling lake reflects the stars and sparks below. Double-press the launch key to summon a fire dragon that sweeps across the sky, coils at center screen into golden embers, and erupts into a golden ring followed by a colorful burst.

This repository contains complete PlatformIO firmware for four ESP32-S3 boards alongside the reusable `TFTFireworks` rendering library.

## Key Features

- **13 Burst Styles**: Randomly launches Sphere, Ring, Willow, Chrysanthemum, Palm, Double, Heart, Star, Flower, Spiral, Cascade, Crackle Ball, and Comet shells, with roughly one-third using rainbow palettes.
- **Dynamic Night Sky & Fire Dragon**: Twinkling stars, shooting-star groups, dynamic city window lights, and real-time lake reflections; the fire dragon follows its head trajectory, coils at center screen into golden embers, and triggers a two-stage finale.
- **Built-In Settings Menu (Chinese UI) with NVS Persistence**: Configure auto-fireworks, auto-dragon, meteor interval, screen rotation, FPS overlay, and board-specific options. Only modified settings are written to ESP32 NVS and restored across power cycles.
- **Multi-Board Support & Hardware-Specific Interactions**: Ready out of the box for four ESP32-S3 display boards. Waveshare 2.16 adds a fingertip spark vortex, shake-to-launch salvos, and battery readout; LilyGo T-Embed CC1101 adds an 8-LED WS2812 ring synced to explosions and the fire dragon, BQ27220 battery readout, and deep-sleep power-off.

## Supported Boards

Select the matching PlatformIO environment in [platformio.ini](platformio.ini) according to your board and panel bus. The two LilyGo T-Display-S3 models use different display drivers and button pins—do not mix their environments.

| Board | Display & Bus | Hardware Highlights | PlatformIO Environment |
| --- | --- | --- | --- |
| LilyGo T-Display-S3 (Default) | ST7789V, 320 × 170, 8-bit parallel | Default target, buttons GPIO 0 / 14 | `lilygo-t-display-s3` |
| [LilyGo T-Display-S3 AMOLED](https://github.com/Xinyuan-LilyGO/T-Display-S3-AMOLED) (1.91" non-touch) | RM67162, 536 × 240, 80 MHz QSPI | PSRAM, buttons GPIO 0 / 21 | `lilygo-t-display-s3-amoled` |
| [LilyGo T-Embed CC1101](https://wiki.lilygo.cc/products/t-embed-series/t-embed-cc1101/) | ST7789V, 320 × 170, 40 MHz SPI | 16 MB Flash / OPI PSRAM, rotary encoder + side key, 8× WS2812, BQ27220 | `lilygo-t-embed-cc1101` |
| [Waveshare ESP32-S3-Touch-AMOLED-2.16](https://docs.waveshare.net/ESP32-S3-Touch-AMOLED-2.16/) | CO5300, 480 × 480, 80 MHz QSPI | 16 MB Flash / OPI PSRAM, CST92xx touch + QMI8658 + AXP2101 | `waveshare-esp32-s3-touch-amoled-2-16` |

> **Verify hardware revision before flashing T-Display-S3 AMOLED:**
> - The default build targets **V1.0** (drives GPIO 38 LOW to turn off the green status LED).
> - For **V2.0** (requires GPIO 38 HIGH to power the panel), add an indented `-DFW_AMOLED_V2` line under `[env:lilygo-t-display-s3-amoled]` → `build_flags` in `platformio.ini`, keeping all other flags intact.
> - **The touch variant of T-Display-S3 AMOLED is not supported by this configuration**: its touch interrupt uses GPIO 21, which conflicts with the DOWN button pin.

## Installation, Build & Upload

### 1. Prerequisites

Install Git and [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html). If you use VS Code, you can install the **PlatformIO IDE** extension and run commands in its built-in terminal.

### 2. Clone the Repository

Clone the repository and enter the project root containing `platformio.ini`:

```sh
git clone https://github.com/xster555/TFT_Firework.git
cd TFT_Firework
pio --version
```

### 3. Build, Upload & Monitor

Connect your board using a data-capable USB cable and run `pio device list` to confirm the serial port. Then run **only the command group for your board** (build, upload, and open the 115200-baud serial monitor; run only the first command to verify compilation).

> Internet access is required on the first build so PlatformIO can fetch the `espressif32` platform, Arduino framework, and `bodmer/TFT_eSPI@^2.5.43`. Only `lilygo-t-display-s3-amoled` additionally depends on upstream `Arduino_GFX` v1.4.7 (fetched via the GitHub release archive configured in `platformio.ini`). Display pin definitions and pre-rendered Chinese menu bitmaps are bundled in the repository—no manual edits to library files are needed.

**LilyGo T-Display-S3 (TFT, default environment)**

```sh
pio run
pio run -t upload
pio device monitor -e lilygo-t-display-s3
```

**LilyGo T-Display-S3 AMOLED**

```sh
pio run -e lilygo-t-display-s3-amoled
pio run -e lilygo-t-display-s3-amoled -t upload
pio device monitor -e lilygo-t-display-s3-amoled
```

**LilyGo T-Embed CC1101**

```sh
pio run -e lilygo-t-embed-cc1101
pio run -e lilygo-t-embed-cc1101 -t upload
pio device monitor -e lilygo-t-embed-cc1101
```

**Waveshare ESP32-S3-Touch-AMOLED-2.16**

```sh
pio run -e waveshare-esp32-s3-touch-amoled-2-16
pio run -e waveshare-esp32-s3-touch-amoled-2-16 -t upload
pio device monitor -e waveshare-esp32-s3-touch-amoled-2-16
```

### 4. First-Run Verification

After rebooting, the display should show the night sky, a bottom key-hint bar, and automatically launching fireworks. Verify basic operation in order:

1. Short-press **UP**: manually launches a single shell and fades out the hint bar.
2. Double-press **UP**: summons the fire dragon to sweep across the sky, coil, and burst.
3. Ensure **GPIO 0 (BOOT)** is released when resetting the board so it does not enter download mode.

## Interactive Controls

### Show Mode

| Board | UP (Single / Dragon / Clear) | DOWN (9-Shell Salvo / Rainbow Fan) | Notes |
| --- | --- | --- | --- |
| T-Display-S3 TFT | GPIO 0 | GPIO 14 | — |
| T-Display-S3 AMOLED | GPIO 0 | GPIO 21 | — |
| T-Embed CC1101 | Encoder press (GPIO 0) | Side key (GPIO 6) | Encoder rotation is ignored in Show Mode |
| Waveshare 2.16 | BOOT (GPIO 0) or tap/hold left half | GPIO 18 or tap right half | Holding the right half triggers the fingertip vortex |

Common action rules:

- **Short-press UP**: Launches 1 random shell. If two short presses are released within **400 ms**, both shells launch and the fire dragon is summoned.
- **Long-press UP (~900 ms)**: Clears all active fireworks, dragon, and queued shells while keeping auto-show timers active.
- **Short-press DOWN**: Queues a **9-shell** salvo.
- **Long-press physical DOWN (~900 ms) — Rainbow Fan**: Launches seven shells in a fan from the center of the shoreline; three colored ring pairs burst sequentially from the edges inward, finishing with a golden five-pointed star at center. Releasing does not trigger a 9-shell salvo. If fewer than seven shell slots are available, the launch is skipped. On Waveshare 2.16, hold physical GPIO 18 (holding the right touchscreen half remains the fingertip vortex).

![Rainbow Fan 320 × 170 simulation](docs/rainbow-fan.gif)

### Waveshare 2.16 Exclusives: Fingertip Vortex & Shake-to-Launch

Waveshare 2.16 splits the touchscreen into left and right halves that automatically follow 180° screen rotation. Each press locks to its initial half until release. The left half supports single-tap launch, double-tap dragon, and 900 ms long-press clear.

- **Fingertip Vortex (hold right half)**: Available only in Show Mode. A quick tap launches a 9-shell salvo; holding the right half for at least **150 ms** lets you drag a spark vortex across the entire screen, continuously emitting warm gold/white sparks while pulling and swirling nearby particles. The vortex stops on release, after **180 ms** without touch reports, or upon entering the menu, releasing particles along their current velocities without triggering a trailing salvo.
- **Shake-to-Launch (QMI8658)**: Off by default. When set to **Low / Medium / High** in the menu, **4** threshold-crossing reversals of acceleration deviation within **600 ms** trigger a 9-shell salvo, followed by an **800 ms** cooldown. Disabling this option skips per-frame IMU reads. Note: the negative threshold for Low sensitivity (`-0.90 g`) has not yet been hardware-calibrated.

### T-Embed CC1101 Exclusives: RGB Ring, Battery Gauge & Deep Sleep

- **8-LED WS2812 RGB Ring (GPIO 14)**: Configure mode and brightness on menu page 3. In **Fireworks Sync** mode, the ring previews with a warm pulse inside the menu; in Show Mode it mirrors explosion flash colors and fades to dark when idle. When the fire dragon is triggered (by double-clicking the encoder or via auto-dragon), a golden point with a red-orange tail orbits the ring, accelerates during coiling, lights the entire ring in gold, and finishes with a fading rainbow.
- **BQ27220 Battery Display**: Toggle on menu page 4. The badge polls the BQ27220 fuel gauge every **5 seconds** in the top-right corner, displaying `--%` on read failure. When FPS display is enabled, the battery badge automatically shifts below it.
- **Deep-Sleep Power Off & Side-Key Wake**: Enter the menu, rotate the encoder back one detent to select the last item (`关机` / Power Off), and hold the knob for ~1 second. The device saves settings to NVS, shuts off the display and RGB ring, and enters ESP32 deep sleep. Press the **side key (GPIO 6)** to wake. Note that deep sleep still draws standby current.

### Settings Menu & NVS Persistence

After pressing the menu combo, **release both keys before navigating**. Each page shows 2 items and wraps automatically. After **30 seconds** of inactivity with all keys released, settings are saved and the menu closes automatically.

| Board | Open Menu | Navigate Item | Adjust Value | Save & Exit |
| --- | --- | --- | --- | --- |
| Both T-Display-S3 models | UP + DOWN | UP | DOWN | UP + DOWN |
| T-Embed CC1101 | Encoder press + Side key | Rotate encoder either way | Press encoder | Short-press side key |
| Waveshare 2.16 | BOOT + GPIO 18 or short-press PWR | Right half or GPIO 18 | Left half or BOOT | BOOT + GPIO 18 or short-press PWR |

> On Waveshare 2.16, only physical buttons open or close the settings menu; combining touch with a physical key will not accidentally toggle it. Long-pressing PWR remains controlled by the AXP2101 PMIC.

| Setting (Menu Label) | Applicable Boards | Default | Options |
| --- | --- | --- | --- |
| Brightness (`屏幕亮度`) | Both AMOLED boards | 82% (208/255) | 10%, 25%, 50%, 75%, 82%, 100% |
| Rotation (`屏幕方向`) | All | Default (rotation 3) | Default (3), Flipped (1, 180°) |
| Auto Fireworks (`自动烟花`) | All | Random (~0.9–2.6 s) | Random, 0.5, 1, 2, 3, 5, 10 s, Off |
| Auto Dragon (`自动火龙`) | All | Off | Off, 15, 30 s, 1, 2, 5, 10 min |
| Meteor Interval (`流星间隔`) | All | 10 s | 2, 3, 5, 10, 15, 30 s, 1 min, Off |
| Shake Launch (`摇晃发射`) | Waveshare 2.16 | Off | Off, Low, Medium, High |
| Ring Mode (`灯环模式`) | T-Embed CC1101 | Fireworks Sync | Off, Fireworks Sync, Rainbow Flow, Warm Solid |
| Ring Brightness (`灯环亮度`) | T-Embed CC1101 | Low | Low, Medium, High |
| Show FPS (`显示 FPS`) | All | Off | Off, On |
| Show Battery (`显示电量`) | T-Embed CC1101, Waveshare 2.16 | On | On, Off (independent of FPS) |
| Power Off (`关机`) | T-Embed CC1101 | Action | Hold encoder ~1 s to enter deep sleep |

Runtime and persistence notes:

- **NVS Storage**: Only changed values are written to ESP32 NVS (namespace `fireworks`) upon exiting the menu and restored on boot.
- **Menu Pause**: Animation and all timers pause while the menu is open. Exiting resumes seamlessly from the paused frame; any modified intervals restart from the exit timestamp.
- **Meteor & Dragon Pacing**: Shooting stars appear in groups of 1–3 with ±30% timing jitter around the configured interval. Manually summoning the dragon resets the auto-dragon countdown. Auto-fireworks pause while the dragon is active and resume at least **1.5 s** after its colorful burst; manual launches remain responsive throughout.

## Troubleshooting

- **Serial port not found or upload fails**
  - Verify your USB cable carries data and no other serial monitor holds the port; check available ports with `pio device list`.
  - When multiple boards are attached, append `--upload-port COM3` to upload commands and `--port COM3` to monitor commands (replace `COM3` with your port).
  - In non-interactive terminals where `pio device monitor` cannot attach, install `pyserial` and run `python tools/read_serial.py COM3 30` to capture 30 seconds of serial output (the script toggles DTR/RTS to reset the board).
- **Build succeeds with a blank screen, or missing header errors**
  - Check the environment flag: omitting `-e` builds only `lilygo-t-display-s3` (TFT).
  - On T-Display-S3 AMOLED, confirm whether your board revision requires `-DFW_AMOLED_V2` (GPIO 38 polarity).
  - T-Embed CC1101 and Waveshare 2.16 require `16MB` flash and `qio_opi` PSRAM settings—use their dedicated environments directly.
  - If the default TFT build cannot find `Setup206_LilyGo_T_Display_S3.h`, run `pio` from the repository root and keep the relative `-include` path and `-DUSER_SETUP_LOADED` in `platformio.ini`.
- **Viewing FPS and performance diagnostics**
  - Enable **Show FPS** (`显示 FPS`) in the menu to display a ~0.5 s rolling FPS counter in the top-right corner, or open the 115200-baud serial monitor for telemetry logged every ~2 seconds (example from TFT):

```text
fps 37.4  particles 56  stars 4  dragon 0  bg 3872us  draw 3532us  push 24929us  sky 274x136
```

  - Fields: `particles` (active sparks), `stars` (currently twinkling stars), `dragon` (fire dragon active flag), `sky` (dirty-rectangle dimensions pushed for the sky), and `bg / draw / push` (background, draw, and transfer durations in microseconds).
  - Waveshare 2.16 overlaps lake reflection rendering and sky DMA transfer across both cores (`draw` and `push` run concurrently); evaluate overall performance directly from `fps`.

## Code Structure & Porting

- [src/main.cpp](src/main.cpp): Arduino entry point. [src/app/](src/app/) handles the main loop and NVS persistence; [src/boards/](src/boards/) defines board pinouts and power/display setup; [src/services/](src/services/) handles button timing, touch zones, and gestures.
- [src/ui/MenuView.h](src/ui/MenuView.h) & [src/ui/MenuLabels.h](src/ui/MenuLabels.h): Settings menu renderer and pre-generated 2-bit glyph bitmaps. After editing menu text, regenerate bitmaps with Pillow and Noto Sans SC Variable via [tools/menu_labels.py](tools/menu_labels.py).
- [lib/TFTFireworks/src/Fireworks.cpp](lib/TFTFireworks/src/Fireworks.cpp): Shared resolution-aware fireworks engine scaled from a 320 × 170 reference canvas. The dragon traces its head path history, turns into golden embers from the tail while coiling, and bursts into a golden ring at ~3.15 s followed by a colorful burst at ~3.40 s.
- [src/drivers/display/](src/drivers/display/): Display adapters for the two AMOLED panels. The sky uses dirty-region/tiled updates while the lake refreshes every frame; Waveshare 2.16 drives the ESP32 SPI peripheral directly with dual 8 KiB DMA buffers, with touch coordinate mapping referencing the [Waveshare Arduino examples](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/tree/main/examples/arduino).
- Peripheral drivers: [src/drivers/input/CST92xx.cpp](src/drivers/input/CST92xx.cpp) (CST92xx touch), [src/drivers/power/AXP2101.cpp](src/drivers/power/AXP2101.cpp) (AXP2101 PMIC/battery), [src/drivers/sensors/QMI8658.cpp](src/drivers/sensors/QMI8658.cpp) (QMI8658 IMU), [src/services/ShakeDetect.h](src/services/ShakeDetect.h) (shake detector), [src/drivers/Ring.cpp](src/drivers/Ring.cpp) (RMT WS2812 ring), and [src/drivers/power/BQ27220.h](src/drivers/power/BQ27220.h) (BQ27220 fuel gauge). On startup, T-Embed CC1101 drives CC1101 and TF-card chip-select lines HIGH to prevent SPI bus contention with the display.

To port the fireworks engine to another display, see [lib/TFTFireworks/README.md](lib/TFTFireworks/README.md) and the minimal example [lib/TFTFireworks/examples/Basic/Basic.ino](lib/TFTFireworks/examples/Basic/Basic.ino): configure `TFT_eSPI` pins and panel size, initialize the display and rotation, check `begin()`, and call `update()` in `loop()`. The RGB565 off-screen sprite requires ~2 bytes per pixel; PSRAM is recommended for larger panels.

## Testing & Contributing

After modifying shared code, build all four environments from the project root and run the self-contained host test suite. Host tests require **Python 3** and a **C++17** compiler (`g++` or MSVC from a Developer Command Prompt):

```sh
pio run -e lilygo-t-display-s3 -e lilygo-t-display-s3-amoled -e lilygo-t-embed-cc1101 -e waveshare-esp32-s3-touch-amoled-2-16
python test/host/run.py
```

GitHub Actions CI automatically runs all four PlatformIO builds and the host test suite on pushes and pull requests.

What `python test/host/run.py` verifies:

- [test/host/shake_check.cpp](test/host/shake_check.cpp): Standalone unit tests for shake detection and threshold boundaries via `src/services/ShakeDetect.h`.
- [test/host/input_check.cpp](test/host/input_check.cpp) & [test/host/menu_check.cpp](test/host/menu_check.cpp): Button timing, touch mapping, all four board menu configurations, and simulated NVS writes.
- [test/host/check.cpp](test/host/check.cpp): Multi-resolution scaling, menu pause/resume consistency, building window activity, and fingertip vortex attraction, swirl, emission, release scatter, and off-state invariance.
- **Self-contained 720-frame pixel consistency**: Renders 720 frames at each of the three resolutions—320 × 170 verifies that incremental panel transfers match the full RGB565 frame buffer pixel for pixel; 536 × 240 and 480 × 480 verify that tiled updates match full-rectangle redraws pixel for pixel.

Contribution guidelines:

- **Issues**: Include board model, hardware revision, PlatformIO environment name, reproduction steps, expected vs. actual behavior, and serial logs or photos/video when relevant.
- **Pull Requests**: Describe the goal, affected boards, and results of the 4-environment build and host tests. For visual changes, include before/after captures and list which boards were hardware-tested—host tests cannot replace on-device checks for panel timing, color order, input wiring, shake feel, or NVS power-loss persistence.

## License

This project is licensed under the **MIT License** — see [LICENSE](LICENSE) for details. Third-party libraries and dependencies remain under their respective licenses.
