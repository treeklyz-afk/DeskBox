# DeskBox — Native C++ Dear ImGui Android Desktop & .EXE Launcher

**DeskBox** is an Android (`arm64-v8a`) desktop environment app built with **Native C++17 + Dear ImGui (OpenGL ES 3.0)**, designed to be lightweight, fast, and smooth on mobile phones.

## Key Features
- **Native Dear ImGui UI (GLES3):** Sleek dark slate + cyan theme, responsive DPI scaling for portrait & landscape phones.
- **Full Linux Desktop Support:** Hybrid offline core + online downloadable rootfs packs (**Debian 12 + LXQt** default light pack, **Ubuntu 24.04 + XFCE** full pack).
- **Windows `.exe` Support (Wine + Box64):** Dedicated **`.EXE Apps`** tab, Android File Manager `VIEW` intent for `.exe`, Wine prefix management, **Box64 Dynarec** toggle, and **DXVK** support.
- **Resumable Online Package Manager:** OkHttp HTTP Range resume + SHA-256 verification + `.tar.gz`/`.tar.xz` extraction (`commons-compress` + `xz`) pulling from `manifests/packages-manifest.json`.
- **Smart GPU Auto-Detect:** Automatically detects Qualcomm Adreno (**Turnip + Zink**) vs Mali/PowerVR (**VirGL Universal**) vs Software fallback.
- **Live Controls & Console Logs:** Real RAM/CPU/Storage telemetry, trackpad & direct touch modes, floating `L`/`R` mouse buttons, soft keyboard toggle, and real-time shell log console.
- **Android 14+ Ready (`jniLibs`):** Uses `extractNativeLibs="true"` so bundled `libproot.so` / `libbox64.so` / `libx11bridge.so` execute cleanly on modern Android.

## Repository Structure
```text
DeskBox/
├── .github/workflows/
│   ├── build-apk.yml          # Compiles arm64-v8a Debug & Release APKs
│   └── publish-packs.yml      # Optional helper to publish online packs to Releases
├── manifests/
│   └── packages-manifest.json # Online catalog for Debian/Ubuntu/Wine+Box64/Turnip/VirGL
└── app/src/main/
    ├── java/com/deskbox/app/  # Thin Kotlin bridge (GLView, Downloader, Telemetry, RuntimeEngine)
    └── cpp/                   # Native C++17 + vendored Dear ImGui v1.91.5 (GLES3)
```

## Download / Build APK via GitHub Actions
1. Push to `main` (or trigger **Actions → Build DeskBox Android APK → Run workflow**).
2. Open the finished workflow run and download **`DeskBox-arm64-v8a-debug-apk`** or **`DeskBox-arm64-v8a-release-apk`**.
3. Tagging a release (e.g. `git tag v1.0.0 && git push --tags`) automatically publishes both APKs to **GitHub Releases**.

## Adding Full Offline/Online Runtime Binaries
- **To bundle native binaries inside the APK:** place ARM64 executables in `app/src/main/jniLibs/arm64-v8a/` named `libproot.so`, `libbox64.so`, and `libx11bridge.so` (DeskBox detects them automatically on startup!).
- **To host large desktop / Wine packs online:** upload `.tar.xz` archives (`debian12-lxqt-arm64.tar.xz`, `ubuntu24-xfce-arm64.tar.xz`, `wine-box64-arm64.tar.xz`, `mesa-turnip-arm64.tar.xz`, `virgl-universal-arm64.tar.xz`) to GitHub Release tag **`packs-v1`**, matching `manifests/packages-manifest.json`.
