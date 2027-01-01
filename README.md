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
3. Open **Fn keys** and select **Test popup**. A panel should appear at the top of your primary display for about two seconds. In v2.1.2, the listener stays active when you close the dashboard.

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

**System tray (v2.1.2).** Close the dashboard with **X** or **Alt + F4** to keep Fn shortcuts and popups active while dashboard monitoring stops. Click the tray icon or launch Armory Lite again to reopen it. Right-click the icon and choose **Quit Armory Lite** to stop the listener before upgrading or uninstalling. Use **Smart → Start with Windows** in v2.3.0 to launch in the tray at sign-in.

**Windows theme (v2.1.2).** The dashboard and Fn popups follow the Windows app mode and accent color under **Settings → Personalization → Colors**. Labels adjust for contrast. Keyboard lighting and saved profile colors stay independent.

**Fn lighting shortcuts.** **Fn + Right** cycles through Static → Breathing → Color cycle → Strobe → Equalizer → Static in v2.2.0. **Fn + Left** goes in reverse. Strobe flashes. Your color and speed stay selected, and the popup shows the new effect when the driver accepts it. The shortcuts also work with popups off. Press **Fn + Up** if the backlight is off. Choose **Lighting → Save effect** to keep the selection after reboot.

### Smart controls (v2.3.0)

The **Smart** tab has five independent switches, all off by default.

| Switch | What happens when enabled |
| --- | --- |
| **Screen Sync** | Samples a 40 × 24 grid on the primary display to choose one keyboard color. Processing is local. No images are saved. Select it manually from Smart or Lighting. Stop from either tab or the tray. |
| **Smart Battery** | On battery, requests Efficiency, 60 Hz and low keyboard brightness. An unlit keyboard stays off. |
| **Auto Game Mode** | Save the **Gaming** profile and link the actual game EXE. With AC connected, bringing that program to the foreground triggers Performance, 144 Hz and the saved lighting and brightness. The rule stays active through Alt + Tab until the process ends. |
| **Start with Windows** | Adds a shortcut for this account that starts the app in the tray at sign-in. Turn it off to remove the shortcut. |
| **Gaming overlay** | Shows CPU, GPU, memory, GPU temperature and available foreground DirectX frame rates. The overlay is click-through and can also be toggled from the tray. GPU polling can use extra battery. |

The two automatic rules continue in the tray. **Partial** means at least one requested setting was unavailable. When the rule ends, the app attempts to restore settings that still match what it applied. The keyboard can only return to the last effect known to Armory Lite. Screen Sync and Equalizer are mutually exclusive.

FPS is estimated from DirectX presentation events. Some programs and exclusive fullscreen modes may not show data. A dash indicates unavailable data. If Windows denies [frame tracing access](https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-starttracew), **Enable FPS** requests Windows approval to run a separate frame counter until the overlay closes. You can leave FPS off and use the other readings.

### Music-reactive lighting (v2.2.0)

Select **Lighting → Equalizer** or press **Fn + Left** once from Static. Play audio on the default Windows output. Nine live bars show the spectrum. Bass drives red, mids drive green and treble drives blue. The FX506HC keyboard displays one blended color at a time. Try **High** sensitivity for quieter tracks. This effect can produce rapid changes in brightness and color.

The [WASAPI loopback stream](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording) follows all playback on the default device, including notifications. The app analyzes samples locally, saves no audio and never opens a microphone. Equalizer changes only the lighting. It leaves playback volume and sound settings alone.

Equalizer runs while selected, including in the tray. Select **Stop equalizer** in Lighting or the tray menu to return to the previous selection. You can also select another effect. Equalizer uses temporary lighting commands and cannot be saved to the keyboard firmware.

### Device settings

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

**Listening for ASUS shortcuts** means the driver subscription is open. Check the last-event line to see whether the driver sent an event. If the interface is unavailable, the app retries while brightness monitoring continues. Use **Quit Armory Lite** in the system tray to stop the listener.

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

The `-Check` run blocks hardware writes and profile changes. It checks chart history, fan conversion, pause and resume, GPU sampling, RGB encoding, page changes and timeouts. It briefly polls the NVIDIA GPU and renders seven BMP previews in `.build`. The separate [popup integration test](./osd_smoke.c) checks visibility, focus and automatic dismissal. The [tray test](./tray_smoke.c) checks both close paths, Fn events, reopening and quitting on an interactive Windows desktop.

To package `ArmoryLite-Setup.msi`, run `python package_msi.py`. This step uses Python, Windows Installer and MakeCab. You can verify the payload by comparing the SHA-256 hash of the extracted EXE with the build output.

### Source map

| Component | Files |
| --- | --- |
| Blood entry point, state and interface | [main.blood](./main.blood), [ui.blood](./ui.blood), [pages.blood](./pages.blood), [options.blood](./options.blood) |
| Native Windows integration | [native.c](./native.c), [controls.c](./controls.c), [osd.c](./osd.c) |
| Hardware controls and monitoring | [asus.c](./asus.c), [sensors.c](./sensors.c), [equalizer.c](./equalizer.c) |
| Build and packaging | [package.blood](./package.blood), [build.ps1](./build.ps1), [package_msi.py](./package_msi.py) |

The [Smart tests](./smart_test.c) exercise dominant color selection, rule priority, DirectX event filtering and a temporary shortcut in the build directory. The optional `--overlay` flag checks hardware readings and a temporary overlay on the interactive desktop.

The [equalizer tests](./equalizer_test.c) check nine frequency bands at three sample rates, silence, color mixing, sample formats and sensitivity. The optional `--endpoint` argument verifies the default output without reading playback packets.

The drawing roles in [palette.blood](./palette.blood) correspond to the Windows theme colors in [theme.c](./theme.c). The app uses negative values for these roles so literal RGB colors pass through unchanged.

Hardware references include the [ASUS ACPI interface](https://github.com/seerge/g-helper/blob/main/app/AsusACPI.cs), [TUF RGB command definitions](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/master/drivers/platform/asus/asus-wmi.c), [Windows display API](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-changedisplaysettingsexw) and [Windows power mode identifiers](https://github.com/Charles-YYH/PowerModeSwitcher/blob/master/PowerModeSwitcher/PowerMode.cs).
