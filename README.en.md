<img width="1240" height="328" alt="image" src="https://github.com/user-attachments/assets/cd731a42-50d7-462b-82a4-db5cccdc47c3" />

[EN](https://github.com/NolikiVR/Hive.0/blob/main/README.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/README.md)

HIVE.0 **Haptic Integration Versatile Engine** - a server program that turns data from games into tactile sensations on a wide variety of devices: DIY haptic "bees" (technical name **ITA**), linear actuators "dog-bee" (technical name **LTA**), BLE devices via the buttplug protocol and Solace Pro via Lovense Remote (callsign "HORNet")

Author: ОЭЛ "Нолики ВР" · [GitHub](https://github.com/NolikiVR/Hive.0) · [Telegram](https://t.me/noliki_vr) · [Site](https://noliki-lab.ru)

---

## Contents

1. [What this is and why](#what-this-is-and-why)
2. [Features](#features)
3. [How it all works](#how-it-all-works)
4. [Installation and launch](#installation-and-launch)
5. [Quick start](#quick-start)
6. [Interface](#interface)
7. [Device types and settings](#device-types-and-settings)
8. [Battery test](#battery-test)
9. [Own Buttplug server (API for games)](#own-buttplug-server-api-for-games)
10. [Running on Linux](#running-on-linux)
11. [Settings file and support report](#settings-file-and-support-report)
12. [Diagnostics and FAQ](#diagnostics-and-faq)
13. [Known limitations](#known-limitations)
14. [Links and license](#links-and-license)

---

## What this is and why

Imagine a scenario: you’re playing a game—let’s say, *Forza*. You’ve got a steering wheel and pedals, you’re sitting in a chair, and you’re already feeling a bit more immersed simply because you’ve ditched the keyboard. Well, out there on the internet, [there’s a mod for *Forza*](https://awesome.buttplug.io/projects/forza-buttplug-controller) that was originally designed to provide haptic feedback to your, uh, "private areas." You might ask, "What kind of nonsense is this? Why would I ever need that?" And here’s my answer:
> You can build yourself a full-blown 3D motion simulator without having to worry about the backend—you just focus on the assembly!
Just grab a couple of servo motors, attach them to your chair, and suddenly, when you’re driving over gravel in *Forza*, you can actually feel it with your own body. Isn’t that cool? Especially considering that the servos and a control board will only cost you a tiny amount of money!

The project is also highly scalable; you could use these little motors to create anything from a full haptic vest to vibrating "ears," or even a rig that runs indefinitely on a 10,000+ mAh power bank. Basically, the only limit is your own imagination.

Each device type has its own control method:

| Device | Control method |
|---|---|
| "bee" / "dog-bee" | direct BLE broadcast via USB dongle |
| BLE devices [full list](https://iostindex.com) | Buttplug protocol |
| Solace Pro | local HTTP API of the Lovense Remote app |

There are also several signal sources: VRChat sends data over OSC, and many games can only speak the Buttplug protocol

HIVE sits in the middle and brings everything into one window:

- receives **OSC from VRChat** (touch zones, PhysBones, contact receivers)
- receives **commands from games via the Buttplug protocol** through its own built-in server
- distributes the signal to all connected devices at once, applying its own rules and settings policy for each: strength, dead zone, stroke limit, etc.

**One program, one set of settings, any devices**
Demonstration on [YouTube](https://www.youtube.com/watch?v=jKqfowoxnH0) 

## Features

- **Everything in one window.** DIY devices, BLE-supported devices and Solace Pro are visible in one table, each device has its own settings, zones and strength
- **Zone binding.** Each device listens to its own OSC zone (and you can assign several zones to one device). Zones are found automatically: just touch the right spot in the game and the program will offer it
- **Flexible response tuning.** Strength, dead zone (lower and upper threshold), vibration tests right from the settings window
- **Unified server for games.** Games see your devices, Solace and BLE devices as Buttplug-protocol devices, without the Intiface Central frontend as a middleman
- **Solving the "one client" problem.** Usually only one program can connect to Intiface. HIVE takes that place itself and pretends to be Intiface for games, so a game and VRChat control your devices at the same time without disconnecting anything. This is only for convenience, so you don't have to turn programs on and off when switching from game to game
- **Smooth Solace Pro movement.** Control is built not through the Buttplug protocol but through the official app using the PatternV2 protocol, generated from the time passed by the game. If the game demands faster than the mechanism can go, extra movements are merged while preserving full amplitude
- **Battery lifetime test.** Used to check the runtime of a setup of DIY bees and dog-bees
- **Customizable interface.** Compact and advanced modes, light and dark themes
- **Event log.** Detailed operation log and API for debugging
- **Intiface engine starts automatically** and runs in the background: no separate Intiface frontend window needed
- **Update check and support report** in the "About" window
- **Windows, Linux** (see [separate section](#running-on-linux))

## How it all works

```
                      ┌────────────────────────────────────────────┐
 VRChat OSC :9001 --->│                                            │---> USB dongle ---> "bees" и "dog-bees"
                      │                  HIVE.0                    │
 game Buttplug ------>│    (зоны · сила · слепая зона · лимиты)    │---> Intiface engine ws://…:12346 ---> BLE device
 ws://…:12345         │                                            │
                      │                                            │---> Lovense Remote (HTTP) ---> Solace Pro
                      └────────────────────────────────────────────┘
```

- **OSC** - UDP, default port **9001**. Zone name is the binding zone name, value is a numeric argument. Zones with the words `voice` or `tracking` in the name are ignored during search. If no data arrives for 10 seconds, the OSC indicator goes out
- **Dongle** - serial port, 115200 baud. The program finds the dongle itself: sends `PING_TRANSMITTER` and waits for `PONG_TRANSMITTER_OK`
- **Intiface** - the program connects to the engine over WebSocket (`ws://127.0.0.1:12346`) and starts it itself if needed.
- **Solace Pro** - via the local HTTP API of Lovense Remote (position command 0–100 or PatternV2 array)
- **API for games** - own Buttplug server on port **12345** replacing Intiface, protocols v3 and v4

## Installation and launch

### Windows

1. Download the executable of the latest version from the releases page and unpack it into any folder you have write access to
2. Run the program. Settings are saved to `ita_config.json` next to the program

### What you need depending on your devices

- **ITA/LTA devices** - a USB dongle connected to the computer (list of boards will be given later)
- **Bluetooth devices** - the Buttplug engine (see below)
- **Solace Pro** - the Lovense Remote app (PC\phone\headset) with local API / game mode enabled. The device address like `https://192-168-01-01.lovense.club:30010` is taken from the settings of that mode

### Buttplug engine (for BLE devices)

Put **`intiface-engine`** next to the program (in the root or in the `engine` / `IntifaceCentral` folder). This is the console version without a window, the program will start it in the background itself and close it on exit. Download links are in the "Settings" window under "Launch Intiface at startup":

- [intiface-engine](https://github.com/intiface/intiface-engine/releases) - **recommended**: works without a window;
- [Intiface Central](https://github.com/intiface/intiface-central/releases) - fallback option. This is a windowed frontend app: the program will launch it and hide the window (Windows). It must have server autostart and port `12346` enabled. Use only for some checks or for a sense of control

If neither is nearby, the program works without BLE devices, or connects to an Intiface you started yourself on port `12346`

## Quick start

1. Run the program. In the left panel there are three indicators: **OSC**, **Dongle**, **Intiface**
2. To connect VRChat, enable OSC in it (`Action Menu -> Options -> OSC -> Enabled`). When data arrives, the OSC indicator lights up
3. Insert the dongle - the "Dongle" indicator lights up, a successful connection message appears in the log. Devices (ITA\LTA) appear in the table as they are discovered by the transmitter
4. For each device you need to set a **zone** for binding, enter the zone name manually or pick from the real-time values submenu (magnifying glass icon). Adjust strength and dead zones in the settings (gear icon)
5. If you need BLE devices - make sure the Buttplug engine is downloaded, enabled in settings and the "Intiface" indicator is lit, then add a device via "+ BLE"
6. If you need to work with games via Buttplug - enable the API in the program settings (see [API section](#own-buttplug-server-api-for-games))

## Interface (Applicable to version 3.8b; subject to change in the future)

<img width="1180" height="688" alt="interface" src="https://github.com/user-attachments/assets/3558c510-24b8-42ba-8a99-b41226e303f0" />

**Left panel** — logo, name, community link, status indicators and event log

| Indicator | Meaning |
|---|---|
| OSC | Data stream from VRChat is flowing |
| Dongle | Dongle found and connected |
| Intiface | Buttplug engine is running |

**Right panel** - device table. Each row: GUID, trigger zone, strength, battery charge (if the device reports it), settings button and **use toggle**. If there are no devices yet, a hint is shown

**Top row of the right panel** - red **"Stop everything"** button, **"+ BLE"** button and **"+ Solace Pro"** button

> **Stop everything:** after confirmation turns off all devices and clears the use toggle. Devices must be turned back on manually

**Bottom panel** - "Advanced mode" toggle, "Settings" and "About" buttons.

**Window modes**

- **Compact** - only logo and device table. Minimum window size 450×620. **To view the device name and battery charge, hover and hold the cursor on the device row**
- **Advanced** - full interface with log table and extended data. Minimum size 1120×620.

**Program settings**

<img width="498" height="684" alt="image" src="https://github.com/user-attachments/assets/d12e1644-8562-4313-8439-32141dd72d11" />

| Parameter | Description |
|---|---|
| Theme | Light (default) or dark |
| Launch Intiface at startup | Autostart of the Buttplug engine. Under it are download links (enabled by default)|
| Hive API | Enable/disable the server for games and choose the port (default 12345) |
| Log game (API) traffic | Detailed log of game traffic (disabled by default) |
| Device heartbeat interval, sec | How often to poll device state (default 10 s) |

**About**

<img width="438" height="354" alt="image" src="https://github.com/user-attachments/assets/cd3e2162-361f-4a4b-95b0-2d8079a820a3" />

- links to the project, community, support
- **"Check for updates"** - compares the version with the latest GitHub release and shows a download link if a newer one exists
- **"Save report"** - saves a dump to `ulei-report.txt` for support (see [below](#settings-file-and-support-report)).

## Device types and settings

### ITA / LTA devices (via dongle)

<img width="649" height="302" alt="image" src="https://github.com/user-attachments/assets/b78ec5fc-1d4c-4af2-8a3c-9e69fccd30d2" />

Device ID format `ITA-XXXXXX`. The program assigns each a short address (`ASSIGN`) and then sends commands: group (`MULTI`, several addresses with the same transmitted power) or single

| Setting | What it does |
|---|---|
| Zone | Which OSC zone the device listens to |
| Strength | Maximum power (default 70 %) |
| Dead zone (lower / upper) | OSC values below the lower bound give 0%, above the upper give 100%, in between they are stretched linearly (default 0.4 … 1.0) |
| Test | Short vibration to check |
| Battery test | See [separate section](#battery-test) |
| Delete | Remove the device (requires confirmation) |

### BLE devices (via Buttplug)

<img width="648" height="508" alt="image" src="https://github.com/user-attachments/assets/4069a527-c0bb-4b4a-a6d1-a471bbe7f843" />

Connected through the Buttplug engine and configured the same way: zone, strength, dead zone. The program remembers the device "fingerprint": how many motors it has, what output types, number of steps and whether it has a battery. It also uses it to describe the device to games

### Solace Pro

<img width="650" height="592" alt="image" src="https://github.com/user-attachments/assets/598262cd-d375-48c4-97fe-da47b5f399ca" />

In BLE mode functionality was extremely limited, so the connection method was changed and it connects as a positioning device, so the settings are different

| Setting | Action |
|---|---|
| Address (URL) | Lovense Remote address on the local network |
| Stroke limit (from/to, 0–100 %) | Within what limits the rod moves |
| Inversion | Reverses direction: off by default and zero at the bottom, when on zero at the top |
| Delay buffer, ms (0–3000, default 200) | A constant delay setting to speed up movement relative to the game. Needed so the command queue on the device keeps up with game commands: more is smoother but later. Not used for OSC |
| Full stroke time 0 to 100, ms (40–1000) | Physical speed of the rod. Strokes faster than this limit are stretched (empirically default 310) |

A detailed description of the API protocol will be provided later. The operating principle is described in detail in /LETTER

**Link diagnostics.** If the API log is enabled, once every 3 seconds a line like `[API] Solace in 3 s: sent N (X/s), response A/B ms (average/max)` is written to the log. A large response (over 150) means Lovense Remote is the latency bottleneck (>150 response from server, device motor delay and artificial delay between commands will already be >500, which is already noticeable)

## Battery test

<img width="526" height="300" alt="image" src="https://github.com/user-attachments/assets/70c34994-0433-4cd5-ae6a-2ef07a9f6e9e" />

For ITA/LTA devices, the device settings (gear) have a **"Battery test…"** button. It opens a separate window where you can test a device setup for runtime in active mode

While vibration is running, the device cannot respond, so once every 20 seconds the program pauses:

1. stops repeating power commands for 1 second
2. sends a single command and waits up to 3 seconds for a response
3. on response resumes vibration, on absence repeats the question

If there is no response to 3 questions in a row, the battery is considered dead. Runtime is counted until the last device response. The window shows runtime, charge at start and current\final. The test stops when the device disconnects, the dongle is lost, the device is deleted, or the window is closed

> The test is only available for DIY ITA/LTA devices. The pauses slightly reduce load, giving the battery a rest, which insignificantly affects duration but emulates a more realistic check without going into over-discharge

## Own Buttplug server (API for games)

### What it is

HIVE contains a built-in analogue of the [Buttplug](https://buttplug.io) protocol WebSocket server (versions 3 and 4). By default it listens on `ws://127.0.0.1:12345` (all games and mods connect there by default)

For a game it looks like a normal Intiface frontend. In the device list it sees your devices, Solace Pro and BLE as standard toys. ITA\LTA are named "Bee"

### What it replaces and why

**1. Replaces Intiface Central as the game connection point**
Only needed for convenience as an all-in-one interface, to avoid switching between different frontends to connect to different games. HIVE itself is a client, which allows it to independently process commands from any sources, apply user settings and route devices along the right control branches

**2. Opens up devices to games that Intiface doesn't have.**
ITA/LTA devices talk over their own radio protocol through the dongle, which, in perspective, allows creating **any haptic devices** (the protocol will probably appear later) and Solace Pro - via Lovense Remote. For a game they appear as normal Buttplug devices

**3. Applies your rules to game commands.**
All game commands pass through the same settings as the OSC signal: strength, dead zone, stroke limit, conversion to Solace Pro patterns. A game cannot exceed the limit you set

### What exactly is emulated

The server responds **byte-for-byte the same as real Intiface**: compact JSON with ordered keys, server name `Intiface Server`, `MaxPingTime 0`. This matters: some games (for example those written in Godot with GSClient) silently refuse to work with a server whose response differs in any way from Intiface

- **Protocol versions** v3 and v4: the version is determined at handshake, responses are formed in it
- **Device description** is built from a "fingerprint" taken from real Intiface (number of motors, steps, battery), not from a set of manual rules for specific models. The game sees correct names, icons and motor counts, and I don't have to load the whole pool of supported devices with their settings
- **Device indices** - taken directly from Intiface since it accesses the same ones
- **Commands:** `ScalarCmd` (v3), `OutputCmd` (v4), `LinearCmd` and position commands (for Solace Pro), `StopDeviceCmd`, `StopAllDevices`
- **Battery:** `SensorReadCmd` (v3) and `InputCmd` (v4) return real charge
- **Scanning:** `StartScanning` responds `Ok` - devices are known in advance since they are connected in the background Intiface
- **Ping:** Intiface without ping timer responds `Error` with code 2 (`PingTimerNotRunning`). Currently responds `Ok` in test mode, probably doesn't affect anything
- The `Ok` response to a command goes to the game **immediately**, the program does not wait for the device to execute the command

### How to enable

1. Open the program **Settings**
2. Enable **Hive API**, change the port if needed (don't if you don't know why)
3. In the game specify the address `ws://127.0.0.1:12345` (in most games this is the default Intiface port, and nothing needs to be changed if Intiface Central is closed)

**If you have Intiface Central running.** Its own server occupies port 12345 by default, and our server needs that port too. There are two ways:

- let the program launch the engine (autostart is enabled by default) and don't start Intiface Central manually, then nothing needs to be changed in settings
- or start Intiface Central but manually move its server to port `12346`: the program connects to it at the address from settings
- or leave Intiface Central on port 12345 but disable the Hive API in settings to avoid port conflicts. **With this option all game commands go directly to Intiface Central with all the consequences**

### Debugging

Enable "Log game (API) traffic" - all game traffic goes to the log:

```
[API] <- {…}     запрос игры
[API] -> {…}     ответ программы
```


The log is limited to 25 lines per second (so as not to slow down traffic), the rest are counted and summarized in one line "debug lines skipped"

## Running on Linux

**The Linux version will come later, this text is for reference**

Linux support is planned, what you need to know before running:

1. **Intiface engine.** You need a Linux build of the console `intiface-engine`. Put it in the `engine` folder next to the program. If the file has no execute permission, the program will set it itself. Intiface Central on Linux does not hide its window, so use only the console engine for background work
2. **Bluetooth.** You need a working BlueZ (`bluetoothd`) and user permissions for Bluetooth
3. **Dongle.** The user must be in the `dialout` group (on some distributions `uucp`): `sudo usermod -aG dialout $USER`, then log back in. Without this the dongle is not found, but the program will show a hint in the log
4. **Config.** If the program folder is not writable (for example `/usr/bin` or AppImage), the config, engine log and report are saved to `~/.config/ITA` (or `$XDG_CONFIG_HOME/ITA`). If the folder is writable, the program works in standalone mode, like on Windows
5. **Qt.** The graphical shell needs system Qt libraries (for example `libxcb-cursor0`). If the window does not open, install them and check the console message
6. **Build.** it is not yet known how to build and with what

## Settings file and support report

Settings are stored in `config.json` next to the program. On Linux with an unwritable program folder — in `~/.config/ITA`.

Main keys:

| Key | Value |
|---|---|
| `theme` | `light` or `dark` |
| `advanced_mode` | Advanced mode enabled |
| `heartbeat_interval` | Poll interval, seconds (10) |
| `api_enabled` / `api_port` | Server for games (default port 12345) |
| `api_debug` | Detailed API log (disabled by default) |
| `engine_autostart` | Autostart of the Intiface engine |
| `intiface_url` | Engine address (`ws://127.0.0.1:12346`) |

For each device the following are stored: zone, strength, dead zone, toggle state, and for BLE devices also the fingerprint, for Solace Pro - URL, stroke limit, inversion, delay buffer and full stroke time

The file can be copied between computers. Delete it to reset settings

**Support report.** The "Save report" button in the "About" window creates `ulei-report.txt` next to the config: version, system, settings (without Intiface address and Solace addresses), program log and the end of the engine log. It can be sent to the author when debugging problems on request

## Diagnostics and FAQ

**OSC indicator does not light up.**
Check that OSC is enabled in VRChat and the port matches (9001). Make sure the port is not occupied by another app and that the firewall allows the program to receive UDP

**Dongle is not found.**
Check the cable and port driver. Close other programs that hold the same COM port. On Linux check membership in the `dialout` group

**Intiface indicator is not lit.**
Put `intiface-engine` next to the program or start Intiface manually on port `12346`. Details in `intiface-engine.log` (config folder) or in the program log

**Device does not respond.**
Make sure the toggle in the device row is on, that the zone is chosen correctly and that the dead zone is not too high. Use the "Test" button in the device row to check

**Game does not see devices or is silent.**
1. Enable "Log game (API) traffic" and check the log: is `RequestServerInfo` arriving, what does the program respond
2. Make sure the address and port in the game match the settings and that Intiface Central is not occupying port 12345
3. Devices must be enabled in the table, otherwise the game ignores them completely

**Solace Pro moves too sharply or jerkily.**
Adjust "Full stroke time" and "Delay buffer" in the device settings: more buffer is smoother. Enable the API log and check the line with Solace response statistics

**BLE device is not found.**
Make sure the "Intiface" indicator is lit and the device is on and not occupied by another app

## Known limitations

- ITA\LTA devices control only one motor. Multi-motor control will be implemented later
- Battery test is only available for DIY devices on the dongle
- When thinning fast Solace Pro strokes, extreme points alternate, but the program may shift the game's movement phase. Control may be revised in the future
- The main platform is Windows. On Linux and macOS the program is not tested but will be available later

## Links and license

- GitHub: <https://github.com/NolikiVR/Hive.0>
- Telegram channel: <https://t.me/noliki_vr>
- DIY forum: <https://t.me/noliki_diy>
- Boosty: <https://boosty.to/nolikivr>
- Patreon: <https://www.patreon.com/cw/noliki_vr>
- Donation Alerts: <https://dalink.to/noliki_vr>
- YouTube: <https://www.youtube.com/@NolikiVR>
  
**License:** [License](https://github.com/NolikiVR/Hive.0/blob/main/LICENSE)

---

*Documentation is being changed\expanded*
