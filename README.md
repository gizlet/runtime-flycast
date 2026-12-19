# Gizlet Flycast v2.7 Runtime (`runtime-flycast`)

Package ID: `io.gizlet.runtime-flycast` (`kind = "runtime"`, Schema 3)

Shared `kind = "runtime"` Flycast v2.7 runtime (`io.gizlet.runtime-flycast`) built from pinned upstream Flycast v2.7 source (OpenGL ES 3 + SDL2 KMSDRM + ALSA + static HTTP-only `libcurl`). It reuses Gizlet OS `Runtime 1` for glibc, Mesa, ALSA, SDL2, FreeType, OpenSSL and the other system libraries instead of bundling them. The Debian snapshot in `third_party/debian` follows gizlet/os `runtime/packages.json`.

Supports **Sega Dreamcast** (`.cdi`, `.chd`, `.gdi`, `.cue`, `.elf`), **NAOMI / NAOMI 2**, and **Atomiswave** (`.zip`, `.7z`, `.lst`, `.bin`). Dreamcast games and homebrew run out of the box using Flycast's built-in HLE BIOS (`reios`); optional user-supplied BIOS files can be placed in the app's `bios/` directory or in `GIZLET_SAVE_DIR/data/flycast/`.

## Using it from an app

An app declares the runner and points `entry` at its disc image or ROM:

```toml
platform = "dc"   # or "naomi", "atomiswave"

[[packages]]
target = "aarch64-unknown-linux-gnu"
tier = "lite"
runner = "github.com/gizlet/runtime-flycast"
entry = "rom/game.cdi"   # or .gdi / .chd / .elf / .zip
# args = ["-config", "config:rend.WideScreen=yes"]   # optional Flycast flags
```

No `args` are needed. Gizlet OS then starts the runner as:

```sh
bin/launch run --dir=<app_dir> --entry=<relpath> --save=<save_dir> [-- <flycast args...>]
```

`--entry` is relative to `--dir` and is passed to Flycast as `/game/<entry>`; extra args go before the ROM path. Flycast's config, mappings, VMUs and savestates live under `--save`. See the [runtime guide](https://github.com/gizlet/skill/blob/main/skills/gizlet-dev/references/runtimes.md) for the app-side rules.

## What `runtime.sqfs` contains

Only `bin/launch` (the C launcher in `app/launch.c`), `usr/lib/flycast/flycast` (built with the patches in `patches/`), the Flycast and curl copyright files, and empty mountpoints and `/etc` stubs. Everything else comes from Runtime 1. The launcher runs Flycast in a private user/PID/mount namespace rooted at `runtime.sqfs`. When the host has `/run/pipewire`, it is bound read-only, and `PIPEWIRE_*`/`SPA_PLUGIN_DIR` point into Runtime 1.

Invariants for contributors (container layout, environment, libraries the build rejects, non-root rules): [AGENTS.md](AGENTS.md).

## Handheld menus & controls

- **Fn** (Guide): reserved strictly for the Gizlet OS system menu (never bound by Flycast, and ignored at the SDL input boundary).
- **L1 / R1**: Dreamcast Left / Right Triggers (in Arcade mode: Buttons 6 / 5).
- **L2**: opens Flycast's pause & settings menu (keyboard default: `Z` or `Escape`).
- **R2**: toggles fast-forward (keyboard default: `C` or `Tab`).
- **Select** (Back): Coin in NAOMI / Atomiswave arcade games.
- **A / B / X / Y**, **D-Pad**, **Left Stick**, **Start**: resolved from `gizlet input resolve --sh` (honoring `Swap A/B` and custom controller/keyboard mappings).

## Development

Builds and tests run through Bazel (on macOS via libkrun, or on ARM64 Linux):

```sh
./scripts/dev.sh build     # Bazel ARM64 build of the launcher, Flycast, curl and runtime.sqfs
./scripts/dev.sh test      # Host C unit tests + QEMU Cortex-A35 Flycast tests + non-root smoke + package tests
./scripts/dev.sh package   # dist/io.gizlet.runtime-flycast-<ver>-aarch64-unknown-linux-gnu-lite.gzl + NOTICE + -source.tar
./scripts/dev.sh all       # Full build, test, and package (default)
./scripts/ci.sh            # `all`, plus a real UID 20001 + NoNewPrivs check on ARM64 Linux hosts with sudo
```
