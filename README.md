<h1 align="center">Armory Lite</h1>

<p align="center">
  A lightweight Windows control panel for the <strong>ASUS TUF Gaming F15 FX506HC</strong><br>
  Built with Blood and C &nbsp;·&nbsp; Windows x64 &nbsp;·&nbsp; 235 KiB portable executable
</p>

<p align="center">
  <strong><a href="https://github.com/junaidmugloo/Armoury-Crate/releases/download/v2.1.0/ArmoryLite-Setup.msi">Download the installer</a></strong>
  &nbsp;·&nbsp; <a href="https://github.com/junaidmugloo/Armoury-Crate/releases/download/v2.1.0/ArmoryLite.exe">Portable EXE</a>
  &nbsp;·&nbsp; <a href="https://github.com/junaidmugloo/Armoury-Crate/releases/tag/v2.1.0">Release notes for v2.1.0</a>
</p>

<p align="center">
  <a href="https://github.com/junaidmugloo/Armoury-Crate/raw/refs/heads/main/Armory-Lite-LinkedIn.mp4"><img src="./Armory-Lite-Cover.png" width="34%" alt="Open the 28-second Armory Lite video demo"></a>
  <a href="./Preview.png"><img src="./Preview.png" width="59%" alt="Armory Lite dashboard with live CPU, GPU and memory charts, fan speeds, power modes and display refresh rates"></a>
</p>

<p align="center">
  <strong><a href="https://github.com/junaidmugloo/Armoury-Crate/raw/refs/heads/main/Armory-Lite-LinkedIn.mp4">▶ Open the 28-second demo</a></strong>
  &nbsp;·&nbsp; MP4, 5.1 MiB &nbsp;·&nbsp; <a href="./Preview.png">Full-size dashboard</a>
</p>

I built Armory Lite to bring the Armoury Crate controls I use every day into one small Windows app. I can check fan speeds, switch power modes, set a charge limit and change the keyboard lighting. When I minimize the dashboard, I can still see keyboard brightness popups while I work.

The interface and app logic are written in [Blood](https://github.com/anomalyco/blood). A C bridge connects them to Win32, ASUS firmware and NVIDIA sensors. The v2.1.0 executable is **240,128 bytes**. The installer adds no background service or startup task.

## Get started

This is an independent, unsigned project for Windows x64. ASUS hardware controls require the **FX506HC** board and the [ASUS System Control Interface driver](https://www.asus.com/supportonly/fx506hc/helpdesk_download/). Driver and firmware versions can affect which controls appear.

1. [Install Armory Lite](https://github.com/junaidmugloo/Armoury-Crate/releases/download/v2.1.0/ArmoryLite-Setup.msi) for your Windows account and open it from Start. You can also [run the portable app](https://github.com/junaidmugloo/Armoury-Crate/releases/download/v2.1.0/ArmoryLite.exe) directly.
2. On **Home**, give the CPU chart two samples to start. Gaps in the charts mean a reading was unavailable.
3. Open **Fn keys** and select **Test popup**. A panel should appear at the top of your primary display for about two seconds. Leave the app open or minimized to keep popups active.

## What you can control

| Page | Controls |
| --- | --- |
| **Home** | See 40 seconds of CPU, GPU and memory history, NVIDIA temperature, fan speeds and battery status. Switch Windows power mode or preview a display refresh rate. |
| **Lighting** | Preview a color, adjust brightness and save Static, Breathing, Color cycle or Strobe effects. Choose when the keyboard lights up. |
| **Device** | Select Silent, Performance or Turbo cooling, set a 60%, 80% or 100% charge limit, and switch between Standard and Eco graphics. |
| **Profiles** | Save three combinations of lighting, brightness and Windows power mode. Link a local game or app and select **Launch + apply** to start it with a profile. |
| **Tools** | Jump to Windows settings, [laptop drivers](https://www.asus.com/supportonly/fx506hc/helpdesk_download/) and [ASUS support](https://www.asus.com/supportonly/armoury%20crate/helpdesk_download/). |
| **Fn keys** | Test or toggle shortcut popups and inspect the last event reported by the driver. |

<p align="center">
  <a href="./Lighting.png"><img src="./Lighting.png" width="48%" alt="Keyboard lighting preview and effect controls"></a>
  <a href="./FnKeys.png"><img src="./FnKeys.png" width="48%" alt="Fn shortcut status and popup test"></a>
</p>

## Using the laptop controls

**Power and cooling.** Windows power mode and ASUS cooling presets are independent. Turbo requires AC power. Fn + F5 or another ASUS utility can override a preset. The cooling and charging highlights show the last request the driver accepted in this session. Select 100% to remove a lower charge limit.

**Graphics.** Eco disables the NVIDIA GPU. Close games and disconnect external displays before switching. Select Standard to enable it again. The GPU switch on Home only controls monitoring. Monitoring defaults to off on battery and on when plugged in, and resets when the power source changes. Switching tabs or minimizing stops GPU polling.

**Display.** Select a supported refresh rate on Home. Choose **Keep** to use it for the session. **Revert**, Escape, closing the app or waiting 15 seconds requests the previous rate.

<details>
<summary><strong>How do I change the keyboard color?</strong></summary>

On **Lighting**, set brightness above Off, choose **Static** and select a swatch or **Custom**. This sends a temporary preview. Choose **Save effect** to ask the keyboard to retain it after a reboot. Animated effects offer three speeds. Color cycle chooses its own colors and Strobe produces flashing light.

If the backlight stays dark, enable **Awake** and choose **Save timing**. This writes all four timing choices together. If another lighting utility overrides the color, exit it and select **Preview** again.

The keyboard has a single RGB zone. The transparent WASD keys share the same color as the rest of the keyboard. The controller reports brightness but cannot reliably report the current color, effect or timing. The preview shows your selection. Armory Lite remembers saved choices without reapplying them on startup.

</details>

<details>
<summary><strong>Why do some Fn keys show no popup?</strong></summary>

Try **Fn + Down** and **Fn + Up** for keyboard brightness. If popups are disabled, turn them on under **Fn keys**. The app listens for ASUS firmware events through Windows Management Instrumentation and monitors keyboard and display brightness changes. Other apps changing brightness can also trigger a popup. Armory Lite uses no keyboard hook and records no typed text.

**Listening for ASUS shortcuts** means the driver subscription is open. Check the last-event line to see whether the driver sent an event. If the interface is unavailable, the app retries while brightness monitoring continues. Closing Armory Lite stops the listener.

Some [ASUS shortcuts](https://dlcdnets.asus.com/pub/ASUS/GamingNB/FX506HC/E18638_FX506H_FX706H_EM_V2.pdf#page=38) are handled entirely by firmware or Windows. Windows handles volume feedback. For Fn + F5, the popup identifies the shortcut because the FX506HC does not reliably report the resulting cooling preset. Exclusive fullscreen apps can hide overlays.

</details>

<details>
<summary><strong>Where are profiles stored and how do I uninstall?</strong></summary>

Profiles and saved selections live in `HKCU\Software\ArmoryLite`. Confirm the linked executable path before selecting **Launch + apply**. Linked programs only start when you request it.

The MSI installs the app and notices under `%LOCALAPPDATA%\Programs\Armory Lite`. Remove it from **Settings → Apps → Installed apps**. Uninstalling leaves saved preferences and hardware settings in place.

</details>

### Hardware limits

The FX506HC tested here did not expose usable CPU temperature, MUX switch or custom fan curve data. Armory Lite also leaves out per-key RGB, peripheral Aura Sync, Aura Creator, GameVisual, overclocking, ASUS cloud services and automatic driver updates. See the [ASUS feature guide](https://www.asus.com/us/support/faq/1043747/) for model-specific vendor features.

## Build from source

Close the portable app before rebuilding. From PowerShell in the repository root, run

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Fetch -Check
```

[build.ps1](./build.ps1) downloads [Blood 0.0.30](https://github.com/anomalyco/blood/releases/tag/v0.0.30) and [LLVM-MinGW 20261215](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) into `.tools`, verifies the archives with SHA-256, emits LLVM IR and links `ArmoryLite.exe`. Omit `-Fetch` on subsequent builds.

The `-Check` run blocks hardware writes and profile changes. It checks chart history, fan conversion, pause and resume, GPU sampling, RGB encoding, page changes and timeouts. It briefly polls the NVIDIA GPU and renders six BMP previews in `.build`. The separate [popup integration test](./osd_smoke.c) checks visibility, focus and automatic dismissal.

To package `ArmoryLite-Setup.msi`, run `python package_msi.py`. This step uses Python, Windows Installer and MakeCab. You can verify the payload by comparing the SHA-256 hash of the extracted EXE with the build output.

### Source map

| Component | Files |
| --- | --- |
| Blood entry point, state and interface | [main.blood](./main.blood), [ui.blood](./ui.blood), [pages.blood](./pages.blood), [options.blood](./options.blood) |
| Native Windows integration | [native.c](./native.c), [controls.c](./controls.c), [osd.c](./osd.c) |
| Hardware controls and monitoring | [asus.c](./asus.c), [sensors.c](./sensors.c) |
| Build and packaging | [package.blood](./package.blood), [build.ps1](./build.ps1), [package_msi.py](./package_msi.py) |

Hardware references include the [ASUS ACPI interface](https://github.com/seerge/g-helper/blob/main/app/AsusACPI.cs), [TUF RGB command definitions](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/master/drivers/platform/asus/asus-wmi.c), [Windows display API](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-changedisplaysettingsexw) and [Windows power mode identifiers](https://github.com/Charles-YYH/PowerModeSwitcher/blob/master/PowerModeSwitcher/PowerMode.cs).
