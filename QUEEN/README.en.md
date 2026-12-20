# QUEEN - `Quick Unified Emitter for External Nodes`

[EN](https://github.com/NolikiVR/Hive.0/blob/main/QUEEN/README.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/QUEEN/README.md)

Compact USB-BLE transmitter with open-source firmware built on the **NimBLE (`<NimBLEDevice.h>`)** stack, acting as the radio bridge between the **HIVE.0** server and all tactile nodes in the project: **Bee (`ITA-XXXXXX`)** and **Dog-Bee (`LTA-XXXXXX`)**.

The dongle connects to a PC over a standard USB-COM port (`115200 baud`), listens for `DISCOVERY` broadcast beacons over the air, and transmits commands via BLE advertising without standard Windows Bluetooth pairing.

---

## Table of Contents

- [What It Is and Why You Need It](#what-it-is-and-why-you-need-it)
- [How Simple It Is](#how-simple-it-is)
- [Hardware Versatility](#hardware-versatility)
  - [Supported Boards](#supported-boards)
- [How the Firmware Works](#how-the-firmware-works)
  - [Packet Queue and DISCOVERY Deduplication](#packet-queue-and-discovery-deduplication)
  - [Serial Command Reference](#serial-command-reference)
  - [BLE Protocol Reference](#ble-protocol-reference)
- [Flashing the Board](#flashing-the-board)
  - [PlatformIO (VS Code)](#platformio-vs-code)
- [Connecting to the HIVE.0 Server](#connecting-to-the-hive0-server)
- [Safety and Limitations](#safety-and-limitations)

---

## What It Is and Why You Need It

**QUEEN** is a dedicated USB dongle that completely handles BLE communication between your PC and **HIVE.0** devices.

Unlike a laptop's built-in Bluetooth or a standard Windows USB Bluetooth adapter, it:

- **requires no OS pairing (pairing-free)** — no PIN codes, Bluetooth device lists, or drops after Windows wakes from sleep;
- **supports dozens of devices simultaneously** — a single 20-byte `MULTI` packet controls a group of up to **128 devices** at once (up to **255** across two blocks);
- **tolerates unplugging/reconnecting** — if you unplug and plug the dongle back in, `ITA` and `LTA` nodes keep receiving broadcast packets without needing a reboot;
- **operates with minimal latency** — each packet broadcasts at a `20 ms` interval and is held on air for `30 ms` via a built-in queue so commands do not overwrite each other.

---

## How Simple It Is

1. On startup, the dongle opens `Serial` at **`115200 baud`** and begins passive BLE scanning.
2. The `HIVE.0` server scans COM ports and sends **`PING_TRANSMITTER`**.
3. The dongle replies **`PONG_TRANSMITTER_OK`**, letting the server immediately identify it as the `HIVE.0` transmitter rather than a random USB device.
4. Any discovered `ITA-XXXXXX` and `LTA-XXXXXX` beacons are forwarded to the server in the format **`DISCOVERY:<GUID>:<battery>`**.
5. Commands from the server (`ACK`, `ASSIGN`, `MULTI`, or the legacy `GUID PWR` format) are queued and broadcast in turn inside `Manufacturer Specific Data` with the **`0xFF 0xFF`** prefix.

---

## Hardware Versatility

### Supported Boards

The firmware uses **`NimBLE-Arduino`** and runs on **any BLE-capable ESP32 board**. No soldering is required — just plug the board into a PC USB port:

| Chip Family / Board | Approximate Price (USD) | Notes for the `QUEEN` Dongle |
| --- | --- | --- |
| **ESP32-C3 Super Mini** | **\$2.50 – \$6.90** *(bulk/retail)* | Compact and inexpensive; enable `USB CDC On Boot` when building for native USB. |
| **ESP32** *(DevKit / WROOM / WROVER)* | **\$2.00 – \$10.20** | Most hassle-free option: dedicated USB-UART chip, stable COM port, strong antenna. |
| **ESP32-S3** *(Zero / XIAO / DevKit)* | **\$2.85 – \$13.24** | Powerful with native USB; great choice if you already have one on hand. |
| **ESP32-C6** *(XIAO / DevKit)* | **\$4.90 – \$6.20** | Modern RISC-V with a solid radio module, works with NimBLE. |
| **ESP32-H2** | **~\$4.00 – \$7.00** | No Wi-Fi — minimal interference in the 2.4 GHz band. |

> **ESP32 chips that do NOT work:** **ESP32-S2** (no Bluetooth/BLE) and **ESP32-P4** (no built-in radio module).
>
> **About nRF52840:** `nRF52840` boards (such as XIAO nRF52840) **will not compile this firmware directly**, because the code relies on the ESP32 `NimBLEDevice` library.

---

## How the Firmware Works

### Packet Queue and DISCOVERY Deduplication

- **Transmit queue (`Q_SIZE = 32`):** incoming commands are buffered in a 32-slot queue of 20-byte packets. Each packet stays on air for **`PKT_HOLD_MS = 30 ms`** before the next one replaces it, preventing dropped commands during bursts.
- **Quiet air guard (`TX_GUARD_MS = 300 ms`):** if the queue stays empty for longer than 300 ms, the dongle stops advertising so it does not clutter the airwaves.
- **Multi-slot deduplication (`DEDUP_SLOTS = 8`):** a cache tracks the last 8 distinct `GUID`s for **`500 ms`** so simultaneously powered-on nodes do not override each other.
- **Serial ring buffer (`D_SIZE = 8`):** `DISCOVERY` lines are pushed into a ring buffer inside the BLE callback and printed to `Serial` exclusively from `loop()`, preventing garbled characters.

### Serial Command Reference

Port speed: **`115200 baud`**, line ending: **`\n`**.

| Direction | Line Format | Description |
| --- | --- | --- |
| PC → Dongle | `PING_TRANSMITTER` | Checks whether the COM port belongs to the `HIVE.0` dongle |
| Dongle → PC | `PONG_TRANSMITTER_OK` | Ping response |
| Dongle → PC | `DISCOVERY:<GUID>:<battery>` | Beacon received from a Bee (`ITA-XXXXXX`) or Dog-Bee (`LTA-XXXXXX`) |
| PC → Dongle | `ACK:<GUID>` | Send pairing acknowledgment packet (`type = 1`) |
| PC → Dongle | `ASSIGN:<GUID>:<id>` | Assign short ID `id` (`1..255`, `type = 3`) |
| PC → Dongle | `MULTI:<id1,id2,...>:<power>` | Group command (`id`: `1..255`, `power`: `0..255`, `type = 4`) |
| PC → Dongle | `<GUID> <power>` | Legacy direct format (`power`: `0..255`, `type = 2`, used by the "Test" button) |

### BLE Protocol Reference

All packets are sent inside `Manufacturer Specific Data` with the company prefix **`0xFF 0xFF`**. Every structure is strictly **20 bytes**.

| Packet Type | Code | Structure | Purpose |
| --- | --- | --- | --- |
| `PACKET_DISCOVERY` | `0` | `struct_message` | Tracker beacon (`ITA`/`LTA`): `guid` and `batteryPercent` (`0..100`) |
| `PACKET_PAIR_ACK` | `1` | `struct_message` | Pairing acknowledgment from the dongle |
| `PACKET_COMMAND` | `2` | `struct_message` | Direct `power` command (`0..255`) by `guid` |
| `PACKET_ASSIGN_ID` | `3` | `struct_message` | Assigns short ID `myId` (`1..255`) in the `power` field |
| `PACKET_MULTI` | `4` | `multi_message` | Group command: shared `power`, block (`0`: ID 1–128, `1`: ID 129–255), and 16-byte bitmask |

---

## Flashing the Board

### PlatformIO (VS Code)

1. Create a project for your board (e.g., `esp32dev`, `lolin_c3_mini`, or `esp32-s3-devkitc-1`) with `framework = arduino`.
2. Add the dependency to `platformio.ini`:
   ```ini
   lib_deps =
       h2zero/NimBLE-Arduino
   ```
   *(For native-USB boards like ESP32-C3 Super Mini, also add `-D ARDUINO_USB_MODE=1` and `-D ARDUINO_USB_CDC_ON_BOOT=1`.)*
3. Copy the contents of `tx_main.cpp` into `src/main.cpp`.
4. Build and upload (**checkmark first, then arrow on the bottom toolbar**).

---

## Connecting to the HIVE.0 Server

1. Plug the flashed dongle into a PC USB port.
2. Start the `HIVE.0` server (`main.py`).
3. The server automatically finds the right COM port via `PING_TRANSMITTER` -> `PONG_TRANSMITTER_OK`. The log shows a line like:
   ```text
   Донгл подсоединен: COM3
   ```
4. Power on a Bee (`ITA`) or Dog-Bee (`LTA`) - the device will appear immediately in the server UI.

---

## Safety and Limitations

- **One dongle per server instance:** two running server instances cannot share the same COM port at the same time.
- **USB cable:** use a proper data cable (not charge-only), otherwise no COM port will appear.
- **Range and interference:** near busy Wi-Fi routers, avoid hiding the dongle behind a metal PC case — a short USB extension cable placed on your desk helps a lot.
- **Do NOT use `ESP32-S2` or `ESP32-P4`:** neither chip includes a BLE radio.
- **`NimBLE-Arduino` version compatibility:** the firmware targets the `NimBLE-Arduino 1.x` API (`NimBLEAdvertisedDeviceCallbacks`). If PlatformIO pulls `2.x`, pin `h2zero/NimBLE-Arduino@^1.4.2`.
