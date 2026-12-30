# ZX Desktop OS (DeskBox) — Kali Linux NetHunter Edition

**ZX Desktop OS v3.1.0** (`com.deskbox.app`, powered by **ZX Studio**) is an Android (`arm64-v8a`, no root) desktop computer environment built with **Native C++17 + Dear ImGui v1.91.5 (OpenGL ES 3.0)**, powered by **pure-NDK 16 KB aligned Box64 v0.4.4 (ARM64 Dynarec)** and **pure-NDK `termux/proot` (static `libtalloc.a`, zero `patchelf`)**, running **Kali Linux NetHunter Dark (XFCE4)** from ONE single **`zx.tar.gz`** bundle with **Wine 11.23 amd64**, **DXVK 3.2.1**, **Mesa Turnip v25.1.0-R2**, **VirGL Universal**, and **Reverse Engineering & Kali Security CLI tools** baked in.

## Releases & Verified Downloads (Clean Set)
- **App APK (`v3.1.0`):** https://github.com/treeklyz-afk/DeskBox/releases/tag/v3.1.0
- **Core Native Runtime (`core-runtime-v2` — bundled in APK):** https://github.com/treeklyz-afk/DeskBox/releases/tag/core-runtime-v2
  - `libbox64.so` (`ptitSeb/box64 v0.4.4`, ARM64 Dynarec ON, 16 KB aligned)
  - `libproot.so`, `libproot_loader.so` (`termux/proot v5.1.107.106` compiled directly with NDK r26d + static `libtalloc.a`, `NEEDED: [libdl.so, libc.so]` only)
- **Kali Linux NetHunter Bundle (`kali-nethunter-v2` — 1 file, offline forever!):** https://github.com/treeklyz-afk/DeskBox/releases/tag/kali-nethunter-v2
  - `zx.tar.gz` — **Official Kali Rolling ARM64 + `Kali-Dark` XFCE4 (icons, panel & wallpaper fixed) + Firefox ESR (PRoot net fixed) + PulseAudio + Wine 11.23 + DXVK 3.2.1 + VirGL + Turnip + `winetricks` + Kali & Reverse Engineering Tools (`radare2`, `gdb`, `binutils`, `strace`, `ltrace`, `binwalk`, `nmap`, `tshark`, `sqlmap`, `nikto`, `john`, `hydra`, `gobuster`, `dirb`, `socat`, `python3`, `gcc`, `git`, etc.)**
  - `packages-manifest.json` — Live SHA-256 manifest

## What's Fixed in `v3.1.0`
- **Black Desktop / Missing Icons / Missing Panel FIXED:**
  - Installed `librsvg2-common`, `gdk-pixbuf` bin helper, `tango-icon-theme`, `shared-mime-info`, `xfce4-whiskermenu-plugin`, and refreshed icon/MIME/pixbuf caches.
  - Exported **`GLYCIN_DISABLE_SANDBOX=i-know-the-risks`**, **`GSK_RENDERER=cairo`**, and **`GDK_BACKEND=x11`** everywhere to fix Kali 2026's `gdk-pixbuf 2.44` + `glycin`/`bwrap` crash inside Android PRoot.
  - Added a verified `1280x720` Kali Dark PNG wallpaper (`xfce4-desktop.xml`) + pre-configured top panel (`xfce4-panel.xml`) + reliable XDG desktop shortcut icons (`Kali Terminal`, `Firefox`, `Phone Storage`, `Winlator EXE`, `RE Tools`, `Task Manager`).
- **Zombie `Xtigervnc` / `server already running` BUG FIXED:**
  - [`RuntimeEngine.kt`](app/src/main/java/com/deskbox/app/RuntimeEngine.kt) now forcibly tears down the full Linux process tree (`Xtigervnc`, `xfce4-session`, `xfdesktop`, `xfce4-panel`, `xfwm4`, `pulseaudio`, `libproot.so`) on exit and before launch, deletes stale `/tmp/.X1-lock` + `X1`, and waits for port `5901` to close before starting a fresh display.
- **Much Faster Boot:**
  - Disabled slow background autostart daemons (`blueman`, `xfce4-power-manager`, `light-locker`, `nm-applet`, `gnome-keyring-*`, `at-spi-dbus-bus`, `pulseaudio`, `xiccd`).
  - Uses `dbus-run-session -- startxfce4`, async PulseAudio startup, `0.04s` X11 socket polling, and `-deferupdate 10` on Xtigervnc.
- **Winlator Stack & Reverse Engineering Tools:**
  - Full **Wine 11.23 amd64 + Box64 v0.4.4 + DXVK 3.2.1 + Turnip + VirGL + `winetricks` + `cabextract`** stack with `.exe`/`.msi` double-click support (`zx-run-exe`).
  - Added **`RE Tools`** desktop shortcut checking `radare2`, `gdb`, `objdump`, `readelf`, `strings`, `strace`, `ltrace`, `binwalk`, `nmap`, `tshark`, `sqlmap`, `nikto`, `john`, `hydra`, `gobuster`, `dirb`, `python3`, `gcc`, `winetricks`.

## Honest Technical Notes
- **PRoot is rootless Linux userspace**, not a full VM; `systemd` does not run automatically inside PRoot.
- **Winlator** is a separate Android app; ZX Desktop OS integrates the same core stack (**Wine + Box64 + DXVK + Turnip/VirGL**) directly inside Kali NetHunter.
- **Windows `.exe` compatibility** depends on Wine + Box64 + GPU driver support and is not universal. Untrusted `.exe` files are never executed automatically.
