<img width="1240" height="328" alt="image" src="https://github.com/user-attachments/assets/cd731a42-50d7-462b-82a4-db5cccdc47c3" />

[EN](https://github.com/NolikiVR/Hive.0/blob/main/README.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/README.md)

HIVE.0 **Haptic Integration Versatile Engine** is a free, partially open ecosystem that makes it easier to connect haptic peripherals to games
>This project does not present itself as yet another intermediary layer or piece of superfluous software, rather, it leverages existing protocols **enhancing and improving them** in terms of usability and ease of connection—by bringing them all together into a single application

At the moment there are two types of DIY devices: a small haptic point, the "bee" (technical name **[ITA](https://github.com/NolikiVR/Hive.0/tree/main/ITA)**), and control of large motors \ linear actuators, the "dog-bee" (technical name **[LTA](https://github.com/NolikiVR/Hive.0/tree/main/LTA)**), as well as support for hundreds of BLE devices via the buttplug protocol and Solace Pro via Lovense Remote as a separate device type (callsign "HORNet")

## Disclaimer regarding the devaluation of labor
> This project was designed and built independently from scratch over more than a year with my own money: hardware purchases, power and latency tests, architecture design, protocol reverse engineering, video shooting and editing, building the setup configurator, UX analytics, lore, documentation, running social media and a ton of other things the average user has no idea about. I am offering not just `yet another program`, but a ready-made architecture on top of which you can develop new devices, create commercial offers and use practically all existing haptic devices. Neural networks were used in this project, but they were used as a tool to speed up writing routine code, creating detailed descriptions, running through huge amounts of logs to understand the core of problems and reviewing the code review. We live in an era when this has to be explained, bruh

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
9. [Own server](#own-buttplug-server-api-for-games)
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
| ["bee"](https://github.com/NolikiVR/Hive.0/tree/main/ITA) / ["dog-bee"](https://github.com/NolikiVR/Hive.0/tree/main/LTA) | direct BLE broadcast via USB dongle |
| BLE devices [full list](https://iostindex.com) | Buttplug protocol |
| Solace Pro | local HTTP API of the Lovense Remote app |

There are also several signal sources: VRChat sends data over OSC, and games broadcast over the Buttplug protocol

HIVE sits in the middle and brings everything into one place:

- receives **OSC from VRChat** (touch zones)
- receives **commands from games by emulating the Buttplug protocol** through its own built-in server
- distributes the signal to all connected devices at once, applying its own rules and settings policy for each: strength, dead zone, stroke limit, etc.

The concept of this project is **one program, one set of settings, any devices**
- A demonstration of the device lineup is on [YouTube](https://www.youtube.com/watch?v=jKqfowoxnH0)
- You can check prices and put together a setup in the [configurator](https://hive.noliki-lab.ru)

## Features

- **Everything in one.** bees, dog-bees and other BLE and not only devices in one place for convenient control
- **Easy VRChat binding.** just press a button and pick an area, takes 10 seconds and no need to modify your avatar
- **Flexible settings.** For each device you can configure zones, dead zones and motor strength
- **Smooth Solace Pro movement.** A huge amount of work went into making it run properly, smoothly and pleasantly, the way you'd expect. The problems and solutions are described in /LETTER
- **Battery lifetime test.** Contains tests for checking the runtime of your own bee and dog-bee builds
- **Event log.** Convenient logs for digging into problems in detail
- **Intiface engine under the hood.** Sits next to the program and runs in the background if needed, no need to keep separate windows open

## How it all works

```
                      ┌────────────────────────────────────────────┐
 VRChat OSC :9001 --->│                                            │---> USB dongle ---> "bees" and "dog-bees"
                      │                  HIVE.0                    │
 game Buttplug ------>│   (zones · strength · dead zone · limits)  │---> Intiface engine ws://…:12346 ---> BLE devices
 ws://…:12345         │                                            │
                      │                                            │---> Lovense Remote (HTTP) ---> Solace Pro
                      └────────────────────────────────────────────┘
```

- **OSC** - UDP, default port **9001**. Zone name is the binding zone name, value is a numeric argument. Zones with the words `voice` or `tracking` in the name are ignored during search. If no data arrives for 10 seconds, the OSC indicator goes out
- **Dongle** - serial port, 115200 baud. The program finds the dongle itself: sends `PING_TRANSMITTER` and waits for `PONG_TRANSMITTER_OK`
- **Intiface** - the program connects to the console engine over WebSocket (`ws://127.0.0.1:12346`), starting it itself if needed
- **Solace Pro** - via the local HTTP API of Lovense Remote (position command 0–100 or PatternV2 array)
- **API for games** - own Buttplug server on port **12345** replacing Intiface, protocols v3 and v4

## Installation and launch

### Windows

1. Download the exe file from the [releases page](https://github.com/NolikiVR/Hive.0/releases)
2. Run the program. Settings and other cache are created on first launch and are stored in %LOCALAPPDATA%\HIVE

### What you need

- **[ITA](https://github.com/NolikiVR/Hive.0/tree/main/ITA) / [LTA](https://github.com/NolikiVR/Hive.0/tree/main/LTA) devices** - a USB dongle connected to the computer
- **Bluetooth devices** - a Bluetooth adapter
- **Solace Pro** - the Lovense Remote app (PC\phone\headset) with game mode enabled. The device address like `https://192-168-01-01.lovense.club:30010` is taken from the settings of that mode. A direct connection requires a Bluetooth adapter

### Connecting the Buttplug engine

Put **`intiface-engine`** next to the program (in the root or in the `engine` / `IntifaceCentral` folder). This is the console version of the interface, the program will start it in the background itself and close it on exit. Download links are in the program's "Settings" window

If there is no engine nearby, the program works without BLE devices. Alternatively, you can connect to Intiface, but set the port to `12346`

## Quick start

1. Run the program
2. To connect VRChat, enable OSC in it (`Action Menu -> Options -> OSC -> Enabled`). When data arrives, the OSC indicator lights up
3. Insert the dongle - the "Dongle" indicator lights up, a successful connection message appears in the log. Devices (ITA\LTA) appear in the table on their own
4. For each device you need to set a **zone** for binding, enter the zone name manually or pick it from the selection menu (magnifying glass icon)
5. If you need BLE devices - make sure the Buttplug engine is downloaded, enabled in settings and the "Intiface" indicator is lit, then add a device via "+ BLE"
6. If you need to work with games via Buttplug - enable the API in the program settings (see [API section](#own-buttplug-server-api-for-games))

[Video guide](https://www.youtube.com/shorts/ADX7sZDj5ik) on connecting a device to the server and VRChat

## Interface
(Applicable to version 3.8b; subject to change in the future)

<img width="1180" height="688" alt="interface" src="https://github.com/user-attachments/assets/3558c510-24b8-42ba-8a99-b41226e303f0" />

**Left panel** - logo, name, community link, status indicators and event log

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

- **Compact** - only logo and device table. **To view the device name and battery charge, hover and hold the cursor on the device row**
- **Advanced** - full interface with log table and extended data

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
- **"Save report"** - saves a dump to `HIVE-report.txt` for support (see [below](#settings-file-and-support-report)).

## Device types and settings

### [ITA](https://github.com/NolikiVR/Hive.0/tree/main/ITA) / [LTA](https://github.com/NolikiVR/Hive.0/tree/main/LTA) devices (via dongle)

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

When connected through Intiface the functionality was extremely limited, so the connection method was changed and it connects as a positioning device, so the settings are different

| Setting | Action |
|---|---|
| Address (URL) | Lovense Remote address on the local network |
| Direct Bluetooth connection | Uses a direct connection to the device with no middlemen |
| Stroke limit (from/to, 0–100 %) | Within what limits the rod moves |
| Inversion | Reverses direction: off by default and zero at the bottom, when on zero at the top |
| Delay buffer, ms (0–3000, default 200) | A constant delay setting to speed up movement relative to the game. Needed so the command queue on the device keeps up with game commands: more is smoother but later. Not used for OSC |
| Full stroke time 0 to 100, ms (40–1000) | Physical speed of the rod. Strokes faster than this limit are stretched (empirically default 310) |

A detailed description of the API protocol will be provided later. The operating principle is described in detail in /LETTER

**Link diagnostics.** If the API log is enabled, once every 3 seconds a line like `[API] Solace in 3 s: sent N (X/s), response A/B ms (average/max)` is written to the log. A large response (over 150) means Lovense Remote is the latency bottleneck (>150 response from server, device motor delay and artificial delay between commands will already be >500, which is already noticeable)

## Battery test

<img width="526" height="300" alt="image" src="https://github.com/user-attachments/assets/70c34994-0433-4cd5-ae6a-2ef07a9f6e9e" />

For [ITA](https://github.com/NolikiVR/Hive.0/tree/main/ITA) / [LTA](https://github.com/NolikiVR/Hive.0/tree/main/LTA) devices, the device settings have a **"Battery test…"** button. It opens a separate window where you can test a device setup for runtime in active mode

While vibration is running, the device cannot respond, so once every 20 seconds the program pauses:

1. stops repeating power commands for 1 second
2. sends a single command and waits up to 3 seconds for a response
3. on response resumes vibration, on absence repeats the question

If there is no response to 3 questions in a row, the battery is considered dead. Runtime is counted until the last device response. The window shows runtime, charge at start and current\final. The test stops when the device disconnects, the dongle is lost, the device is deleted, or the window is closed

> The test is only available for DIY [ITA](https://github.com/NolikiVR/Hive.0/tree/main/ITA)/[LTA](https://github.com/NolikiVR/Hive.0/tree/main/LTA) devices. The pauses slightly reduce load, giving the battery a rest, which insignificantly affects duration but emulates a more realistic check without going into over-discharge

## Own Buttplug server (API for games)

### What it is

HIVE contains a built-in analogue of the [Buttplug](https://buttplug.io) protocol WebSocket server (versions 3 and 4). By default it listens on `ws://127.0.0.1:12345` (all games and mods connect there by default)

For a game it looks like a normal Intiface frontend. In the device list it sees your devices, Solace Pro and BLE as standard toys. [ITA](https://github.com/NolikiVR/Hive.0/tree/main/ITA)\[LTA](https://github.com/NolikiVR/Hive.0/tree/main/LTA) are named "Bee"

### What it replaces and why

**1. Replaces Intiface Central as the game connection point**
Only needed for convenience as an all-in-one interface, to avoid switching between different frontends to connect to different games. HIVE itself is a client, which allows it to independently process commands from any sources, apply user settings and route devices along the right control branches

**2. Opens up devices to games that Intiface doesn't have.**
[ITA](https://github.com/NolikiVR/Hive.0/tree/main/ITA) / [LTA](https://github.com/NolikiVR/Hive.0/tree/main/LTA) devices talk over their own radio protocol through the dongle, which, in perspective, allows creating **any haptic devices** (the protocol will appear later) and Solace Pro - via Lovense Remote and direct connections. For a game they appear as normal Buttplug devices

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

**If you have Intiface Central running.** Its own server occupies port 12345 by default, and our server needs that port too. There are three ways:

- let the program launch the engine (autostart is enabled by default) and don't start Intiface Central manually, then nothing needs to be changed in settings
- or start Intiface Central but manually move its server to port `12346`: the program connects to it at the address from settings
- or leave Intiface Central on port 12345 but disable the Hive API in settings to avoid port conflicts. **With this option all game commands go directly to Intiface Central with all the consequences**

### Debugging

Enable "Log game (API) traffic" - a detailed log will be output:

```
[API] <- {…}     game request
[API] -> {…}     program response
```

The log is limited to 25 lines per second (so as not to slow down traffic), the rest are counted and summarized in one line "debug lines skipped"

## Running on Linux

**The Linux version will come later, this text is for reference only and was written by a neural network, the information is not verified**

Linux support is planned, what you need to know before running:

1. **Intiface engine.** You need a Linux build of the console `intiface-engine`. Put it in the `engine` folder next to the program. If the file has no execute permission, the program will set it itself. Intiface Central on Linux does not hide its window, so use only the console engine for background work
2. **Bluetooth.** You need a working BlueZ (`bluetoothd`) and user permissions for Bluetooth
3. **Dongle.** The user must be in the `dialout` group (on some distributions `uucp`): `sudo usermod -aG dialout $USER`, then log back in. Without this the dongle is not found, but the program will show a hint in the log
4. **Config.** If the program folder is not writable (for example `/usr/bin` or AppImage), the config, engine log and report are saved to `~/.config/HIVE` (or `$XDG_CONFIG_HOME/HIVE`). If the folder is writable, the program works in standalone mode, like on Windows
5. **Qt.** The graphical shell needs system Qt libraries (for example `libxcb-cursor0`). If the window does not open, install them and check the console message
6. **Build.** it is not yet known how to build and with what

## Settings file and support report

Settings and cache are stored in %LOCALAPPDATA%\HIVE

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

**Support report.** The "Save report" button in the "About" window creates `HIVE-report.txt` next to the config: version, system, settings (without Intiface address and Solace addresses), program log and the end of the engine log. It can be sent to the author when debugging problems on request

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

- [ITA](https://github.com/NolikiVR/Hive.0/tree/main/ITA) \ [LTA](https://github.com/NolikiVR/Hive.0/tree/main/LTA) devices control only one motor. Multi-motor control will be implemented later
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
- Device firmware configurator: <https://hive.noliki-lab.ru>

**License:** [License](https://github.com/NolikiVR/Hive.0/blob/main/LICENSE)

---

*Documentation is being changed\expanded*
Made by Noliki with love <3. If you've read this far, I say hi to you
