# Armory Lite 2.1 for the ASUS TUF Gaming F15 FX506HC

Double-click **ArmoryLite-Setup.msi** to install for your Windows account. Find **Armory Lite** in Start and remove it from Settings → Apps → Installed apps. The MSI installs the app and notices under `%LOCALAPPDATA%\Programs\Armory Lite`. This is an independently built, unsigned Windows app. You can also run **ArmoryLite.exe** directly.

## Fn shortcut popups

Leave Armory Lite open or minimized. Open **Fn keys** and select **Test popup**. A small panel should appear at the top of the primary display for about two seconds. The **On** button disables popups and saves your preference. Close the app to stop listening. It does not start automatically.

Use **Fn + Down** and **Fn + Up** to check keyboard brightness. The app listens for ASUS firmware shortcut notifications through Windows Management Instrumentation. It also reads keyboard brightness changes and Windows display brightness notifications. Other software changing brightness can trigger the same popup. There is no keyboard hook and no recording of typed text.

**Listening for ASUS shortcuts** means the driver subscription is open. The last-event line tells you when an event has arrived. If the event interface is unavailable, Armory Lite retries while brightness monitoring continues. For shortcuts such as Fn + F5, the popup identifies the shortcut. The FX506HC does not reliably report the resulting fan preset. Windows handles volume feedback. Some keys may be handled entirely by firmware or Windows, and exclusive fullscreen apps can hide overlays. Armory Lite leaves the [ASUS shortcut functions](https://dlcdnets.asus.com/pub/ASUS/GamingNB/FX506HC/E18638_FX506H_FX706H_EM_V2.pdf#page=38) with the existing drivers.

## Keyboard lighting

Open **Lighting**. Set brightness above Off and select **Static**, then click a color or **Custom**. This sends a temporary preview to the laptop. **Save effect** asks the keyboard to retain the selection after reboot. Breathing, Color cycle and Strobe offer three speeds. Strobe flashes. Color cycle picks its own colors.

**Save timing** writes all four lighting choices together. Leave **Awake** on to see the backlight while using the laptop. The controller reports brightness but does not reliably report the active color, effect or timing. The keyboard picture represents your selection. Armory Lite remembers saved choices and opens without automatically writing them back. If another lighting app overrides the color, exit that app and choose Preview again.

## Laptop controls

- **Home** displays usage history, NVIDIA temperature, fan speeds, battery and Windows power mode. The CPU requires two samples. Gaps represent missing readings. Live pauses sampling. Minimize or switch tabs to stop polling the GPU. Monitoring defaults to off on battery and on with AC, and resets when the power source changes.
- **Refresh rate** previews a supported rate on the primary display. Keep applies it for the session. Revert, Escape, closing or waiting 15 seconds requests the previous rate.
- **Device** selects ASUS cooling presets independently of Windows power mode. Turbo requires AC. Fn + F5 and ASUS software can override them. Cooling and charge highlights indicate the last accepted request in this session. Select 100% to remove the lower charge limit.
- **Graphics mode** uses the ASUS GPU switch. Eco disables the NVIDIA GPU. Close games and disconnect external displays before switching. Select Standard to enable it again. This differs from the Home GPU monitoring switch.
- **Profiles** saves three sets of selected lighting, brightness and Windows power mode. Choose Apply or link an installed game or app and use Launch + apply. Confirm the path before launching. Linked apps never launch automatically. Profile data and saved selections are stored under `HKCU\Software\ArmoryLite` and remain after uninstall. Uninstalling does not reset hardware settings.
- **Tools** opens Windows settings and official support pages for the [FX506HC](https://www.asus.com/supportonly/fx506hc/helpdesk_download/) and [Armoury Crate](https://www.asus.com/supportonly/armoury%20crate/helpdesk_download/).

This app uses the installed ASUS System Control Interface. Controls depend on drivers, power and firmware support. This laptop did not return usable CPU temperature, MUX switch or custom fan curve data. The app does not provide ASUS cloud services, Aura Sync across peripherals, Aura Creator, GameVisual, overclocking or automatic driver updates. The [ASUS Armoury Crate feature guide](https://www.asus.com/us/support/faq/1043747/) describes vendor software and model-specific availability.

## Development

Blood handles dashboard state, charts, profiles, interaction and page layouts. C connects the app to Win32, NVIDIA NVML and the FX506HC firmware. ASUS writes are restricted to this board. No installer actions change hardware settings or add a background service.

Close the portable app before rebuilding. From PowerShell in this directory run

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Fetch -Check
python package_msi.py
```

The build downloads [Blood 0.0.30](https://github.com/anomalyco/blood/releases/tag/v0.0.30) and [LLVM-MinGW 20261215](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) into `.tools`, verifies SHA-256, emits LLVM IR and links the native app. Omit -Fetch when the tools are already present. The installer build uses Windows Installer and MakeCab. Python is only needed to package the MSI.

The separate osd_smoke.c integration test subscribes to ASUS events, displays one test popup, and checks visibility, focus and automatic dismissal. The read-only -Check run tests usage history, fan conversion, pause/resume, GPU sampling, RGB encoding, page changes and timeout handling. It blocks hardware writes and profile changes, briefly polls the NVIDIA GPU and renders six BMPs in `.build`. Verify the MSI payload with a Windows Installer administrative extraction and compare the EXE hashes.

Hardware references include the [ASUS ACPI interface](https://github.com/seerge/g-helper/blob/main/app/AsusACPI.cs), [TUF RGB command definitions](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/master/drivers/platform/asus/asus-wmi.c), [Windows display API](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-changedisplaysettingsexw) and [Windows power mode identifiers](https://github.com/Charles-YYH/PowerModeSwitcher/blob/master/PowerModeSwitcher/PowerMode.cs).
