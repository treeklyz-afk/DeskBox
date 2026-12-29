# ZX Desktop OS (DeskBox) — Kali Linux NetHunter Edition

**ZX Desktop OS v3.0.0** (`com.deskbox.app`, powered by **ZX Studio**) is an Android (`arm64-v8a`, no root) desktop computer environment built with **Native C++17 + Dear ImGui v1.91.5 (OpenGL ES 3.0)**, powered by **pure-NDK 16 KB aligned Box64 v0.4.4 (ARM64 Dynarec)** and **pure-NDK `termux/proot` (static `libtalloc.a`, zero `patchelf`)**, running **Kali Linux NetHunter Dark (XFCE4)** from ONE single **`zx.tar.gz`** bundle with **Wine 11.23 amd64**, **DXVK 3.2.1**, **Mesa Turnip v25.1.0-R2**, and **VirGL Universal** baked in.

## Releases & Verified Downloads (Clean Set)
- **App APK (`v3.0.0`):** https://github.com/treeklyz-afk/DeskBox/releases/tag/v3.0.0
- **Core Native Runtime (`core-runtime-v2` — bundled in APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/core-runtime-v2
  - `libbox64.so` (`ptitSeb/box64 v0.4.4`, ARM64 Dynarec ON, 16 KB aligned)
  - `libproot.so`, `libproot_loader.so` (`termux/proot v5.1.107.106` compiled directly with NDK r26d + static `libtalloc.a`, `NEEDED: [libdl.so, libc.so]` only)
- **Kali Linux NetHunter Bundle (`kali-nethunter-v1` — 1 file, offline forever!):** https://github.com/treeklyz-afk/DeskBox/releases/tag/kali-nethunter-v1
  - `zx.tar.gz` — **Official Kali Rolling ARM64 + `Kali-Dark` XFCE4 + Fixed PRoot Firefox ESR + PulseAudio + Wine 11.23 + DXVK 3.2.1 + VirGL + Turnip + NetHunter CLI tools (`nmap`, `dnsutils`, `whois`, `traceroute`, `tcpdump`, `sqlite3`, `jq`, `python3`, `git`, `openssh-client`, etc.)**
  - `packages-manifest.json` — Live SHA-256 manifest

## What's New in `v3.0.0`
- **Ubuntu Replaced by Kali Linux NetHunter (Dark Edition):** Official `kalilinux/kali-rolling` ARM64 + `Kali-Dark` GTK/XFCE4/xfwm4 theme + `#080d18` dark terminal with `#38bdf8` cyan cursor.
- **1-File `zx.tar.gz` with Auto-Detection:** Download once in-app OR copy `zx.tar` / `zx.tar.gz` / `zx.tar.xz` directly into `/sdcard/Download`, `/sdcard/DeskBox`, or `/sdcard/DeskBox/Packs`. The app auto-detects the file via magic bytes (`gzip`/`xz`/raw `tar`) and extracts offline using **0 MB mobile data**!
- **Zero Black Screens Anywhere:** Stays on the sleek `#080D18` live progress screen until the very first real Xvnc pixel rect arrives (`VncClient::HasFirstFrame()`).
- **All Previous Fixes Preserved:** Live Android DNS + Firefox PRoot networking fix, native C `libz.so` fast extraction, real `AudioBridge` (44.1 kHz stereo), real Android IME `[KB]`/`[ZX]` pills, smooth pinch-to-zoom (`1.0x–3.0x`) + pan + `-`/`1.0x`/`+` dock buttons, live Wi-Fi/Battery/IP telemetry, and `CrashActivity`.
- **Clean Releases:** Legacy releases (`v1.x`, `v2.x`, `packs-v1`–`v4`, `core-runtime-v1`) removed — only `v3.0.0`, `kali-nethunter-v1`, and `core-runtime-v2` remain.

## Honest Technical Notes
- **PRoot is rootless Linux userspace**, not a full VM; `systemd` does not run automatically inside PRoot.
- **Windows `.exe` compatibility** depends on Wine + Box64 + GPU driver support and is not universal. Untrusted `.exe` files are never executed automatically.
- **Testing checklist:** See [`docs/TESTING_CHECKLIST.md`](docs/TESTING_CHECKLIST.md).

## Repository Structure
```text
DeskBox/
├── .github/workflows/
│   ├── build-apk.yml            # Downloads core-runtime-v2 into jniLibs & builds Debug/Release APKs
│   ├── build-kali-nethunter.yml # Builds official Kali Rolling ARM64 zx.tar.gz + SHA-256 manifest
│   └── build-native-runtime.yml # Pure-NDK 16KB Box64 v0.4.4 + Termux PRoot + static libtalloc.a
├── docs/
│   └── TESTING_CHECKLIST.md     # Realme P1 / Android 16 verification checklist
├── manifests/
│   └── packages-manifest.json   # Synced offline fallback copy of live SHA-256 manifest
└── app/src/main/
    ├── java/com/deskbox/app/    # Kotlin bridge (GLView, Downloader, Telemetry, RuntimeEngine, CrashActivity)
    └── cpp/                     # Native C++17 + Dear ImGui v1.91.5 (GLES3) + RFB/VNC + ZX Desktop OS
```
