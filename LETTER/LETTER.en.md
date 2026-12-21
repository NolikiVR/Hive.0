# An open letter to developers of intimate toys (Lovense as an example), haptic devices, and interactive games: how I tried to reconcile linear actuators with reality

[EN](https://github.com/NolikiVR/Hive.0/blob/main/LETTER/LETTER.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/LETTER/LETTER.md)

 - **From:** developer of the "УЛЕЙ.0" (`HIVE.0`) project, UX researcher, and engineer at heart  
 - **To:** the engineering team and product management at **Lovense**, interactive game development studios (in particular Cock Hero and Beat Banger), and modders building integrations via Buttplug/Intiface  
 - **Subject:** anatomy of the architectural limitations of the Lovense Standard API, a chronicle of fighting for every millimeter of stroke, complaints about game pattern quality, and a proposal for collaboration

---

> **Disclaimer for fans of corporate stiffness**  
> This letter is written in a freeform style, somewhere between an engineering confession and a pseudo-business complaint. The goal here is not to offend anyone, but to document the real-world battle experience of someone who bought a **Solace Pro**, connected actual games/apps via the **Intiface / Buttplug WebSocket API**, ran into limited device support, then opened the **Lovense Standard API** documentation and spent several weeks methodically fixing and adapting what on paper looks like "just turn it on and everything works." Verdict: *not simple*

---

## 1. Introduction: Expectations vs. Reality

When you buy a modern linear stroker with advertised third-party app support and an open local API, the picture in your head is wonderfully noble. The game sends a motion vector: "move from point `A` to point `B` in `N` milliseconds." The app translates that vector into the device's API. The device smoothly, accurately, and on beat reproduces the intended scene.

In practice, I got a quest on the level of "performing a heart transplant through the mouth."

`SolaceWorker` in my project started as the simplest streaming adapter—first through the **Intiface / Buttplug WebSocket API**, and then, after hitting massive limitations (3 positions instead of real depth), through `Lovense Remote` (`https://192-168-XX-XX.lovense.club:30010`)—and eventually turned into a full-blown trajectory planner spanning thousands of lines:

- a three-tier command router (`Function Stroke` / `PatternV2 InitPlay` / direct `Position`)
- network clock compensation via `PatternV2 SyncTime`
- a modified S-curve (minimum jerk per **Flash & Hogan, 1985**)
- an interactive graphical editor for the damping curve on long commands
- dynamic `Thrusting` calculation based on game speed
- coalescing of rapid command bursts
- a command-frequency detector (entering continuous `Function Stroke` mode after a streak of 2 fast moves)
- a stochastic edge delta for a "living" feel so identical commands vary slightly

**A good chunk of this code should never have existed in the first place.** It came into being purely as a series of workarounds for API limitations, physical hardware limits, and game developer laziness. These methods are not final; they will be refined as necessary and/or as protocols change

<img width="1179" height="688" alt="HIVE.0 interface" src="https://github.com/user-attachments/assets/b2a82fe4-5445-40d5-95a5-40fe099542d4" />

---

## 2. Adaptation Timeline

Before moving to the list of complaints, here is an overview diagram of what a single ordinary `LinearCmd` command from a game passes through on its way to the Solace Pro motor in the final version of `SolaceWorker`:

<img width="1724" height="2090" alt="diagram" src="https://github.com/user-attachments/assets/807b9e1c-812f-4f53-a25d-32ea7eaf2b39" />

---

## 3. List of Limitations and How I Worked Around Them

Below is the full breakdown of what I encountered during development and live testing, step by step from the first launch to the current state

### 3.0. Attempting to Use the **Intiface / Buttplug WebSocket API**
This idea failed right away while researching and launching the app: through it, I could only control either speed, or depth with severe limitations and latency (I have built-in motherboard BLE). The developers squeezed out the maximum they could—none of this is their fault. Thanks to them for the protocol, but it does not fit my needs in this case

### 3.1. Direct `Position`

**What I ran into:**  
At the start, the task was trivial: receive a value and send `{"command": "Position", "value": "..."}`. Does it work? Well, yes. Can it drive a normal game stream? Nope. `Position` has no concept of transition duration (`Duration`) and simply bolts toward the target from the current position. Sometimes that's genuinely alarming, because it slams into the ends and feels weird. On medium and slow strokes, it produces either stepping or jerks, and sending it rapidly turns motion into a monotonous maximum (even when sending a `0-50` command at `350 ms`, it still flies at full power across the full length—likely a firmware bug or some kind of protection). I tried looping through an array of commands to linearly distribute `Position`, but every command came with network latency and motor spin-up lag

**How I worked around it:**  
I kept direct `Position` strictly as an emergency/specialized tool:
- for single fast pulses, when a pair of points hasn't been collected yet for `Stroke`
- for games that send up and down **at the same time** in a single tick (the **"Use Position for fast games"** option with a strict `<= 25 ms` window so ordinary separate commands aren't broken)

---

### 3.2. `PatternV2 InitPlay`

**What I ran into:**  
To define an actual trajectory over time, I had to move to `PatternV2 InitPlay`. That immediately introduced two (plus one) limitations:
1. **Minimum grid step — `100 ms`.** Anything shorter turns into motor jitter due to starting inertia. That forces harsh rounding on any short moves: `Duration: 350 ms` rounds up to `400 ms` + final hold point = `500 ms`
2. **`stopPrevious` queue policy.** Setting `stopPrevious: 0` makes commands pile up and the actuator drifts out of sync with the present. Setting `stopPrevious: 1` (which is generally correct) means that under rapid input (`350 ms`), a new command **cuts off the previous one mid-way** before it reaches the target, causing a sharp jerk
3. **Last-point bug.** When merging steps into a single `PatternV2`, the last point wouldn't finish properly—freezing on the second-to-last step—after which the actuator tried to teleport in `0 ms` to the starting point of the next pattern

**How I worked around it:**
- Locked `step >= 100 ms` and `stopPrevious: 1`
- Refined the pattern builder logic by appending a single hold point at the end so the carriage reaches the start of the next pattern
- Capped the pending buffer to the **last 2** legs so that after a network stall, the actuator doesn't replay a backlog of stale commands retroactively

---

### 3.3. Network, Phone as a Relay, and Floating RTT

**What I ran into:**  
The entire chain does not run directly over USB/BLE, but through **Lovense Remote** on a smartphone over local HTTPS (the Windows app runs horribly on my PC—every button click causes a 2-second stutter—and my motherboard Bluetooth is weak). In real logs, average latency jumped between `60 ms` and `160 ms`, with congestion spikes hitting **`240 ms`**, **`420 ms`**, **`1440 ms`**, and even **`1780 ms`**

When a single synchronous HTTP request hangs for a second and a half, any rhythm turns into a pumpkin. At first, I tried to compensate with manual and automatic lead time, subtracting latency directly from the trajectory

**How I worked around it:**
- Switched to the built-in **`PatternV2 SyncTime`** (clock offset is measured every 10 seconds and passed as `offsetTime`; in my tests, stably `61–63 ms`)
- Removed the redundant lead-time and send-interval fields from settings, moving fully to automatic calculation
- This stabilized baseline sync, though smartphone HTTP-stack spikes of `1.4–1.7 s` cannot be fixed from the PC side

---

### 3.4. Physical Speed Floor and the S-Curve

**What I ran into:**  
In practice, Solace Pro exhibited a hard lower speed limit in `PatternV2`: roughly **`10%` per `100 ms`** (meaning a full `0-100` pass takes `1000 ms`). Sending a slower straight line causes the actuator to stutter and stall

On top of that, a purely linear trajectory feels clunky and unnatural, especially at direction reversals near the endpoints. I'm not a robosexual, so I decided to "humanize" the motion

**How I worked around it:**
- Introduced **nonlinear acceleration** based on the minimum-jerk model (**Flash & Hogan, 1985**, which I came across during research): a `50%` linear + `50%` cosine S-curve hybrid to eliminate dead `0–1%` plateaus at the edges while keeping soft acceleration and smooth deceleration
- Added a **delta** (a small random inward cap on the edges within the lower and upper bounds) so long repetitions don't feel like a factory press

---

### 3.5. Long Strokes (`2.6–5.3 s`) and the Birth of the Curve Graph Editor

**What I ran into:**  
What are you supposed to do when a game sends a single `0-1` vector with `Duration: 2600` or `Duration: 5300`?  
If you simply stretch the motion out, you hit the speed floor and get stepped motor crawling. If you ping-pong back and forth at full amplitude, it contradicts the expectation of a single long pass

**How I worked around it:**
- Came up with a **damping pattern**: instead of endless ping-pong, the actuator travels to the target and gradually settles (for example `0, 100, 40, 100, 80, 100, 90, 100`) while fitting inside the given timer
- Realized editing that pattern as raw text was unusable, so I moved it into an **interactive graph** with presets ("Straight" `0-100` for those who don't want bounces, and "Damping")
- Later caught a bug on short interrupted moves (`15-4` in `336 ms`), where a small delta fooled the formula into triggering a bounce where none was needed. Added a minimum threshold of `>= 700 ms`

---

### 3.6. `Function Stroke`: Rescue from Spam and a Brand-New Swamp

**What I ran into:**  
When games start flooding short commands, `PatternV2` chokes. The only standard way to take load off the API and get smooth motion is the v1 `Function` command with the string `Stroke:min-max,Thrusting:N`

And that brought a whole bouquet of surprises:
1. **`Stroke` requires `Thrusting`**, and the usable range isn't `0` to `20`, but practically **`2...20`** (`1` barely moves or stutters)
2. **Minimum window span — `20`.** Any `Stroke` with `min - max < 20` is ignored by the API
3. **`Thrusting:20` is not the absolute maximum linear speed.** By my measurements, in 1 second `Thrusting:20` performs a `0-1-0-1-0.8` cycle (~`280%/s`), which is roughly **20% slower** than the fastest direct positional stroke
4. **`timeSec: 1` creates pauses at boundaries.** On every command restart, the actuator stuttered/paused waiting for the next command. **You cannot set less than 1 second!**
5. **Fragile entry window.** Missing a single position update inside fast mode made the device run the old `Stroke:0-80, Thrusting:20` for **10 seconds straight**, ignoring the game
6. **False `Function Stop` at `fast-mode exit = 0.35s`.** An overly aggressive timeout cut motion off right in the middle of short pauses between bursts

**How I worked around it:**
- Switched to **`timeSec: 0`** (continuous operation) + explicit **`Function Stop`** on exit with a raised timeout (`fast-mode exit = 0.70s`)
- Added dynamic **`Thrusting` (`2...20`)** calculation using smoothed game speed (`EMA`) across a pair of commands
- Made it **wait for the second real point** so that after a pause, `Stroke` doesn't slam straight into `0–100` on the very first packet, and symmetrically expand narrow windows up to the minimum span of `20`
- Added a **frequency trigger (`2`, `faster than 400 ms`)**: if a game sends 2 consecutive strokes around `350 ms` (e.g. `0.5 <-> 1.0`), the driver stops spamming `PatternV2` and automatically switches to `Function Stroke` at the calculated **`Thrusting:10`**

---

## 4. Formal Complaint to Lovense

Dear **Lovense** Team,

You built great hardware—**Solace Pro** truly can move fast, accurately, and tangibly. But in a real-time context, your **API** feels as if it were designed for two scenarios: "press a button on a demo page" and "play a pre-recorded pattern" (the kind streamers use)

Here is a concrete list of things that turn game integration into tilting at windmills:

| Problem | How It Looks Now | What Is Actually Needed |
|---|---|---|
| **Transport & RTT** | HTTPS routed through a phone as a relay; response spikes up to `1.4–1.7 s` | A local low-latency stream (UDP / WebSocket / direct USB or BLE profile) without an intermediary HTTP stack (the Windows app and official dongle don't count—nowhere is it stated they're mandatory, and the app lags heavily) |
| **`PatternV2` Smoothing** | Hard minimum of `step_ms >= 100 ms` | Automatic linear interpolation on the device itself, since patterns with long intervals between points simply jump/skip |
| **Jerk-Free Switching** | `stopPrevious: 1` harshly cuts off the current move; `0` builds up a queue | A seamless dynamic start-point override mode via a dedicated API parameter |
| **`Stroke`** | Nonlinear and opaque `Thrusting` (`0...20`), no real `mm/s` speed table | A transparent calibration curve `Thrusting -> mm/s` (or `% stroke/s`), support for any range, smooth boundary updates without restarting the cycle, and a minimum duration down to `0.1 s` |
| **Feedback** | The driver blindly guesses `ref_pos` with formulas | Telemetry of the carriage's actual current position during `PatternV2` and `Stroke`, or a dedicated procedure to query current position |

**Conclusion:** until the firmware can accept **target position, duration, and smoothing curve** over a low-latency channel with seamless course changes, every third-party developer will keep reinventing handlers full of S-curves, averaging windows, `SyncTime` hacks, and magic constants

---

## 5. Formal Complaint to Game Developers

Dear Interactive Game Authors,

Part of the pain honestly belongs to the API, but you deliver the other half to the user yourselves—simply because you treat actuator integration like an LED, sending boring `0-1` toggles or failing to adapt speeds and limits to the devices that integration is actually meant for

Here are real patterns I personally caught in my logs:

1. **Physically impossible commands.** `Duration: 75` for a `0.65 - 0.35` move, or `Duration: 230` for a full `0.0 - 1.0` stroke. Have you ever actually run your game on linear hardware instead of a vibrator? For a vibrator, changing a number in `75 ms` is normal. For a physical carriage with mass and mechanics, that's asking for the impossible (there are exception devices like the OSR2+ and similar rigs with a pair of 45 kg-torque brushless servos, where starting torque is instant and speed is wild)
2. **"There-and-back" packets in a single tick.** Sending two opposite commands `0-25 ms` apart isn't control—it's tossing your demands into the device queue. Whether it survives doesn't seem to matter
3. **Monolithic 3–5 second vectors.** `Duration: 2670` or `Duration: 5305` for a single `0-1` move. At that point, the game simply offloads onto someone else's driver the job of inventing *what* the user should feel for the next five seconds, forgetting starting torque, minimum speed, and other mechanical realities
4. **No motion semantics.** The protocol only knows `(Position, Duration)`. Developers don't pass "this is a slow glide," "this is a short thrust," or "this is a `120 BPM` rhythm sequence." As a result, the driver has to **guess the game's intent** from a counter of consecutive `~350 ms` commands. Sure, the integration is written around the limited Buttplug protocol—but in essence, you've accepted that you won't have to do anything extra. That has stalled progress

**What you can do right now (even without a new API):**
- Set an honest minimum `Duration` accounting for device type (a vibrator is not a stroker)
- Don't send opposite endpoints in the same frame—if it's a rhythm mode, lean into it and send a steady tempo and amplitude
- Test not only on a simulator, but on real hardware over Wi-Fi with realistic `80–200 ms` latency. How is a device supposed to stay on beat when a full upward stroke is given `75 ms` while latency alone is `200 ms`?

---

## 6. Summary & Appeal to Manufacturers / Developers: Hire Me for R&D / QA

I am addressing the product, engineering, and HR teams at:
- **Lovense**,
- **Ohdoki Inc. / SweetTech AS (The Handy)**,
- **Triple A Internetshops GmbH / EIS GmbH (Satisfyer)**,
- and other companies making smart strokers, sex machines, and their companion control apps

As well as game developers who want to explore and study integrating tactile experiences into their projects

If you need someone in the role of **R&D researcher or product / software tester**, **reach out to me**. I am currently employed, and I do research and engineering in my free time. All devices and experiments are funded out of my own pocket to popularize DIY development among the Russian-speaking community, and I believe this is a vastly underrated niche that is becoming increasingly accessible at the current pace of technology

How I can be useful to you:
- I don't just click buttons in an app—I **reverse-engineer protocols, build motion trajectories, and measure physical speed and latency limits down to the millisecond**
- I translate feelings like "jerky / sluggish / off-beat" into concrete, testable hypotheses (from S-curves to coalescing windows and `SyncTime`). On some sites, people charge money for scripts like this, which keeps device adaptation stuck in an "underground" niche
- I test on myself and raise real questions about **hardware, firmware, network protocols, and actual game integrations** (and I'm also building my own ecosystem of DIY BLE trackers, "УЛЕЙ.0", planned as a **platform for any integration with any device**)
- Most importantly: **I am genuinely annoyed by the limitations users are forced to put up with.** I won't write "verified, command returns 200 OK" in a report. I will keep digging until the hardware delivers the tactile experience I expect

Got any change?

---

My contacts:
 - [Email](noliki.vr@gmail.com)
 - [Telegram](https://t.me/nthawi)
 - Links to projects, social media, and ways to support are listed in the main project section

---

*This open letter was prepared based on real tests and live logs from the "УЛЕЙ.0" (`HIVE.0`) project. All coincidences are coincidental. Let's make the user experience even better.*
Apologies for the translation; I used a translation tool. In case of any inaccuracies, please refer to the original message
