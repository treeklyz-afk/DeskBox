# ZX Desktop OS (DeskBox) — Native Android Desktop & .EXE Environment

**ZX Desktop OS** (`com.deskbox.app`, powered by **ZX Studio**) is an Android (`arm64-v8a`, no root) desktop computer environment built with **Native C++17 + Dear ImGui v1.91.5 (OpenGL ES 3.0)**, powered by **pure-NDK 16 KB aligned Box64 v0.4.4 (ARM64 Dynarec)** and **pure-NDK `termux/proot` (static `libtalloc.a`, zero `patchelf`)**, streaming **Debian 12 + LXQt**, **Ubuntu 24.04 + XFCE4**, **Wine 11.23 amd64**, **DXVK 3.2.1**, **Mesa Turnip v25.1.0-R2**, and **VirGL Universal**.

## Releases & Verified Downloads
- **App APK (`v2.0.0`):** https://github.com/treeklyz-afk/DeskBox/releases/tag/v2.0.0
- **Core Native Runtime (`core-runtime-v2` — bundled in APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/core-runtime-v2
  - `libbox64.so` (`ptitSeb/box64 v0.4.4`, ARM64 Dynarec ON, 16 KB aligned)
  - `libproot.so`, `libproot_loader.so` (`termux/proot v5.1.107.106` compiled directly with NDK r26c + static `libtalloc.a`, `NEEDED: [libc.so]` only — fixes Android 16 `code 139` SIGSEGV caused by `patchelf`)
- **Online Rootfs & Driver Packs (`packs-v1` — downloaded in-app with SHA-256 verification & permanent `/sdcard/DeskBox/Packs` offline cache):** https://github.com/treeklyz-afk/DeskBox/releases/tag/packs-v1
  - `debian12-lxqt-arm64.tar.xz` (~192 MB) — ARM64 Debian 12 Bookworm + LXQt + `Xtigervnc`
  - `ubuntu24-xfce-arm64.tar.xz` (~112 MB) — ARM64 Ubuntu 24.04 Noble + XFCE4 + `Xtigervnc`
  - `wine-box64-arm64.tar.xz` (~96 MB) — Kron4ek Wine 11.23 amd64
  - `dxvk-vkd3d.tar.xz` (~9.5 MB) — DXVK 3.2.1 (DirectX -> Vulkan)
  - `virgl-universal-arm64.tar.xz` (~4.3 MB) — Termux `virglrenderer-bin` 1.3.0 + `angle-android` + `libepoxy`
  - `mesa-turnip-arm64.tar.xz` (~1.6 MB) — Winlator Turnip v25.1.0-R2 Vulkan (Adreno)
  - `packages-manifest.json` — Live manifest with exact sizes & SHA-256 hashes

## What's New in `v2.0.0`
- **Pure-NDK `core-runtime-v2` (Android 16 / Realme P1 fix):** Eliminates `patchelf` ELF header corruption that caused `PRoot exited (code 139)` on Android 14–16 Bionic `linker64`.
- **Full `ZX Desktop OS` Shell (`desktop_os.cpp`):** Windows 11-inspired `#080D18` landscape desktop with icon grid, independent multi-window manager (drag, resize, minimize, maximize, snap L/R, z-order, workspaces `W1`/`W2`), Start Menu with search, taskbar with live **Wi-Fi / Battery / Charging / Clock** tray, and one-tap **`ZX OS` / `X11`** toggle.
- **Working Built-In Desktop Apps:** File Manager (POSIX `/sdcard` & `/sdcard/DeskBox`), Terminal (real PRoot/Bash command runner), Task Manager, Text Editor (open/save to disk), Calculator, App Center (APT + downloadable packs), Wine `.EXE` Wizard, Settings (4 themes, 4 wallpapers, 3 cursor styles, GPU & resolution), Linux X11/Xvnc Status, and System & Network Info.
- **Permanent Offline Storage & Recovery:** Downloaded archives stay cached in `/sdcard/DeskBox/Packs` with `installed_packs.json` and `cached_manifest.json` for offline reuse. Isolated `:crash` `CrashActivity` + in-app error overlay.

## Honest Technical Notes
- **PRoot is rootless Linux userspace**, not a full VM; `systemd` does not run automatically inside PRoot.
- **Windows `.exe` compatibility** depends on Wine + Box64 + GPU driver support and is not universal. Untrusted `.exe` files are never executed automatically.
- **Testing checklist:** See [`docs/TESTING_CHECKLIST.md`](docs/TESTING_CHECKLIST.md).

## Repository Structure
```text
DeskBox/
├── .github/workflows/
│   ├── build-apk.yml            # Downloads core-runtime-v2 into jniLibs & builds Debug/Release APKs
│   ├── build-native-runtime.yml # Pure-NDK 16KB Box64 v0.4.4 + Termux PRoot + static libtalloc.a
│   └── publish-packs.yml        # Builds ARM64 rootfs + Wine/DXVK/Turnip/VirGL + SHA-256 manifest
├── docs/
│   └── TESTING_CHECKLIST.md     # Realme P1 / Android 16 verification checklist
├── manifests/
│   └── packages-manifest.json   # Synced offline fallback copy of live SHA-256 manifest
└── app/src/main/
    ├── java/com/deskbox/app/    # Kotlin bridge (GLView, Downloader, Telemetry, RuntimeEngine, CrashActivity)
    └── cpp/                     # Native C++17 + Dear ImGui v1.91.5 (GLES3) + RFB/VNC + ZX Desktop OS
```
