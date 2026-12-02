# Ulanzi Noise Garden

An ambient pixel-snail clock for the **Ulanzi TC002** (52 × 16 RGB matrix), built as a native FlyThings application.

The snail quietly wanders through meadow, snow, night-sky, and underwater worlds. It does not record audio or recognize speech: it only reacts to the microphone level. A sudden sound makes it hide inside its shell, so the little world feels aware of the room without listening to its contents.

## Highlights

- Medium-sized animated pixel snail with a spiral shell, blinking eyes, hiding and peeking animations
- Adaptive sound threshold; ordinary room noise makes the snail retreat
- Four automatically rotating biomes: meadow, snow, starry night, and underwater
- Underwater buoyancy: the hidden shell sinks and floats back up after the snail emerges
- Plants grow along the trail and change appearance in every biome
- Ordinary events: lightning, falling lights, and a passing large fish
- Rare independent events: meteor, rainbow, drifting shipwreck, and a visiting snail
- A short-lived 2 × 2 mystery block that the snail can chase
- Eating the block produces a solid pixel heart and a ten-second soft color wave across the clock
- Local `HH:MM` clock in the upper-right corner

## Controls

- Knob press: plant a seed beside the snail
- Knob rotation: make the snail face and move in that direction
- Left / right button: preview the previous or next biome
- Middle button: gently scare the snail into its shell
- Room noise: automatically triggers the hiding response

## Build

This repository is a FlyThings project. Import it into the FlyThings IDE for the Z21 / TC002 platform, install the dependencies from `.deps.lock`, and build `libzkgui.so`.

The code is also compatible with a headless ARM cross-build when the official FlyThings Z21 toolchain and the EasyUI, base-utility, log, zkhardware, and transfer-protocols packages are available.

## Temporary deployment

Temporary deployment does not flash the device. After a power cycle, the TC002 returns to the official application.

```sh
export TC002_TARGET=192.168.1.123:5555
export NOISE_GARDEN_LIB=/path/to/libzkgui.so
./run-temporary.sh
```

`adb` must be available on `PATH`, or set `ADB=/path/to/adb`.

### macOS release package (no Docker)

Download the latest release, unzip it, and double-click `Start Noise Garden.command`. The package includes the prebuilt ARM library and all runtime resources; only Android Platform Tools (`adb`) is required. The launcher remembers the TC002 address after the first run.

## Notes

- The current clock timezone is configured for US Pacific time in `NoiseGardenPage.cpp` (`PST8PDT,M3.2.0,M11.1.0`). Change that POSIX timezone string for another location.
- World state is intentionally kept in memory and resets when the application restarts.
- The microphone is used only as a changing numeric level; no audio samples are stored or transmitted.

## 中文简介

这是一只住在 Ulanzi TC002 里的环境蜗牛。它会自己散步、种花、换场景、遇到流星和彩虹，也会被房间里的声音吓回壳里。它不录音、不识别说话内容，只把“外界刚刚发生了一件事”变成自己的反应。

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
