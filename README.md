# ZX Desktop OS (DeskBox) — Native Android Desktop & .EXE Environment

**ZX Desktop OS** (`com.deskbox.app`, powered by **ZX Studio**) is an Android (`arm64-v8a`, no root) desktop computer environment built with **Native C++17 + Dear ImGui v1.91.5 (OpenGL ES 3.0)**, powered by **pure-NDK 16 KB aligned Box64 v0.4.4 (ARM64 Dynarec)** and **pure-NDK `termux/proot` (static `libtalloc.a`, zero `patchelf`)**, streaming **Debian 12 + LXQt**, **Ubuntu 24.04 + XFCE4**, **Wine 11.23 amd64**, **DXVK 3.2.1**, **Mesa Turnip v25.1.0-R2**, and **VirGL Universal**.

## Releases & Verified Downloads
- **App APK (`v2.4.0`):** https://github.com/treeklyz-afk/DeskBox/releases/tag/v2.4.0
- **Core Native Runtime (`core-runtime-v2` — bundled in APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/core-runtime-v2
  - `libbox64.so` (`ptitSeb/box64 v0.4.4`, ARM64 Dynarec ON, 16 KB aligned)
  - `libproot.so`, `libproot_loader.so` (`termux/proot v5.1.107.106` compiled directly with NDK r26c + static `libtalloc.a`, `NEEDED: [libc.so]` only)
- **Single All-In-One Pack (`packs-v4` — 1 file, fast `.tar.gz` native zlib extract, 100% offline forever!):** https://github.com/treeklyz-afk/DeskBox/releases/tag/packs-v4
  - `zx-desktop-all-in-one.tar.gz` — **Ubuntu 24.04 Dark XFCE4 + Fixed PRoot Firefox ESR + PulseAudio + Wine 11.23 + DXVK 3.2.1 + VirGL + Turnip + Dev/Archive tools** baked inside **ONE** archive!
  - `packages-manifest.json` — Live SHA-256 manifest

## What's New in `v2.4.0`
- **PRoot Firefox Internet FIXED:** Reads phone's **live Android DNS** (`ConnectivityManager.getLinkProperties`), writes `/etc/nsswitch.conf`, and disables Firefox socket-process sandbox, IPv6 stalls, HTTP/3 QUIC, and DoH TRR (works on Jio/Airtel/Vi/Wi-Fi).
- **1-File All-In-One Bundle (`zx-desktop-all-in-one.tar.gz`):** Everything in one download — native C **`libz.so` (`GZIPInputStream`) + 256 KB buffer** extraction is **5x–10x faster** than `.tar.xz`!
- **Real Staged Boot Progress Bar (`0% -> 100%`):** Clear live status while starting Ubuntu + faster `0.08s`/`150ms` display connection.
- **Smooth Pinch-to-Zoom (`1.0x–3.0x`) + Pan:** 2-finger pinch + drag to zoom anywhere with exact pixel touch mapping, plus **`-` / `1.0x` / `+`** buttons inside the compact 2-row dock.
- **100% Offline Ready + Live Audio + Auto Dark Theme + Real IME Keyboard.**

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
