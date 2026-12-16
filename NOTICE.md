# Third-Party Notices

This package distributes **io.gizlet.runtime-flycast** (`Flycast Runtime`), a
standalone Sega Dreamcast, NAOMI, and Atomiswave emulator runtime for Gizlet OS
built on upstream Flycast 2.7 and a statically linked minimal HTTP(S) `libcurl`.

Corresponding source code (including build recipes, patches, upstream archives,
pinned submodule archives, and Debian source package versions) is published
alongside each release as `io.gizlet.runtime-flycast-<version>-source.tar`.

## Components

### Flycast 2.7
- Upstream: <https://github.com/flyinghead/flycast> (release `v2.7`)
- License: GNU General Public License v2.0 or later (`GPL-2.0-or-later`), with
  vendored and submodule third-party libraries (`libchdr`, `asio`, `libjuice`,
  `websocketpp`, `tinygettext`, `tinycmmc`, `rcheevos`, `libzip`, `miniupnpc`, `xxHash`,
  `glm`, `nowide`, `imgui`, `glad`, `vixl`, `picotcp`, `ggpo`, `lzma`, `libelf`).
- Full license text is included in the upstream source archive (`LICENSE`) and
  embedded under `/usr/share/doc/flycast/copyright`.

### curl (`8.24.0`, static minimal `libcurl`)
- Upstream: <https://github.com/curl/curl> (`curl-8_24_0`)
- License: curl license (MIT/X-derivate)
- Statically linked into `flycast` for HTTP/HTTPS only, reusing Gizlet OS
  Runtime 1 `OpenSSL` (`libssl.so.3`, `libcrypto.so.3`), `zlib`, and `zstd`.

### Gizlet Runtime Launcher (`bin/launch`)
- Repository: <https://github.com/gizlet/runtime-flycast>
- License: MIT (distributed together with Flycast under `GPL-2.0-or-later`)
- Statically linked against Debian `forky` `glibc` (`libc6-dev`, `LGPL-2.1-or-later`).
  Relocatable object files (`launch.o`, `flycast_cfg.o`), full C sources, and
  `relink.sh` are shipped under `relink/launch-relink.tar` inside the source
  archive alongside the exact Debian `glibc` source package so `bin/launch` can
  be relinked against modified `glibc` builds.

SDL2, Mesa (EGL/GLES3/GBM/DRM), ALSA, FreeType, OpenSSL, zlib, and zstd are
supplied by Gizlet OS Runtime 1. Their notices are installed with the system runtime.

### Debian `forky` (`20261208T000000Z`) Statically Linked Packages
- `libc6` / `libc6-dev` (GNU Lesser General Public License v2.1 or later) — source
  package `glibc` (statically linked into `bin/launch`)
- The exact Debian glibc `.dsc`, `.orig.*`, and `.debian.tar.*` files are
  included under `debian-source/` inside `io.gizlet.runtime-flycast-<version>-source.tar`.
- Per-package runtime copyright files are preserved under `/usr/share/doc/*/copyright`
  inside `runtime.sqfs` and aggregated into the release `NOTICE.md`.
