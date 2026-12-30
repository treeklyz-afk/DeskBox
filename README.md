# ZX Desktop OS (DeskBox) — Lite Integrated Edition (`v4.0.1`)

**ZX Desktop OS v4.0.1** (`com.deskbox.app`, powered by **ZX Studio**) is an Android (`arm64-v8a`, no root) desktop computer environment built with **Native C++17 + Dear ImGui v1.91.5 (OpenGL ES 3.0)**, powered by **pure-NDK 16 KB aligned Box64 v0.4.4 (ARM64 Dynarec)** and **pure-NDK `termux/proot` (static `libtalloc.a`, zero `patchelf`)**, with **slim Kali Linux NetHunter Lite Dark (XFCE4)** and **on-demand Wine 11.23** bundled directly inside ONE standalone APK for **instant offline setup and tiny phone storage (~1.1–1.5 GB total!)**.

## Releases & Verified Downloads (Clean Set)
- **Standalone Bundled APK (`v4.0.1` — ~462 MB, 0 MB Extra Download!):** https://github.com/treeklyz-afk/DeskBox/releases/tag/v4.0.1
- **Slim Asset Packs (`kali-lite-v1` — baked inside APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/kali-lite-v1
- **Core Native Runtime (`core-runtime-v2` — baked inside APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/core-runtime-v2

## What's New in `v4.0.0`
- **Direct APK Integration & Tiny Storage (~1.1–1.5 GB Total):**
  - Slim Kali NetHunter Lite (`zx-lite.tar.gz`) + on-demand Wine 11.23 (`wine.tar.xz`) are stored uncompressed (`noCompress`) inside the APK and streamed straight into app storage with **zero extra temp copy** on first open!
  - Heavy extra tools (`radare2`, `gdb`, `binwalk`, `tshark`, `sqlmap`, `nikto`, `gobuster`, `gcc`, `winetricks`) stay optional via the 1-tap **`Install Tools`** desktop icon (`zx-install-tools`).
- **Windows-Style 2-Tap `.EXE` / `.MSI` Install Wizard:**
  - Tap any `.exe`/`.msi` in Android Files (or inside **More → .EXE/RE**) to run automatic C++ analysis, pick an isolated Wine prefix, toggle Box64 Dynarec + DXVK, create a Kali desktop shortcut, and auto-extract Wine 11.23 on first `.exe` install!
- **Real C++17 Reverse Engineering Auto-Detect Analyzer (`re_analyzer.cpp`):**
  - Parses real **ELF32/64**, **PE32/PE32+ (`.exe`/`.dll`)**, **MSI/OLE**, **DEX**, **APK/ZIP**, and archives — detecting CPU arch, entry point, sections, **Shannon entropy / UPX packer hints**, `.NET` CLR, Wine+Box64 compatibility, and ASCII string hints.
- **Cloud Storage (Cloudflare R2 / Backblaze B2) & GitHub Actions Cloud Hub (`More → Cloud`):**
  - Connect your own free **Cloudflare R2** (`10 GB free`) or **Backblaze B2** (`10 GB free`) URL to download heavy files on-demand without filling phone storage.
  - Connect **GitHub Actions** (`owner/repo` + optional local PAT token) to check workflow runs and dispatch cloud builds right from your phone!
- **All Previous Fixes Preserved:** `libpixbufloader_svg.so` + `GLYCIN_DISABLE_SANDBOX` (crisp Kali icons/wallpaper), clean `Xtigervnc` flags (no `-deferupdate 10` + minimal-flag fallback), full zombie teardown (`killStaleLinuxProcesses`), fast `dbus-run-session` boot, live Android DNS + Firefox net fix, PulseAudio `AudioBridge` (44.1 kHz stereo), real IME `[KB]`/`[ZX]` pills, pinch-to-zoom (`1.0x–3.0x`).
