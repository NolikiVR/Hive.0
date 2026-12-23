# Dog-Bee (Technical name: `LTA - Linear Tactile Actuator`)

[EN](https://github.com/NolikiVR/Hive.0/blob/main/LTA/README.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/LTA/README.md)

Wireless linear actuator controller with a high-power motor driver and open-source firmware, working with the **HIVE.0** server through a USB transmitter dongle.

The board connects over BLE automatically without manual OS pairing, broadcasts its unique ID (`LTA-XXXXXX`), and controls the speed and direction of a linear actuator from incoming power commands (`0..255`) using **two hardware PWM channels (`RPWM` / `LPWM`)**.

---

## Table of Contents

- [What It Is and Why You Need It](#what-it-is-and-why-you-need-it)
- [Simple Connection](#simple-connection)
- [Hardware Versatility](#hardware-versatility)
  - [Supported Boards with BLE and PWM](#supported-boards-with-ble-and-pwm)
  - [Motor Drivers (Reverse and PWM Required)](#motor-drivers-reverse-and-pwm-required)
  - [Compatible Linear Actuators and Power](#compatible-linear-actuators-and-power)
- [Assembly and Pinout](#assembly-and-pinout)
  - [HW-039 (BTS7960) Wiring Diagram](#hw-039-bts7960-wiring-diagram)
  - [PWM and Direction Logic (`motorSet`)](#pwm-and-direction-logic-motorset)
  - [LED Status Indicators](#led-status-indicators)
- [Flashing the Board](#flashing-the-board)
  - [PlatformIO (VS Code)](#platformio-vs-code)
- [Connecting to the HIVE.0 Server](#connecting-to-the-hive0-server)
- [BLE Protocol Reference](#ble-protocol-reference)
- [Safety and Limitations](#safety-and-limitations)

---

## What It Is and Why You Need It

**Dog-Bee** is a wireless tactile feedback node for large motors / linear actuators in **VR (VRChat / OSC)** and games.

Unlike the vibration-motor **Bee**, which only needs a single PWM channel and one MOSFET switch, a linear actuator requires:

- a **bidirectional H-bridge** (polarity reversal for forward and reverse movement);
- **two independent hardware PWM channels** (`RPWM` / `LPWM`) for smooth speed and force control without jerks or whining;
- **external high-power supply** (typically `12 V` or `24 V`), controlled from a `3.3 V` microcontroller;
- an **emergency stop timeout**, so the actuator doesn't drive into its mechanical end-stop if the connection drops.

---

## Simple Connection

The Dog-Bee firmware **does not use standard Windows Bluetooth pairing**:

1. On power-up, the board automatically generates a unique identifier **`LTA-XXXXXX`** from the last 3 bytes of its BLE MAC address.
2. Once per second, the board broadcasts a `PACKET_DISCOVERY` beacon (inside `Manufacturer Specific Data`) containing its `GUID` and current battery percentage.
3. The `HIVE.0` server detects the Dog-Bee via the USB dongle (`115200 baud`), confirms the link with `PACKET_PAIR_ACK`, and assigns a short ID (`1..255`) using `PACKET_ASSIGN_ID` (to save broadcast space), sending that ID to the device.
4. Control uses compact 20-byte packets (`PACKET_COMMAND` for a single board or `PACKET_MULTI` for a group at once).

Key highlights:
- No PIN codes, Bluetooth menus, or manual re-pairing after a reboot.
- If the link drops or the board restarts unexpectedly, **automatic re-handshaking** runs and reminds the device of its ID.
- **Unplugging/reconnecting the dongle does not affect** the connection to the Dog-Bee, since communication uses broadcast advertising.

---

## Hardware Versatility

### Supported Boards with BLE and PWM

The current `main.cpp` firmware is written for the **ESP32-C3 Super Mini** (`BLEDevice` / `LEDC` libraries, with automatic detection for Arduino-ESP32 `2.x` and `3.x`). Since a linear actuator **requires at least 2 independent hardware PWM channels (`RPWM` / `LPWM`) and 2 GPIO pins for `R_EN` / `L_EN`**, here is a comparison of current board families:

For large actuators, neither board size nor ultra-low power consumption is as critical as in ITA projects, so board choice comes down mostly to budget. 
Use the [configurator](https://hive.noliki-lab.ru) to select firmware and components

| Chip Family / Board | Hardware PWM (LEDC / PWM) | Price (USD) | Suitability for `LTA` |
| --- | --- | --- | --- |
| **ESP32-C3 Super Mini** *(target board)* | **6 LEDC channels** (enough for 3 H-bridges) | **\$2.50 – \$6.90** *(bulk/retail)* | Works out of the box with the current `main.cpp`. Compact, cheap, enough pins. |
| **ESP32-C6** *(XIAO / DevKit)* | **6 LEDC channels** | **\$4.90 – \$6.20** | Great C3 replacement: newer RISC-V, Wi-Fi 6 + Thread/Zigbee, same LEDC API. |
| **ESP32-C2** *(ESP8684)* | **6 LEDC channels** | **~\$2.00 – \$4.00** | Ultra-budget option if a minimal pin count is enough. |
| **ESP32-C5** | **6 LEDC channels** | **~\$6.90+** | Works with room to spare; dual-band Wi-Fi 6 is usually overkill for LTA. |
| **ESP32-H2** | **6 LEDC channels** | **~\$4.00 – \$7.00** | No Wi-Fi (BLE 5.4 + 802.15.4 only) — less RF noise and lower power draw. |
| **ESP32** *(WROOM/WROVER)* | **16 LEDC channels** | **\$2.00 – \$10.20** | Classic choice: plenty of pins and PWM channels, convenient for driving multiple actuators. |
| **ESP32-S3** *(Zero / XIAO / DevKit)* | **8 LEDC channels** | **\$2.85 – \$13.24** | Powerful, native USB, and extra pins (e.g., if adding limit switches or current sensors). |
| **Seeed Studio XIAO nRF52840** *(requires port)* | **Hardware PWM** (up to 12 channels) | **\$9.90 – \$12.38** | Capable hardware (PWM + 4 GPIOs), but **requires porting the firmware** to `<bluefruit.h>` (current `main.cpp` is ESP32-only). |

> **ESP32 chips that do NOT work:** **ESP32-S2** (no Bluetooth/BLE) and **ESP32-P4** (no built-in Wi-Fi/BLE radio).
>
> **About PWM frequency:** the default is `PWM_FREQ = 5000 Hz` (`8-bit`, `0..255`). If the driver or motor produces an audible whine at `5 kHz`, you can raise `PWM_FREQ` in `main.cpp` up to `15000–20000 Hz` (the `HW-039 / BTS7960` limit is ~`25 kHz`).

### Motor Drivers (Reverse and PWM Required)

A linear actuator requires a **full H-bridge with PWM support**. Below is a comparison of popular modules:

| Driver | Motor Voltage | Current (cont. / peak) | Price (USD) | Compatibility with `LTA` |
| --- | --- | --- | --- | --- |
| **HW-039 / IBT-2 (`BTS7960`)** *(default)* | **5.5 – 27 V** | **up to 43 A** *(with cooling)* | **\$2.69 – \$3.46** *(retail / bulk)* | Native option: works directly with 4 signals (`RPWM`, `LPWM`, `R_EN`, `L_EN`) with no code changes. |
| **`DRV8871`** *(Adafruit breakout / clone)* | **6.5 – 45 V** | **up to 3.6 A** *(peak)* | **\$7.50 – \$16.80** | Compact option for mini actuators. No separate `R_EN`/`L_EN` pins needed — 2 PWM pins (`IN1`/`IN2`) are enough. |
| **`TB6612FNG`** | **up to 15 V** | **1.2 A / 3.2 A peak** *(per channel)* | **\$4.50 – \$9.80** | Only for very light micro actuators (5–12 V, under 1 A). Requires remapping `AIN1/AIN2/PWMA` pins. |
| **`L298N`** | **5 – 35 V** | **up to 2 A** *(per channel)* | **\$1.09 – \$6.95** | Budget but outdated (runs hot, drops ~2 V across the transistors). Suitable only for temporary testing with light actuators. |

### Compatible Linear Actuators and Power

The controller is designed for **brushed DC actuators (2 wires)** — linear actuators, lock/latch actuators, or custom brushed-motor linear mechanisms:

| Actuator Type | Approximate Price (USD) | Notes |
| --- | --- | --- |
| **12 V mini actuator (30–100 mm stroke, 20–150 N)** | **\$12.99 – \$27.99** | General-purpose class. Always check loaded current draw and built-in limit switches. |
| **High-speed 12/24 V DC actuator** (up to ~230 mm/s) | **\$46.00 – \$57.67** | Primary category. Requires a power supply with solid current headroom (e.g., `12 V 5–10 A`) and an `HW-039 / BTS7960` driver. Usually included as a kit. |
| **Solenoid / push-pull electromagnet 12–24 V** | **\$3.61 – \$7.13** | Single-direction only (no reverse), but can be driven via a single `RPWM` channel. |

> **Power supply:** always use a dedicated **`12 V` / `24 V`** power supply with headroom for inrush current (at least **`5 A`** for most fast mini actuators). Never power the motor from USB or the board's `3.3 V` pin! You **must connect the power supply `GND` and microcontroller `GND` together** (on the `HW-039`, logic and power share a common ground).

---

## Assembly and Pinout

Default pins in `main.cpp` (for **ESP32-C3 Super Mini**):

| Function | Constant | Pin | Description |
| --- | --- | --- | --- |
| Forward PWM | `PIN_RPWM` | `4` (`GPIO4`) | `RPWM` on the `HW-039` module |
| Reverse PWM | `PIN_LPWM` | `5` (`GPIO5`) | `LPWM` on the `HW-039` module |
| Forward Enable | `PIN_R_EN` | `2` (`GPIO2`) | `R_EN` on the `HW-039` module |
| Reverse Enable | `PIN_L_EN` | `3` (`GPIO3`) | `L_EN` on the `HW-039` module |
| Status LED | `LED_PIN` | `8` (`GPIO8`) | Built-in LED (active `LOW`) |

### HW-039 (BTS7960) Wiring Diagram

**Logic side (`HW-039` → `ESP32-C3 Super Mini`):**

1. `VCC` -> board `3.3V` (or `5V` if required by your module revision; most `HW-039` boards work with `3.3 V` logic)
2. `GND` -> board `GND`
3. `RPWM` -> `GPIO4` (`PIN_RPWM`)
4. `LPWM` -> `GPIO5` (`PIN_LPWM`)
5. `R_EN` -> `GPIO2` (`PIN_R_EN`)
6. `L_EN` -> `GPIO3` (`PIN_L_EN`)
7. `R_IS` and `L_IS` (current-sense pins) are unused in the base firmware. Leave them disconnected.

**Power side (`HW-039` → PSU and actuator):**

1. `B+` -> `+12 V` (or `+24 V`) from the power supply
2. `B-` -> `−` (GND) from the power supply
3. `M+`, `M-` -> brushed DC motor leads of the linear actuator. *(If travel direction is inverted, simply swap `M+` and `M-`.)*

**ALWAYS DOUBLE-CHECK POLARITY BEFORE CONNECTING POWER**

### PWM and Direction Logic (`motorSet`)

The `power` command encodes both **direction** and **speed**:

| `power` Value | `R_EN` / `L_EN` State | `RPWM` | `LPWM` | Action |
| --- | --- | --- | --- | --- |
| `0` | `LOW` / `LOW` | `0` | `0` | Full stop (coast, driver disabled) |
| `1 .. 127` | `HIGH` / `HIGH` | `map(power, 1, 127, 1, 255)` | `0` | Move forward (min to max speed) |
| `128 .. 255` | `HIGH` / `HIGH` | `0` | `map(power, 128, 255, 1, 255)` | Move backward (min to max speed) |

At the moment, stroke/travel commands are not yet implemented on the server side.

### LED Status Indicators

| LED Behavior | Board State |
| --- | --- |
| **Blinking** (every `500 ms`) | `SEARCHING` — looking for the server and sending `LTA-XXXXXX` beacons |
| **Short flash** (`150 ms`) | Successful handshake (`PACKET_PAIR_ACK` or `PACKET_ASSIGN_ID`) |
| **Solid ON** | `ACTION` — actuator is receiving a movement command (`power > 0`) |
| **OFF** | `CONNECTED` — linked and idle |

---

## Flashing the Board

The firmware automatically supports **both Arduino-ESP32 core branches**: `2.x` (`ledcSetup` / `ledcAttachPin`) and `3.x` (`ledcAttach` / `String` in `getManufacturerData()`).

### PlatformIO (VS Code)

1. Create a project for your board (e.g., `lolin_c3_mini` or `esp32-c3-devkitm-1`) with `framework = arduino`.
2. Generate `main.cpp` using the universal board firmware generator **(coming later)**.
3. Copy the firmware into `src/main.cpp`.
4. Build and upload (**checkmark first, then arrow on the bottom toolbar**).

---

## Connecting to the HIVE.0 Server

1. Start the `HIVE.0` server.
2. Plug in the USB dongle. A log line like `Донгл подсоединен: COM3` (dongle connected) will appear.
3. Power on the Dog-Bee — the LED will blink and the board will begin broadcasting beacons with its `LTA-XXXXXX` address.
4. The device will automatically appear in the UI list along with its battery percentage (if supported and wired), and the indicator light next to it will turn on.
5. Click the **"Test"** button — the motor should give a short pulse.
6. Open the Dog-Bee settings to configure power and dead zone (`dead_low` / `dead_high`). You can map it to an OSC parameter in the table.

---

## BLE Protocol Reference

All packets are sent inside `Manufacturer Specific Data` with the company prefix **`0xFF 0xFF`**. Every structure is strictly **20 bytes**.

| Packet Type | Code | Structure | Purpose |
| --- | --- | --- | --- |
| `PACKET_DISCOVERY` | `0` | `struct_message` | Board beacon: `guid` (`LTA-XXXXXX`) and `batteryPercent` (`100`) |
| `PACKET_PAIR_ACK` | `1` | `struct_message` | Pairing acknowledgment from the server |
| `PACKET_COMMAND` | `2` | `struct_message` | Direct `power` command (`0..255`) for a specific board by `guid` |
| `PACKET_ASSIGN_ID` | `3` | `struct_message` | Assigns short ID `myId` (`1..255`) via the `power` field |
| `PACKET_MULTI` | `4` | `multi_message` | Group command: shared `power`, block (`0`: ID 1–128, `1`: ID 129–255), and 16-byte bitmask |

**Safety timeout:** if no packets arrive from the server for longer than `COMMAND_TIMEOUT_MS` (**`500 ms`**), the board automatically turns off PWM and pulls `R_EN` / `L_EN` low (`motorSet(0)`).

---

## Safety and Limitations

- **Mechanical end-stops:** simple DC actuators without a position sensor provide no feedback on shaft position. Use actuators with **built-in limit switches**, or avoid holding power at the ends of travel.
- **Power supply and wiring:** always use a power supply with current headroom and sufficiently thick wires between the PSU, `HW-039`, and motor.
- **Common ground (`GND`) is mandatory:** without tying logic `GND` and power `GND` together, PWM control will be erratic or may damage the microcontroller pin.
- **Do NOT use `ESP32-S2` or `ESP32-P4`:** neither chip has a built-in BLE radio.
- **Keep separate from `ITA_Tracker`:** this is dedicated firmware and documentation for linear actuators — do not mix it with `main.cpp` from the Bee vibration tracker.
