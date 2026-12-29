# DeskBox — Native C++ Dear ImGui Android Desktop & .EXE Launcher

**DeskBox** is an Android (`arm64-v8a`) desktop environment app built with **Native C++17 + Dear ImGui (OpenGL ES 3.0)**, powered by **real cross-compiled Box64 v0.4.4 (ARM64 Dynarec)**, **patched standalone Termux PRoot**, **Debian 12 + LXQt**, **Ubuntu 24.04 + XFCE4**, **Wine 11.23 amd64**, **DXVK 3.2.1**, **Mesa Turnip v25.1.0-R2**, and **VirGL Universal**.

## Releases & Real Downloads
- **App APK (`v1.0.0`):** https://github.com/treeklyz-afk/DeskBox/releases/tag/v1.0.0
- **Core Native Runtime (`core-runtime-v1` — bundled in APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/core-runtime-v1
  - `libbox64.so` (`ptitSeb/box64 v0.4.4`, ARM64 Dynarec ON)
  - `libproot.so`, `libproot_loader.so`, `libtalloc.so`, `libandroid_shmem.so` (patched via `patchelf` for standalone `com.deskbox.app`)
- **Online Rootfs & Driver Packs (`packs-v1` — downloaded in-app with SHA-256 verification):** https://github.com/treeklyz-afk/DeskBox/releases/tag/packs-v1
  - `debian12-lxqt-arm64.tar.xz` (~216 MB) — Real ARM64 Debian 12 Bookworm + LXQt Desktop
  - `ubuntu24-xfce-arm64.tar.xz` (~111 MB) — Real ARM64 Ubuntu 24.04 Noble + XFCE4 Desktop
  - `wine-box64-arm64.tar.xz` (~96 MB) — Official Kron4ek Wine 11.23 amd64
  - `dxvk-vkd3d.tar.xz` (~10 MB) — Official DXVK 3.2.1 (DirectX → Vulkan)
  - `virgl-universal-arm64.tar.xz` (~4 MB) — Termux `virglrenderer-bin` 1.3.0 + `angle-android` + `libepoxy`
  - `mesa-turnip-arm64.tar.xz` (~2 MB) — Official Winlator Turnip v25.1.0-R2 Vulkan (Adreno)
  - `packages-manifest.json` — Live manifest with exact sizes & SHA-256 hashes

## Key Features
- **Native Dear ImGui UI (GLES3):** Sleek dark slate + cyan theme, responsive DPI scaling for portrait & landscape phones.
- **Full Linux Desktop Support:** Hybrid offline core + online downloadable rootfs packs (`Debian 12 + LXQt` recommended light pack, `Ubuntu 24.04 + XFCE4` full pack).
- **Windows `.exe` Support (`Wine 11.23 + Box64 v0.4.4 + DXVK 3.2.1`):** Dedicated `.EXE Apps` tab, Android File Manager `VIEW` intent for `.exe`, Wine prefix manager, Box64 Dynarec toggle.
- **Resumable Online Package Manager:** OkHttp HTTP Range pause/resume + SHA-256 verification + `tar.gz`/`tar.xz` extraction (`commons-compress` + `xz`).
- **Smart GPU Auto-Detect:** Qualcomm Adreno (**Turnip + Zink**) vs Mali/PowerVR (**VirGL Universal**) vs Software fallback.
- **Live Controls & Console Logs:** Real RAM/CPU/Storage telemetry, trackpad & direct touch modes, floating `L`/`R` mouse buttons, soft keyboard toggle, and real-time PRoot/Box64 shell execution.

## Repository Structure
```text
DeskBox/
├── .github/workflows/
│   ├── build-apk.yml            # Downloads core-runtime-v1 into jniLibs & builds APKs
│   ├── build-native-runtime.yml # Cross-compiles real Box64 v0.4.4 + patches real PRoot
│   └── publish-packs.yml        # Builds real ARM64 rootfs + Wine/DXVK/Turnip/VirGL + SHA-256 manifest
├── manifests/
│   └── packages-manifest.json   # Synced offline fallback copy of live SHA-256 manifest
└── app/src/main/
    ├── java/com/deskbox/app/    # Thin Kotlin bridge (GLView, Downloader, Telemetry, RuntimeEngine)
    └── cpp/                     # Native C++17 + vendored Dear ImGui v1.91.5 (GLES3)
```
