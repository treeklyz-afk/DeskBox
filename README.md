# ZX Desktop OS (DeskBox) — Ubuntu 24.04 Embedded Edition (`v5.0.0`)

**ZX Desktop OS v5.0.0** (`com.deskbox.app`, powered by **ZX Studio**) is an Android (`arm64-v8a`, no root) desktop computer environment built with **Native C++17 + Dear ImGui v1.91.5 (OpenGL ES 3.0)** in a **Pure Obsidian Dark + Bold Texture UI**, powered by **pure-NDK 16 KB aligned Box64 v0.4.4** and **pure-NDK `termux/proot`**, with a slim **Ubuntu 24.04 LTS Dark XFCE4 (`234 MB`)** embedded directly inside the APK!

## Releases & Verified Downloads
- **Standalone Bundled APK (`v5.0.0` — ~245 MB, 0 MB Extra Download!):** https://github.com/treeklyz-afk/DeskBox/releases/tag/v5.0.0
- **Ubuntu Lite + ZX Apps Overlay (`ubuntu-lite-v1`):** https://github.com/treeklyz-afk/DeskBox/releases/tag/ubuntu-lite-v1
  - `zx-ubuntu-lite.tar.gz` (`233.8 MB`) — embedded inside APK (`zx_ubuntu_lite.bin`, `noCompress`)
  - `zx-apps.tar.gz` (`726.7 MB`) — optional overlay: real native ARM64 **Chromium**, **Blender 4.0.2**, **GIMP 2.10**, **VSCodium IDE**, Git, CMake, OpenJDK 17 & Android SDK setup helper
  - `wine.tar.xz` (`96.2 MB`) — optional on-demand Wine 11.23 for `.exe`/`.msi` apps
- **Core Native Runtime (`core-runtime-v2` — baked inside APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/core-runtime-v2

## What's New in `v5.0.0`
- **Ubuntu 24.04 Embedded (~234 MB compressed):** First launch streams straight from APK assets into local storage with zero extra downloads. Works 100% offline!
- **Optional `ZX Apps Pack` Overlay (`zx-apps.tar.gz`):** Install **Chromium + Blender 3D + GIMP + VSCodium IDE + Dev Tools** cleanly on top of Ubuntu without wiping your base desktop.
- **Pure Obsidian Dark + Bold Texture UI:** OLED `#040508` base, carbon micro-grid texture, bold double-pass headers/badges, oversampled typography, and electric cyan `#22D3EE` accents.
- **Cloud Hub (`More -> Cloud`):** Default public Cloudflare Worker/B2 endpoint from `MovieFlix` (`https://b2-video-hub.treeklyz.workers.dev`) with live `Test /health` check, direct R2/B2 downloads, and GitHub Actions runner hub (user PAT stays local on-device only — never hardcoded).
- **2-Tap `.EXE`/`.MSI` Setup Wizard + C++ RE Auto-Detect Tool:** Real ELF/PE/MSI/DEX/archive parser with Shannon entropy, UPX/packer detection, `.NET` check, isolated Wine prefixes, Box64/DXVK toggles, and Ubuntu desktop shortcut creation.
- **Strict APK Integrity CI Checks:** Every build verifies `unzip -t`, `zipalign -c 4`, and `apksigner verify` before publishing — zero `invalid block type` errors.
- **Honest Platform Notes:** PRoot is rootless Linux userspace (not a full VM / no `systemd`). Google does not release official Linux ARM64 Android Studio binaries, so `zx-install-android-sdk` installs native ARM64 OpenJDK 17 + official Android cmdline-tools.
