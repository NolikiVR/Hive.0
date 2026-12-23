# Bee (Technical name: `ITA - Impulse Tactile Actuator`)

[EN](https://github.com/NolikiVR/Hive.0/blob/main/ITA/README.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/ITA/README.md)

A compact (or not so compact) wireless tactile node with open-source firmware, working in pair with the **HIVE.0 (`УЛЕЙ.0`)** server via a transmitter dongle

The board automatically connects over BLE with no manual OS pairing required, reports its unique ID (`ITA-XXXXXX`) and battery percentage, and drives any suitable vibration motor smoothly or instantaneously based on power commands

---

## Table of Contents

- [What it is and why it's needed](#what-it-is-and-why-its-needed)
- [Ease of connection](#ease-of-connection)
- [Hardware versatility](#hardware-versatility)
  - [Supported BLE boards](#supported-ble-boards)
  - [Compatible motors and actuators](#compatible-motors-and-actuators)
  - [Batteries](#batteries)
- [Assembly and pinout](#assembly-and-pinout)
  - [Motor wiring diagram](#motor-wiring-diagram)
  - [LED indication](#led-indication)
  - [Battery measurement calibration](#battery-measurement-calibration)
- [Flashing the board](#flashing-the-board)
  - [PlatformIO (VS Code)](#platformio-vs-code)
- [Connecting to the HIVE.0 server](#connecting-to-the-hive0-server)
- [Safety and limitations](#safety-and-limitations)

---

## What it is and why it's needed

"Bee" is a wireless vibration node for tactile feedback in **VR (VRChat / OSC)** and games

Unlike closed commercial accessories, "Bee":
- **is built from any open components that support BLE** - you choose the form factor, mount, battery capacity, and motor type to your preference
- **does not depend on clouds, accounts, or subscription models** - all communication runs locally through your USB dongle and the `УЛЕЙ.0` (`HIVE.0`) server, provided free of charge
- **scalability** - you can use a single "Bee" or dozens of trackers at once. (On paper) Group broadcasting is supported for up to **128 devices** in a single 20-byte packet
- **is built on the principle of energy efficiency** - one-time handshakes, controlled data exchanges, and switchable board peripherals

---

## Ease of connection

The "Bee" firmware **does not use standard Windows Bluetooth pairing**

1. Upon power-on, the board automatically generates a unique identifier **`ITA-XXXXXX`** from the last 3 bytes of its BLE MAC address
2. Once per second, the board broadcasts a `PACKET_DISCOVERY` beacon (in `Manufacturer Specific Data`) with its `GUID` and current battery percentage
3. The `УЛЕЙ.0` (`HIVE.0`) server detects the "Bee" via the USB dongle (`115200 baud`), confirms the link with a `PACKET_PAIR_ACK` packet, assigns a short ID (`1..255`) using `PACKET_ASSIGN_ID` (to save broadcast space), and sends this ID to the device
4. Control is handled via short 20-byte packets (`PACKET_COMMAND` for a single board or `PACKET_MULTI` for a group)

Key features
- No PIN codes, Bluetooth menus, or manual re-pairing after restarting the board
- On connection loss or unexpected reboot, an **automatic re-handshake** happens, reminding the device of its ID
- **Reconnecting the dongle does not affect** the link with the "Bee", since communication uses broadcasting

---

## Hardware versatility

### Supported BLE boards

The current version of `main.cpp` is written for **Seeed Studio XIAO nRF52840**. Use the [configurator](https://hive.noliki-lab.ru) to select firmware and components
Below are **all main ESP32 families with BLE support**:

| Chip family | BLE RX current (Active, per datasheet) | Price (USD) | Notes | Recommended |
|---|---|---:|---|---|
| **ESP32-H2** | **~24 mA** | **~$5–7** (H2-MINI-1, bulk ~$4.95) | No Wi-Fi, designed specifically for low-power BLE/802.15.4, lowest current under continuous receive | Best price / quality / power efficiency |
| **ESP32-C2** | **67 mA** | ~$1.53 (ESPC2-12E-N4) | Not recommended: cheapest, but RX current is almost 3× higher than H2. It also only supports an external active crystal oscillator, adding 50–100 µA baseline current. Plus you have to assemble it yourself | |
| **ESP32-C6** | **71 mA** | ~$3.87 (C6-MINI-1-N4) | Not recommended: RX current is 3× higher than H2. Wi-Fi 6/Zigbee are not needed | |
| **ESP32-C3** | **84 mA** | ~$3.06 (C3-MINI-1-N4) | Not recommended: highest RX current, most power-hungry in continuous operation | |
| **ESP32-S3** | **93 mA** | ~$4.66 (S3-WROOM-1-N4) | Not recommended: dual-core + Wi-Fi are clearly overkill, RX current is also high | |
| **ESP32-C5** | **85 mA** | ~$2.20–2.80 (module) | Not recommended: dual-band Wi-Fi 6 is pointless for pure BLE reception | |
| **Seeed XIAO nRF52840** | **~6.4 mA** | ~$8.63/ea (3-pack $25.90) | Smallest board, has built-in LiPo charging and battery level sensing. However, price is noticeably higher. **Do not confuse with PRO and SEED versions** | Best choice if you want maximum power savings at all costs |

> **NOT supported:** 
> **ESP32-S2** (no Bluetooth/BLE) and **ESP32-P4** (no built-in Wi-Fi/BLE radio)

### Compatible motors and actuators

The `MOTOR_PIN` control output provides **8-bit PWM (`0..255`) at `3.3 V`**. Through a simple switch (MOSFET / NPN transistor), you can connect almost any low-power vibration motor:

| Motor / actuator type | Price (USD) | Connection |
|---|---:|---|
| **ERM "coin" motors, 3 V** (0827, 1020, 1027, 1034) | **\$0.20 – \$3.55** *(bulk/retail)* | Works directly via a transistor switch |
| **ERM cylindrical / "bullet", 3 V** (0408, 0612, 0625) | **\$0.48 – \$2.00** | Works directly via a transistor switch. Convenient for pinpoint feedback |
| **LRA (linear resonant actuator)** (0815, 0830) | **\$0.45 – \$2.50** | Requires an external I2C driver - raw DC PWM will not drive an LRA at its resonant frequency |
| **`DRV2605L` driver** *(optional for LRA)* | **\$2.48** *(chip)* / **\$6.99 – \$23.18** *(breakout)* | Allows connecting an LRA to "Bee" (I2C driver initialization must be added to the firmware) |

With enough skill, you can drive any motor via PWM, but more on that in the LTA branch

### Batteries

Any **single-cell LiPo battery `3.7 V` (full charge `4.2 V`)** of your preferred capacity works - from tiny 50–100 mAh cells to 500–1000+ mAh

How the current `main.cpp` calculates battery charge:
- uses an unloaded LiPo discharge lookup table (`3.27 V → 0%`, `4.20 V → 100%`) with linear interpolation
- measures every **`5000 ms`** and **only while idle** (at least **`1500 ms`** after the motor stops, so the voltage can recover and doesn't report a sagged battery under load)
- takes **16 ADC samples** (`12-bit`, `3.0 V` reference), sorts them, and averages the middle 8 values (filtering out spikes)
- smooths the reading with a filter (`0.8 * old + 0.2 * new`)
- detects charging on pin `P0.17` (for XIAO): while the battery is charging, the percentage is capped at **`99%`**

This calculation method may be adjusted in the future since it currently reports inaccurate values and can vary from battery to battery

---

## Assembly and pinout

Default pins in `main.cpp` (for **Seeed Studio XIAO nRF52840**):

| Function | Constant | Pin | Description |
|---|---|---|---|
| Motor output (PWM) | `MOTOR_PIN` | `1` (`D1`) | `analogWrite(MOTOR_PIN, 0..255)` to the MOSFET gate / transistor base |
| Battery divider enable | `BATTERY_ENABLE` | `14` (`P0.14`) | Raw Nordic pin number for XIAO: `LOW` enables the divider, `INPUT` disables it (saves battery) |
| Charge indicator | `CHG_PIN` | `17` (`P0.17`) | Raw Nordic pin number: `LOW` = charging |
| Battery voltage | `PIN_VBAT` | `AIN7 / P0.31` | `3.0 V` reference, `12-bit` resolution |
| Status LED | `LED_RED`, `LED_GREEN`, `LED_BLUE` | Onboard RGB | Active `LOW` (`LED_ON = LOW`) |

### Motor wiring diagram

**Do not connect a motor directly to GPIO** - the current draw of even a small coin vibration motor (70–150+ mA) exceeds the microcontroller pin's safe limit, which can cause glitches or component damage

THE INFORMATION BELOW WAS WRITTEN BY AI AND IS UNVERIFIED; ENGINEERS ARE NEEDED TO CONFIRM IT

1. **Motor `+`** -> `+3.3V` (or `+VBAT` if the motor is rated up to `4.2 V`).
2. **Motor `−`** -> **Drain** of an N-channel logic-level MOSFET.
3. **MOSFET Source** -> `GND`.
4. **MOSFET Gate** -> `MOTOR_PIN` through a `100–330 Ω` resistor, with a `10–100 kΩ` pull-down resistor to `GND`
5. **Flyback diode** (`1N4148` / `1N5819` / any Schottky) in reverse parallel across the motor: cathode (stripe) to `+`, anode to Drain
6. **LiPo battery `3.7 V`** -> `BAT+` / `BAT−` pads on the board (**check polarity before powering on for the first time**).

For convenience and easy wiring, it is better to buy a vibration motor module: it is small, comes with a vibration motor (which can be swapped for another if desired), and already includes the required protection

### LED indication

| LED behavior | Board state |
|---|---|
| Brief **red -> green** flash at power-on | Successful boot and BLE startup |
| **Blinking red** (every `500 ms`) | `SEARCHING` - the board is searching for the server and sending `ITA-XXXXXX` beacons |
| **Off** | `CONNECTED` / `ACTION` - link established |
| **Blue** | Always off |

*(For debugging, you can uncomment the `LED_G_PIN` line inside `motorSet()` so the green LED lights up while executing a received command)*

### Battery measurement calibration

Information about the calculations for accurate battery display will be placed here

---

## Flashing the board

### PlatformIO (VS Code)

1. Create a project for your board (for example, `seeed_xiao_nrf52840`) with `framework = arduino`
2. Generate `main.cpp` using the universal board firmware generator **(coming later)**
3. Copy the firmware into `src/main.cpp` 
4. Build and upload (`first the checkmark, then the arrow on the bottom bar`)

> **Tip:** if the board's port does not appear, quickly double-tap the **Reset** button or check your board's documentation for how to enter DFU mode

---

## Connecting to the HIVE.0 server

1. Start the `УЛЕЙ.0` (`HIVE.0`) server
2. Plug in the USB dongle. A line like `Донгл подсоединен: COM3` will appear in the log
3. Power on the "Bee" - the red LED will start blinking and the board will begin sending beacons with its `ITA-XXXXXX` address
4. The device will automatically appear in the UI list along with its current battery percentage (if supported and wired), and the status indicator next to it will light up
5. Click the **«Test»** button to verify - the motor should give a short pulse
6. Open the "Bee" settings to set power and dead zone (`dead_low` / `dead_high`). You can assign the OSC parameter binding in the table

---

## Safety and limitations

- Do not connect a vibration motor directly to GPIO - always use a MOSFET/transistor and a flyback diode
- Check battery polarity (`BAT+` / `BAT−`) before applying power
- For wearable builds, use LiPo batteries **with a built-in protection circuit (PCM)**
- When building on a different board or swapping parts, double-check the pinout
- For **LRA motors**, an external `DRV2605L` driver and I2C control in `main.cpp` are required. It will not work without it
