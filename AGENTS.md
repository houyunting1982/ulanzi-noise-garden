# Noise Garden agent guide

## What this repository is

Noise Garden is a native FlyThings application for the Ulanzi TC002 52 × 16
pixel clock. Its main character is a sound-reactive pixel snail. The application
is deployed temporarily over Wi-Fi ADB; power-cycling the clock restores the
official Ulanzi application.

## Default path: run the prebuilt release

When the user asks to run, install, or try Noise Garden on a Mac, do **not**
build the project or install Docker unless they explicitly ask to modify or
compile the source.

1. Download the latest GitHub Release for this repository.
2. Use the prebuilt macOS package and `Start Noise Garden.command`.
3. Check for `adb` with `command -v adb`.
4. If ADB is missing, ask for approval before installing the lightweight
   Android Platform Tools package (`brew install android-platform-tools`).
5. Ask the user for the TC002 IP address. Never guess or commit a private IP.
   The Mac and TC002 must be on the same Wi-Fi; the ADB port is normally `5555`.
6. Run the launcher, or run `run-temporary.sh` with `TC002_TARGET=IP:5555` and
   `NOISE_GARDEN_LIB` pointing to the bundled `libzkgui.so`.

If the clock responds to ping and TCP port 5555 but `adb connect` fails, restart
only the local ADB daemon with `adb kill-server` followed by `adb start-server`,
then retry. Do not change the clock's network settings without the user's
permission.

## Safety boundaries

- Temporary deployment is the expected workflow.
- Do not flash firmware, create an `update.img`, modify read-only system
  partitions, or attempt persistent installation unless the user explicitly
  requests and approves that higher-risk work.
- Do not publish device IP addresses, local absolute paths, access tokens,
  compiled caches, or personal configuration.
- A reboot is the normal recovery path and returns the TC002 to its official app.

## Source development

Only use the source-build path when the user asks for code changes or a new
binary. The target is ARM 32-bit, GNU++11, FlyThings Z21 / TC002. The project
depends on the FlyThings toolchain plus EasyUI, base-utility, log, zkhardware,
and transfer-protocols packages.

After source changes:

- Build a stripped ARM `libzkgui.so`.
- Verify shell scripts with `sh -n` (and `zsh -n` for `.command` launchers).
- Confirm the binary with `file libzkgui.so`; it should report an ELF 32-bit ARM
  shared object.
- Prefer a GitHub Release asset for end users so they do not need Docker or the
  compiler toolchain.
