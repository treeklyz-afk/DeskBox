# ZX Desktop OS (DeskBox) — Native Android Desktop & .EXE Environment

**ZX Desktop OS** (`com.deskbox.app`, powered by **ZX Studio**) is an Android (`arm64-v8a`, no root) desktop computer environment built with **Native C++17 + Dear ImGui v1.91.5 (OpenGL ES 3.0)**, powered by **pure-NDK 16 KB aligned Box64 v0.4.4 (ARM64 Dynarec)** and **pure-NDK `termux/proot` (static `libtalloc.a`, zero `patchelf`)**, streaming **Debian 12 + LXQt**, **Ubuntu 24.04 + XFCE4**, **Wine 11.23 amd64**, **DXVK 3.2.1**, **Mesa Turnip v25.1.0-R2**, and **VirGL Universal**.

## Releases & Verified Downloads
- **App APK (`v2.2.0`):** https://github.com/treeklyz-afk/DeskBox/releases/tag/v2.2.0
- **Core Native Runtime (`core-runtime-v2` — bundled in APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/core-runtime-v2
  - `libbox64.so` (`ptitSeb/box64 v0.4.4`, ARM64 Dynarec ON, 16 KB aligned)
  - `libproot.so`, `libproot_loader.so` (`termux/proot v5.1.107.106` compiled directly with NDK r26c + static `libtalloc.a`, `NEEDED: [libc.so]` only — fixes Android 16 `code 139` SIGSEGV caused by `patchelf`)
- **Online Packs (`packs-v2` — single Ubuntu 24.04 Full edition, downloaded once & runs 100% offline from `/sdcard/DeskBox/Packs`):** https://github.com/treeklyz-afk/DeskBox/releases/tag/packs-v2
  - `ubuntu24-xfce-arm64.tar.xz` (`209 MB`) — Full ARM64 Ubuntu 24.04 LTS + XFCE4 + **Firefox ESR (non-snap)** + Python 3 + Git + Mousepad + Ristretto + Galculator + File Roller/7z + Task Manager + **`zx-run-exe` double-click `.exe` handler** + Desktop shortcuts
  - `wine-box64-arm64.tar.xz` (`96 MB`) — Kron4ek Wine 11.23 amd64
  - `virgl-universal-arm64.tar.xz` (`4 MB`) — Termux `virglrenderer-bin` 1.3.0 + `angle-android` + `libepoxy`
  - `mesa-turnip-arm64.tar.xz` (`2 MB`) — Winlator Turnip v25.1.0-R2 Vulkan (Adreno)
  - `dxvk-vkd3d.tar.xz` (`10 MB`) — DXVK 3.2.1 (DirectX -> Vulkan)
  - `packages-manifest.json` — Live manifest with exact sizes & SHA-256 hashes

## What's New in `v2.2.0`
- **Single Flagship Desktop (`Ubuntu 24.04 LTS Full`):** One powerful Linux desktop pre-loaded with Firefox ESR browser, dev tools, office/archive utilities, and `.exe` double-click support in Thunar.
- **100% Offline After Setup:** Saved permanently in `/sdcard/DeskBox/Packs` — internet is only needed for web browsing or downloading new apps/packs.
- **Real Android IME Keyboard (`BaseInputConnection`):** 1-tap **`[KB]`** pill right beside **`[ZX]`** (plus auto-open when tapping `Term`), full Gboard/Realme typing (`commitText`, backspace, spaces, Enter, Tab, arrows, sticky `Ctrl`/`Alt`).
- **Non-Clipping 2-Row Floating Dock:** Compact rounded glass dock (`Touch/Pad | L | R | KB | Ctrl | Alt | Esc | Tab | ^ | v` / `Term | Browser | .EXE | Log | Exit | Hide`) — zero right-edge clipping on landscape phones.
- **Direct Real Linux Mode + Fast Streaming:** RFB `CopyRect` + dirty-rect `glTexSubImage2D`, Direct Touch + 2-finger scroll/right-click, Mali-G68 MC4 safe GPU env, working `/etc/resolv.conf` & `/etc/hosts` (`localhost`).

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
