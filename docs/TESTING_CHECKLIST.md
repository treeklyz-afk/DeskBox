# ZX Desktop OS v2.0.0 — Testing Checklist & Dependency Pins

## Primary Target Device
- **Device:** Realme P1 (ARM64 `aarch64`, 6 GB RAM)
- **OS:** Android 16 (16 KB page-size compatible native binaries)
- **No root required**

## Pinned Dependencies
| Component | Version | Source |
| --- | --- | --- |
| Dear ImGui | `v1.91.5` | Vendored in `app/src/main/cpp/third_party/imgui` |
| Box64 (ARM64 Dynarec) | `v0.4.4` | `ptitSeb/box64` (pure NDK r26c, 16 KB aligned) |
| PRoot | `v5.1.107.106` | `termux/proot` + static `talloc 2.4.2` (zero `patchelf`!) |
| Android NDK | `26.3.11579264` | GitHub Actions `sdkmanager` |
| CMake / Gradle / AGP | `3.22.1` / `8.9` / `8.5.2` | GitHub Actions |
| Kotlin | `2.0.20` | Gradle plugin |
| OkHttp | `4.12.0` | Resumable HTTP Range downloader |
| Commons Compress / XZ | `1.26.2` / `1.10` | `.tar.gz` / `.tar.xz` extraction with hardlinks |
| Debian 12 + LXQt | Bookworm ARM64 | `packs-v1/debian12-lxqt-arm64.tar.xz` |
| Ubuntu 24.04 + XFCE4 | Noble ARM64 | `packs-v1/ubuntu24-xfce-arm64.tar.xz` |
| Wine amd64 | `11.23` | `Kron4ek/Wine-Builds` (`packs-v1`) |
| DXVK | `3.2.1` | `doitsujin/dxvk` (`packs-v1`) |
| Mesa Turnip | `v25.1.0-R2` | `K11MCH1/WinlatorTurnipDrivers` (`packs-v1`) |
| VirGL Universal | `1.3.0` | Termux `virglrenderer-bin` + `angle-android` + `libepoxy` |

## Manual Verification Checklist
1. [ ] Install `DeskBox-arm64-v8a-release.apk` (`v2.0.0`) on Realme P1 (Android 16).
2. [ ] Allow **All Files Access** (`/sdcard/DeskBox`) & **Notifications** on first open.
3. [ ] Download **Debian 12 + LXQt** pack once → verify `.tar.xz` is saved permanently under `/sdcard/DeskBox/Packs/`.
4. [ ] Disable Wi-Fi / Mobile Data → reopen app → verify it **does NOT ask to download again** and opens Home UI offline.
5. [ ] Tap **Enter Desktop** → verify **fullscreen landscape ZX Desktop OS** opens immediately with `#080D18` wallpaper, icons grid, **Start Menu**, and **Taskbar**.
6. [ ] Open **File Manager** → browse `/sdcard/DeskBox`, create folder/file, copy/paste, open text file in **Text Editor**, save changes.
7. [ ] Open **Terminal** → run `uname -a`, `pwd`, `ls -la`, `box64 --version` → confirm real PRoot execution (NO `code 139` SIGSEGV!).
8. [ ] Open **Task Manager**, **Calculator**, **Settings** (change wallpaper/theme/crosshair style), and **App Center** (APT install).
9. [ ] Tap **`X11`** on Taskbar / **Linux GUI** icon → confirm real **LXQt/XFCE4** desktop connects over `127.0.0.1:5901` with smooth crosshair cursor.
10. [ ] Open **Wine .EXE Wizard** → pick a compatible Windows `.exe` → verify prefix creation & honest dependency reporting.
11. [ ] Verify **CrashActivity** recovers cleanly instead of blank/black screen if an exception occurs.

## Honest Scope Notes
- PRoot is a rootless userspace compatibility layer (not a hardware VM; `systemd` is not active inside PRoot).
- Universal Windows `.exe` compatibility is not claimed; incompatible apps report clear errors/missing dependencies.
- Never execute untrusted `.exe` files automatically; user approval and isolated prefixes are enforced.
