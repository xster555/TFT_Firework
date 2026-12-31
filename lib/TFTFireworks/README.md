# TFTFireworks

A resolution-aware fireworks and fire-dragon animation library for Arduino and `TFT_eSPI`. Includes 13 burst styles, twinkling stars, a dynamic city skyline, rippling lake reflections, and a coiling fire dragon.

Part of the [TFT_Firework](../../README.md) project ([中文说明](../../README_CN.md)).

## Integration with PlatformIO

1. Copy the entire `TFTFireworks` directory into your project's `lib/` folder, preserving `library.json` and `src/`.
2. Configure your `TFT_eSPI` driver, pins, bus, and panel dimensions in your application project so the configuration applies to all translation units. Enable Font 1 (`LOAD_GLCD`) if you use on-screen hint text. The library does not probe wiring or select display drivers.
3. See [examples/Basic/Basic.ino](examples/Basic/Basic.ino). Place the `Fireworks` instance in global or static storage, initialize the display and set its rotation, then call `show.begin(display)`. Call `show.update()` continuously in `loop()`—automatic fireworks are enabled by default.

## API Reference

| Call | Description |
| --- | --- |
| `show.begin(display)` | Reads current display width, height, and rotation. Returns `true` on success; safe to retry on failure. |
| `show.launch()`, `show.launch(FW_HEART)` | Launches a random shell or a specific `FwStyle` burst. |
| `show.finale(9)` | Queues a salvo of shells (default `8`). |
| `show.launchRainbowFan()` | Launches seven shells in a fan from center shoreline, bursting from outer edges inward; returns `false` if fewer than seven slots are free. |
| `show.launchDragon()` | Triggers the fire dragon flight, center coiling, golden embers, and two-stage burst. |
| `show.clearSky()` | Clears all active animations and queued shells while keeping auto-show timers running. |
| `show.setHint("FIRE")`, `show.dismissHint()` | Displays or fades out top-left hint text using Font 1; keep text length within panel width. |
| `show.setRotation(1)` | Updates display rotation at runtime. Rebuilds the scene and clears in-flight animations when width/height swap; returns `false` on failure. |
| `show.end()` | Releases sprite, star, and sky-gradient buffers. |

The legacy signature `show.begin(&display, display.width(), display.height())` remains supported; the passed dimensions must match the active rotation. Calling `begin()` again releases the previous scene first. If initialization fails, `update()` returns immediately.

## Layout & Memory

Using **320 × 170** as the reference canvas, burst radii, particle velocities, gravity, dragon body proportions, and coiling radius scale uniformly by `min(width / 320, height / 170)`. Launch altitude and lake horizon scale with screen height, buildings distribute across screen width, and star count scales with area (capped at 240). Portrait orientations provide extra vertical headroom. Animation phase durations remain unchanged.

- **Minimum dimensions**: Both width and height must be at least **64 pixels**.
- **Frame buffer**: The RGB565 off-screen sprite requires contiguous memory of approximately `width × height × 2` bytes:
  - `320 × 170`: ~106 KiB
  - `480 × 320`: ~300 KiB
  - `800 × 480`: ~750 KiB
- **Simulation buffers**: Additional RAM is needed for up to 640 particles with trails, the sky gradient, and stars. Microcontrollers with PSRAM are recommended for larger displays. The entire lake strip refreshes every frame, so achieved FPS depends on bus bandwidth and available memory.

## License

Licensed under the **MIT License** — see [LICENSE](../../LICENSE) in the repository root.
