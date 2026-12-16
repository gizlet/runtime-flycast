# Gizlet Flycast v2.7 Runtime (`runtime-flycast`)

Package ID: `io.gizlet.runtime-flycast` (`kind = "runtime"`, Schema 3)

Shared `kind = "runtime"` Flycast v2.7 runtime (`io.gizlet.runtime-flycast`) built from pinned upstream Flycast v2.7 source (OpenGL ES 3 + SDL2 KMSDRM + ALSA + static HTTP-only `libcurl`), reusing Gizlet OS `Runtime 1` (`20261208T000000Z` `forky` snapshot) without bundling duplicate `libc6`, Mesa, ALSA, `libSDL2`, FreeType, OpenSSL, `zlib`, or `zstd`.

Supports **Sega Dreamcast** (`.cdi`, `.chd`, `.gdi`, `.cue`, `.elf`), **NAOMI / NAOMI 2**, and **Atomiswave** (`.zip`, `.7z`, `.lst`, `.bin`). Dreamcast games and homebrew run out of the box using Flycast's built-in HLE BIOS (`reios`); optional user-supplied BIOS files can be placed in the app's `bios/` directory or in `GIZLET_SAVE_DIR/data/flycast/`.

## Handheld menus & controls

- **Fn** (Guide): reserved strictly for the Gizlet OS system menu (never bound by Flycast, and ignored at the SDL input boundary).
- **L1 / R1**: Dreamcast Left / Right Triggers (in Arcade mode: Buttons 6 / 5).
- **L2**: opens Flycast's pause & settings menu (keyboard default: `Z` or `Escape`).
- **R2**: toggles fast-forward (keyboard default: `C` or `Tab`).
- **Select** (Back): Coin in NAOMI / Atomiswave arcade games.
- **A / B / X / Y**, **D-Pad**, **Left Stick**, **Start**: resolved from `gizlet input resolve --sh` (honoring `Swap A/B` and custom controller/keyboard mappings).

## Development

```sh
./scripts/dev.sh test      # Host C unit tests + Bazel ARM64 build + QEMU Cortex-A35 Flycast tests + non-root smoke + package tests
./scripts/dev.sh package   # dist/io.gizlet.runtime-flycast-<ver>-aarch64-unknown-linux-gnu-lite.gzl + NOTICE + -source.tar
./scripts/dev.sh all       # Full build, test, and package
```
