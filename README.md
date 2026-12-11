# ClawHUD

ClawHUD is a lightweight performance HUD for supported **MSI Claw** handhelds and selected **desktop PCs** on **Windows 11**.

It displays FPS, CPU/GPU telemetry, memory usage, fan speed, power, and battery information on supported handhelds without injecting into games or hooking their rendering pipeline. The production HUD is designed around preserving **VRR** compatibility.

<img width="1800" height="1200" alt="111020051792593" src="https://github.com/user-attachments/assets/11702ed8-436b-404d-a8ad-5278421ffdd7" />



---

## Supported devices

### MSI Claw

| Device | Board ID | GPU |
| --- | --- | --- |
| MSI Claw A2VM 7 | `MS-1T42` | Intel Arc |
| MSI Claw A2VM 8 | `MS-1T52` | Intel Arc |
| MSI Claw 8 EX AI+ | `MS-1T91` | Intel Arc |
| MSI Claw A8 BZ2EM | `MS-1T8K` | AMD |

### Desktop (initial support)

| Motherboard | Reference CPU | Reference GPU |
| --- | --- | --- |
| Gigabyte B650M K | AMD Ryzen 5 7600 | NVIDIA GeForce RTX 4070 SUPER |

Desktop support is currently limited to the admitted motherboard profile and the reference single-GPU configuration above. Other CPU/GPU combinations and multi-GPU systems are not validated or officially supported. Desktop is supported in standalone mode only, not SteamAddon managed mode.

**Windows 11 x64** is required for both profiles. Telemetry availability depends on hardware, drivers, and the applicable telemetry source.

ClawHUD checks the baseboard ID at startup. Unsupported devices are rejected instead of running with unverified hardware behavior.

---

## Features

- Lightweight, tray-first performance HUD
- FPS and system/hardware telemetry
- `Always` and `In-game only` display modes
- Automatic foreground game detection
- Global `F8` hotkey to show or hide the HUD
- Start ClawHUD with Windows
- HUD size adjustment
- `Unispace` and `Segoe UI Variable` fonts
- Left / Center / Right alignment
- Full-width or content-width HUD background
- HUD opacity adjustment
- Intel VRR Range Fix for affected MSI Claw internal panels and LG 27GS65F external monitors
- Silent application update checks at startup

ClawHUD runs from the system tray. Open **Settings** from the tray icon to configure the HUD.

---

## Telemetry

### MSI Claw telemetry

ClawHUD combines PresentMon API2, Windows telemetry, and MSI-specific EC telemetry on supported handhelds.

| HUD item | Displayed information | Source |
| --- | --- | --- |
| **FPS** | Displayed FPS for the active FPS target | [PresentMon API2](https://github.com/GameTechDev/PresentMon) |
| **CPU** | CPU usage + clock + temperature | PresentMon API2 + MSI EC |
| **GPU** | GPU usage + clock + power | PresentMon API2 |
| **TDP** | Intel CPU package power / A8 ADLX `GPUPower()` (legacy label) | MSI EC / AMD ADLX |
| **RAM** | System memory usage | Windows |
| **VRAM** | GPU memory usage | PresentMon API2 |
| **FAN** | Fan speed | MSI EC |
| **BAT** | Battery level + estimated remaining time while on battery | Windows + MSI EC |

MSI EC telemetry is read through ClawHUD's narrowly scoped read-only EC helper. On the exact MSI Claw A8 BZ2EM (`MS-1T8K`), EC access includes CPU temperature, the first fan tachometer, and DC-only battery current/voltage for the existing remaining-time estimator. The A8 battery decoder uses MSI's statically reconstructed one's-complement current format; its raw semantics and scale remain unverified on physical A8 hardware. The first discharge-power sample and first estimator result are recorded once in the ordinary log, including when debug logging is disabled. A8 legacy HUD `TDP` is ADLX GPU `GPUPower()`; battery-system discharge power is a separate EC measurement used only for BAT remaining time. The two values are not interchangeable or added together. The legacy TDP label does not establish whole-APU package-power semantics. See [MSI EC Telemetry Reference](docs/MSI_EC_TELEMETRY_REFERENCE.md) for implementation details.

Missing telemetry is never reported as a synthetic numeric zero. Most devices omit unavailable metric groups; the A8 HUD marks unavailable metrics with `--` placeholders.

### Desktop telemetry

Desktop hardware metrics are read from LibreHardwareMonitor independently of the MSI Claw telemetry path. PresentMon API2 remains the FPS source.

| HUD item | Displayed information | Source |
| --- | --- | --- |
| **FPS** | Displayed FPS for the active FPS target | PresentMon API2 |
| **CPU** | Usage, average core clock, temperature, package power, CPU fan RPM | LibreHardwareMonitor |
| **GPU** | Usage, core clock, temperature, package power, average GPU fan RPM | LibreHardwareMonitor |
| **RAM** | System memory used | LibreHardwareMonitor |
| **VRAM** | GPU memory used | LibreHardwareMonitor |

CPU and GPU power and fan speeds are displayed within their respective sections. GPU fan RPM is the average of available valid GPU fan readings, including zero. On the B650M K profile, motherboard Fan #1 is mapped to the CPU fan; system fans are not displayed. Desktop has no separate TDP, FAN, or BAT section.

#### Desktop setup

1. Install [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor) and [PawnIO](https://pawnio.eu/) separately.
2. Run LibreHardwareMonitor and enable **Remote Web Server** with port **8085**.
3. Confirm that [http://127.0.0.1:8085/data.json](http://127.0.0.1:8085/data.json) returns sensor data.
4. Run ClawHUD using the normal standalone installation.

Keep LibreHardwareMonitor running while using desktop hardware telemetry. ClawHUD does not install, update, or manage LibreHardwareMonitor or PawnIO. It reads the fixed local endpoint in the background and automatically retries while HUD sampling is active. Missing readings are omitted; if Libre is unavailable, FPS remains independent and can still be displayed when available. The existing ClawHUD PresentMon runtime installation is unchanged.

### FPS and Intel XeFG

FPS is sourced from PresentMon API2. Some Intel driver-side XeFG paths can generate frames that are not fully visible to normal OS-level PresentMon observation, so the FPS shown by ClawHUD may not always represent every physically generated/output frame in those configurations.

---

## Game detection

ClawHUD automatically tries to identify the game that currently owns the foreground window. The detection path includes normal Windows games as well as Steam and Microsoft/Xbox game context.

Game detection is still under development and **may not work perfectly with every game, launcher, or unusual window configuration**.

- **Always** keeps the HUD visible without depending on game detection. FPS follows the current eligible foreground application when PresentMon can provide a valid stream.
- **In-game only** depends on automatic game detection. If a game is not detected correctly, the HUD may not appear automatically.
- `F8` can be used to manually show or hide the HUD.

The implementation intentionally avoids continuous process polling for game detection. See [Game Detection Redesign](docs/GAME_DETECTION_REDESIGN_PR_PLAN_2026-08-31.md) for the internal design.

---

## Settings

Settings opens from the system tray as a single compact page. There are no separate Settings, Tweaks, or About tabs.

The page contains the following cards, with Intel VRR Range Fix shown only on supported devices:

1. **HUD** — Enable HUD and choose `In-game only` or `Always`.
2. **Appearance** — HUD size, font, and Left / Center / Right alignment.
3. **HUD background / opacity** — Full width or Content width, plus HUD opacity.
4. **Intel VRR Range Fix** — Enable or disable the display tweak.
5. **Start with Windows** — Choose whether ClawHUD starts with Windows.

**HUD opacity applies to the complete HUD**, including the background, text, values, units, and separators.

Settings are persisted between launches.

---

## Intel VRR Range Fix

**Intel VRR Range Fix** is available directly on the main Settings page and only on devices with the Intel VRR capability.

This tweak restores the native VRR range on affected MSI Claw internal displays and on the **LG 27GS65F** external monitor when connected to the Intel GPU. It runs on application startup when enabled.

The LG-specific path requires a **single active display**, an exact `GSM5C8C` LG monitor identity, and an exact Windows display target ↔ Intel IGCL adapter/output match. It changes only the observed `RECOMMENDED / 90–180 Hz` state to `EXCELLENT / 48–180 Hz`, and checks the result by reading IGCL again. If `48–180 Hz` is already active, no write is performed. Other profiles, including `CUSTOM` and `OFF`, are preserved. **When the LG 27GS65F is not detected, no LG fix is applied and no 'not applied' result is surfaced:** a stale LG status is cleared instead. The existing MSI Claw internal-panel handling is unaffected. The automatic tweak does **not** modify Windows refresh modes, display EDIDs, or the game's presentation path.

The LG profile change was verified on real LG 27GS65F hardware and remained after reboot; persistence after future driver or monitor changes is not guaranteed. The diagnostic's separate game VRR findings are not changed by this tweak.

The tweak is enabled by default in the current development build.

---

## PresentMon runtime

ClawHUD uses **PresentMon API2** for FPS on both profiles and CPU/GPU telemetry on MSI Claw. Desktop hardware telemetry comes from LibreHardwareMonitor.

A compatible PresentMon API2 shared-service runtime is required. ClawHUD checks for it at startup and:

- reuses an already installed compatible runtime when its version is the same or newer than the bundled one, or
- installs the bundled compatible PresentMon runtime automatically when it is missing, incompatible, or older than the bundled version.

Windows may display a **UAC prompt** when the PresentMon runtime needs to be installed. Only the runtime installer is elevated; ClawHUD itself continues to run as a normal non-elevated application.

The bundled runtime contains the PresentMon shared service and matching API2 middleware used by ClawHUD. Version and licensing information is documented in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

ClawHUD installs the PresentMon shared-service runtime as a **machine-level shared prerequisite**. Removing ClawHUD does **not** automatically remove that shared runtime, because other software on the machine may use the same compatible installation. ClawHUD uninstall removes the ClawHUD application files and the owned `ClawHUD` Task Scheduler startup task only.

---

## VRR / XeFG-friendly presentation

ClawHUD is intentionally an **external, non-injected HUD**.

The production HUD does not use:

- game DLL injection
- `Present` hooks
- DXGI hooks
- game swapchain interception
- process-memory modification
- frame-generation interception
- an injected frame limiter

The HUD uses the Windows Presentation API / DirectComposition production path with a premultiplied-alpha presentation surface and is built around retaining an independent-flip-capable presentation path.

Real-hardware validation has shown the production HUD retaining the observed Independent Flip presentation family in tested scenarios, including dynamic HUD updates. This remains an important regression requirement as development continues.

For the detailed validation history and limitations of what software-side evidence can prove, see [HUD Presentation / VRR Decision History](docs/HUD_PRESENTATION_VRR_DECISION_HISTORY.md).

---

## Current limitations

ClawHUD is still under active development.

Current limitations include:

- Only the supported hardware profiles listed above are accepted.
- Desktop support is initially limited to the reference configuration; other combinations and multi-GPU systems are not validated.
- Desktop sensor mapping has been checked against live Libre data; full desktop HUD visual, game-FPS, and suspend/resume validation remains pending.
- Game detection may fail with some games, launchers, or unusual foreground-window behavior.
- Individual telemetry values may be unavailable depending on the current hardware/driver state.
- PresentMon may not observe every driver-generated XeFG output frame in some Intel XeFG configurations.
- Hardware, driver, Windows, and game updates can affect presentation behavior, so VRR/XeFG compatibility continues to be regression-tested.

---

## Development

ClawHUD consists of a native **C++ runtime/HUD** and a **.NET 10 WPF Settings frontend**.

Build requirements:

- Windows 11
- MSVC / Visual Studio 2026
- Windows SDK
- .NET 10 SDK

MinGW is not supported.

Detailed implementation notes, research results, validation history, and work orders live under [`docs/`](docs/). The README intentionally focuses on the user-visible product rather than serving as the project's internal architecture specification.

Useful references:

- [HUD Presentation / VRR Decision History](docs/HUD_PRESENTATION_VRR_DECISION_HISTORY.md)
- [MSI EC Telemetry Reference](docs/MSI_EC_TELEMETRY_REFERENCE.md)
- [Game Detection Redesign](docs/GAME_DETECTION_REDESIGN_PR_PLAN_2026-08-31.md)
- [Third-party notices](THIRD-PARTY-NOTICES.md)

---

## License

ClawHUD is licensed under the **GNU General Public License v3.0**. See [LICENSE](LICENSE).

Third-party components retain their respective licenses. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
