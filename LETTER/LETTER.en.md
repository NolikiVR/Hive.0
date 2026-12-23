# An open letter to developers of intimate toys (Lovense as an example), haptic devices, and interactive games: how I tried to reconcile linear actuators with reality

[EN](https://github.com/NolikiVR/Hive.0/blob/main/LETTER/LETTER.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/LETTER/LETTER.md)

 - **From:** the developer of the "HIVE.0" (`УЛЕЙ.0`) project, UX researcher, and engineer at heart
 - **To:** The engineering and product management teams at **Lovense** (as well as other companies that create smart sex toys, sex machines, and their proprietary control apps), developers of interactive games, and modders who build integrations via Buttplug/Intiface
 - **Subject:** anatomy of the Lovense Standard API's architectural limits, a chronicle of fighting for every millimeter of travel, friction points in game patterns, and an offer to collaborate

---

**Disclaimer for fans of corporate stuffiness**  
> This letter is written in a free-form style — part engineering confession, part mock-formal complaint. The goal isn't to insult anyone; it's to document the real, hands-on experience of someone who bought a **Solace Pro**, hooked up actual games/apps through the **Intiface / Buttplug WebSocket API**, ran into limited device support, cracked open the **Lovense Standard API** docs, and then spent weeks methodically fixing and adapting what looks on paper like "just turn it on and it works." Verdict: *it doesn't just work.*

**Bait for those who prefer watching over reading**
> A clear demonstration and comparison were conducted using a specialized test pattern and captured on video. [Link with timestamp](https://www.youtube.com/watch?v=jKqfowoxnH0&t=82s)
---

## 1. Introduction: Expectations vs. Reality

When you buy a modern linear stroker with advertised third-party app support and an open local API, the picture in your head is noble and clean. The game sends a motion vector: "move from point `A` to point `B` in `N` milliseconds." The app translates that vector into the device API. The device smoothly, accurately, and on-beat replays the intended scene.

In practice, I got a side quest roughly equivalent to "performing a heart transplant through the mouth" — there turned out to be quite a few caveats.

`SolaceWorker` in my project started life as the simplest possible streaming adapter over the **Intiface / Buttplug WebSocket API**, then, after hitting various limits, moved to `Lovense Remote` (`https://192-168-XX-XX.lovense.club:30010`), and eventually even direct BLE. In the end, it became a device with **three distinct working connection methods** (~90% each — no sugarcoating, each solid in its own way):

1. **HTTP via Lovense Remote** (`SolaceWorker`) — upside: doesn't require Bluetooth on the PC. Downside: drags along a three-tier command router plus compensation for network lag and API limits.
2. **Direct Bluetooth (BLE, `LVS-B12`)** (`SolaceBleWorker`) — custom 10 Hz interpolation with a one-tick lookahead, bypassing the phone and the HTTPS hop entirely, while keeping the same motion-smoothing improvements.
3. **Embedded `intiface-engine` (Buttplug WebSocket)** — drives both **Solace Pro** and **every other vibrating/rotating device**. I deliberately kept standard vibration strictly on the Intiface side: manually parsing and maintaining the entire massive library of third-party BLE protocols makes zero sense. Thanks to them for the work they put in.

Meanwhile, the HTTP adapter for Solace Pro alone grew into a full-blown, multi-thousand-line trajectory planner with:

- a three-tier command router (`Function Stroke` / `PatternV2 InitPlay` / direct `Position`)
- network clock compensation via `PatternV2 SyncTime`
- background `GetToys` suppression during active playback so battery polling doesn't inject latency spikes
- a modified S-curve (minimum-jerk model by **Flash & Hogan, 1985**)
- an interactive graphical editor for the damping curve on long moves
- dynamic `Thrusting` calculation from game speed
- coalescing for rapid back-to-back packets
- a cadence detector (entering continuous `Function Stroke` on fast streaks)
- stochastic edge jitter so repeated moves feel "alive" (automatically disabled on short spans `<= 50`)

**A good chunk of this code shouldn't have to exist at all.** It emerged as a series of compromises between API limits, motor physics, and rough edges in how games send commands. None of these methods are final — they'll keep evolving as needed or whenever protocols change.

<img width="1179" height="688" alt="HIVE.0 interface" src="https://github.com/user-attachments/assets/b2a82fe4-5445-40d5-95a5-40fe099542d4" />

---

## 2. Adaptation Flow

Before getting into the list of grievances, here's the full path a single ordinary `LinearCmd` takes from the game to the Solace Pro motor in the current version of `SolaceWorker`:

<img width="1724" height="2090" alt="diagram" src="https://github.com/user-attachments/assets/807b9e1c-812f-4f53-a25d-32ea7eaf2b39" />

---

## 3. Three Connection Methods, Their Limits, and How I Worked Around Them

Below is the full breakdown of what I ran into during development and live runs, step by step from the first launch to where things stand now. The items are not in chronological order; instead, they are grouped by method.

### 3.0. Intiface / Buttplug WebSocket API (and CLI `intiface-engine`)

At first this path looked like a dead end, mostly because I was testing the wrong modes and leaning on my motherboard's built-in BLE. Later it turned out everything actually works with the bundled CLI `intiface-engine` — I just had to fix a couple of things on my own side:

- **Lumping vibration and position together was a mistake.** The shared Intiface branch treated `Position: 0` as a "stop" command (`device.stop()`) instead of a downstroke to the bottom end, and `Duration` from `LinearCmd` got dropped completely in favor of a hardcoded `200 ms`. As a result, the stroker simply froze after its first upstroke in this mode.
- **Send cadence.** Devices like the Solace Pro advertise `DeviceMessageTimingGap: 100`, yet my client was sending faster than that and repeating identical targets every `0.5 s` as if it were a vibrator.

Once I passed through the real `duration_ms`, split stroker and vibrator logic, and respected the `100 ms` gap, this mode came alive. Meanwhile, **all vibrating and rotating devices still connect exclusively through Intiface** — giving the project support for a huge hardware catalog without having to rewrite and parse every protocol by hand.

---

### 3.1. HTTP Mode: Direct `Position`

**What I ran into:**  
At the start, the task sounded trivial: receive a value, send `{"command": "Position", "value": "..."}`. Does it work? Sure. Can you drive a real game stream with it? Nope. `Position` has no concept of `Duration` and just bolts straight to the target from wherever it is. Sometimes that's genuinely unsettling — it slams into the limits, and the feel is pretty jarring. On medium and slow strokes you get stair-stepping or jerks, and frequent sends turn motion into a monotonous full-blast run (even sending `0–50` at `350 ms`, it still flies at full power — likely a firmware quirk or some protection). Trying to manually loop through an array of intermediate `Position` values hit network latency and motor spin-up delays on every step.

**How I worked around it:**  
I kept direct `Position` strictly as a specialized tool:
- for isolated fast impulses when there isn't a pair of points yet for `Stroke`
- for games that fire up-and-down **at the exact same time** in one tick (the **"Use Position for fast games"** option with a tight `<= 25 ms` window so normal separate commands aren't affected)
- inside an active `PatternV2` rhythm, I avoid interrupting it with raw `Position` on short inserts (`>= 180 ms`) so `offsetTime` sync doesn't fall apart

---

### 3.2. `PatternV2 InitPlay`

**What I ran into:**  
To describe an actual trajectory over time, I had to switch to `PatternV2 InitPlay`. That immediately surfaced three constraints:
1. **Minimum grid step — `100 ms`.** Anything finer turns into motor stutter because of startup inertia. That forces coarse rounding on short strokes: `Duration: 350 ms` rounds to `400 ms` + final hold point = `500 ms`.
2. **`stopPrevious` queue policy.** Setting `stopPrevious: 0` lets commands pile up until the actuator drifts wildly out of sync. Setting `stopPrevious: 1` (generally the right call) means that during rapid input (`350 ms`), each new command **cuts off the previous one mid-flight** before it reaches its target, causing a sharp jerk.
3. **Last-point bug.** When chaining steps into one `PatternV2`, the final point didn't always finish — stopping one step early, after which the carriage tried to teleport in `0 ms` to the start of the next pattern.

**How I worked around it:**
- Locked `step >= 100 ms` and `stopPrevious: 1`
- Added a trailing hold point inside the pattern builder and ported the **one-tick lookahead** from the BLE driver so `ts: 0` isn't wasted sitting still
- Capped the pending buffer to the **last 2 legs** so a network hiccup never replays a backlog of stale commands retroactively

---

### 3.3. The Network, Using a Phone as Middleware, and Jittery RTT

**What I ran into:**  
The whole stack doesn't talk directly over USB/BLE — it goes through **Lovense Remote** on a phone over local HTTPS (the Windows app runs horribly on my PC — every button click causes a 2-second stutter — and my motherboard's Bluetooth radio is weak). In real logs, average round-trip time jumped between `60 ms` and `160 ms`, while congestion triggered spikes of **`240 ms`**, **`420 ms`**, **`1440 ms`**, and even **`1780 ms`**. On top of that, background `GetToys` battery polling was firing right in the middle of active tracks.

When a single synchronous HTTP request hangs for a second and a half, any rhythm turns into a pumpkin. At first I tried to compensate with manual and automatic lead times subtracted straight from the trajectory.

**How I worked around it:**
- Switched to built-in **`PatternV2 SyncTime`** (measures clock drift every 10 seconds and sends it as `offsetTime` — stably `61–63 ms` in my tests)
- Disabled `GetToys` polling during active playback (resumes after 3 seconds of idle time)
- Stripped manual lead-time and send-interval knobs from the UI and moved entirely to automatic calculation
- That smoothed out baseline sync, though smartphone HTTP-stack spikes of `1.4–1.7 s` can't be cured from the PC side

---

### 3.4. Physical Speed Floor, S-Curve, and Jitter

**What I ran into:**  
In practice, the Solace Pro showed a hard lower speed floor under `PatternV2`: roughly **`10%` per `100 ms`** (a full `0–100` pass takes around `1000 ms`). Feed it a slower straight line and the motor starts stepping and stalling.

On top of that, a purely linear trajectory feels robotic and unnatural, especially at reversals. I'm not into sex-with-a-CNC-mill vibes, so I set out to "humanize" the motion.

**How I worked around it:**
- Added **nonlinear acceleration** based on the minimum-jerk model (**Flash & Hogan, 1985**, which I stumbled across during research): a `50%` linear + `50%` cosine S-curve hybrid that eliminates dead 0–1% crawl at the edges while keeping gentle takeoff and smooth braking
- Added **edge jitter** (a small random inset inside the configured lower and upper bounds) so long repeats don't feel like a factory press

---

### 3.5. Long Moves (`2.6–5.3 s`) and the Birth of the Graphical Curve Editor

**What I ran into:**  
What are you supposed to do when a game sends a single `0–1` vector with `Duration: 2600` or `Duration: 5300`?  
Stretch it straight out and you hit the speed floor and get stepped motor chatter. Bounce full-amplitude back and forth and it no longer matches the feel of a single sweep.

**How I worked around it:**
- Came up with a **damping pattern**: instead of endless ping-ponging, the actuator sweeps to the target and gradually damps down (e.g., `0, 100, 40, 100, 80, 100, 90, 100`) within the allotted time
- Realized editing that as raw text was awful, so I built an **interactive graph editor** with presets ("Direct" `0–100` for people who don't want bounces, and "Damping")
- After catching unwanted bounces on medium strokes (`1.1–1.5 s`), I tightened the guard: the damping pattern only kicks in when total duration is `>= 2000 ms` and each segment gets at least `450 ms`

---

### 3.6. `Function Stroke`: Escape from Request Flooding, Enter a New Swamp

**What I ran into:**  
When games start hammering short commands, `PatternV2` chokes. The only official way to relieve the API and get smooth continuous motion is the v1 `Function` command with `Stroke:min-max,Thrusting:N`.

And that came with its own grab bag of surprises:
1. **`Stroke` requires `Thrusting`**, and the usable range isn't `0–20` — it's really **`2...20`** (`1` barely moves or stutters).
2. **Minimum travel window is `20`.** Any `Stroke` where `max - min < 20` is silently ignored by the API.
3. **`Thrusting:20` is not the actuator's true top speed.** By my measurements, over 1 second `Thrusting:20` cycles roughly **20% slower** than a direct position slam.
4. **You can't go below 1 second.** `timeSec: 1` introduces noticeable pauses at every seam.
5. **Freezes on medium-fast streaks.** In my tests, `Function Stroke:50-100,Thrusting:10` on a `350 ms` streak locked up Lovense Remote for about 5 seconds, twice in a row.
6. **False `Function Stop`** when the idle timeout was too short cut off motion right inside brief pauses between bursts.

**How I worked around it:**
- Switched to **`timeSec: 0`** (continuous) + an explicit **`Function Stop`** on exit with a `0.70 s` timeout
- Added dynamic **`Thrusting` (`2...20`)** calculation via smoothed (`EMA`) game speed over paired commands
- Tightened the entry threshold: only enter `Stroke` on genuinely fast streaks (5 consecutive moves `<= 300 ms`), letting `350 ms` and slower run cleanly without hangs via `Position` or `PatternV2`

---

### 3.7. Direct Bluetooth (`LVS-B12`, No Lovense Remote)

Finally, digging through open community findings, I added a dedicated direct BLE driver (`SolaceBleWorker` using `bleak`) sending `FSetSite:<0-100>;`. That revealed some neat hardware physics:

- **Comfortable minimum step — `10 Hz` (`100 ms`).** Pushing it to `25 Hz` (`40 ms`) only starved the motor: on short ticks it barely had time to spin up.
- **One-tick lookahead.** Without it, the first tick was wasted on a token `14 -> 15` nudge, eating into stroke amplitude. Sampling `+100 ms` ahead restored full edge-to-edge travel and gave visually the smoothest motion of all three modes.
- **Every earlier lesson carried over** — nonlinear acceleration, the damping pattern, and edge jitter all apply here too for the best possible feel.

If you have a decent Bluetooth adapter on your PC, this is hands-down the cleanest and most responsive option specifically for the Solace Pro.

---

## 4. Formal Complaint to Lovense

Dear **Lovense** team,

You built great hardware — the **Solace Pro** genuinely moves fast, accurately, and noticeably. But in a real-time context, your **API** feels like it was designed for two scenarios: "click a button on a demo page" and "play a pre-recorded pattern."

Here's the concrete list of things turning game integration into fighting windmills:

| Problem | How it works today | What's actually needed |
|---|---|---|
| **Transport & RTT** | HTTPS via a phone as middleware; latency spikes up to `1.4–1.7 s` | A local low-latency stream (UDP / WebSocket / documented direct USB or BLE profile) with no HTTP middleware (the Windows app and official dongle don't count — nothing says they're mandatory, and the app lags heavily) |
| **`PatternV2` smoothing** | Hard minimum of `step_ms >= 100 ms` | Device-side automatic linear interpolation, since widely spaced patterns simply skip |
| **Jerk-free transitions** | `stopPrevious: 1` hard-cuts the current stroke; `0` builds a queue | A seamless dynamic retargeting mode exposed as an explicit API parameter |
| **`Stroke`** | Nonlinear, opaque `Thrusting` (`0...20`) with no real `mm/s` speed curve | A documented calibration curve `Thrusting -> mm/s` (or `% travel/s`), support for any range, smooth live bound updates without restarting the cycle, and stability at medium/fast tempos |
| **Feedback** | The driver blindly guesses `ref_pos` with formulas | Live telemetry of actual carriage position during `PatternV2` and `Stroke`, or a dedicated position-query call |

**Bottom line:** until the firmware can accept a **target position, duration, and smoothing curve** over a low-latency channel with smooth course changes, every third-party developer is going to keep reinventing S-curves, averaging windows, `SyncTime` workarounds, and magic constants.

---

## 5. A Small Mea Culpa and Constructive Notes for Game Developers

Dear interactive game developers,

Part of the pain honestly belongs to the API, but users still run into rough edges coming from the game side. Even in modes adapted for strokers, my logs keep surfacing real inaccuracies that the driver has to clean up:

1. **Physically brutal timings and mixed patterns.** Logs still turn up very sharp transitions (`Duration: 75–230 ms` for substantial travel) or alternating `470 ms` strokes with `232 ms` double-taps. On an OSR2+ with beefy servos that might fly, but on a consumer stepper-based stroker over Wi-Fi with `80–200 ms` RTT, it's a lottery.
2. **Back-and-forth packets in a single tick.** Firing two opposite commands `0–25 ms` apart is more like tossing requests into a device queue than sending a trajectory. If you expect them to queue up, you at least have to assume some won't finish in time.
3. **Monolithic 3–5 second vectors.** `Duration: 2670` or `5300` on a single `0–1` move dumps onto the driver/firmware the job of inventing what happens during those five seconds given the motor's minimum speed (and without device-side interpolation, it ends up inventing stutters).
4. **No motion semantics.** The protocol only carries `(Position, Duration)` and doesn't tell you whether a move is a slow glide, a sharp hit, or a `120 BPM` rhythm streak — leaving the driver to **guess intent** from a counter of consecutive `~350 ms` commands.

**What would help right away (even inside existing Buttplug):**
- Respect a device's physical minimum `Duration` plus real-world Wi-Fi/BLE latency.
- Avoid opposite endpoints in the same tick. For rhythm streaks, steady tempo and amplitude feel dramatically better — at minimum, expose it as a setting.
- Add expressive motion patterns that match the visuals. Let's be honest: getting `0 -> 0.8 -> 0.5 -> 1` over a long stretch feels a lot better than a plain `0 -> 1`.

---

## 6. Summary & Pitch to Manufacturers / Developers: Bring Me On (Unofficially) for R&D / QA

Addressing product, engineering, and HR teams directly at:
- **Lovense**,
- **Ohdoki Inc. / SweetTech AS (The Handy)**,
- **Triple A Internetshops GmbH / EIS GmbH (Satisfyer)**,
- and other companies building smart strokers, sex machines, and companion apps,

as well as game developers who want to explore tactile experiences in their projects:

If you need someone in an **R&D researcher or hardware/software tester** role — **reach out**. I currently have a day job, so I do this research and tinkering in my free time. Every device and experiment is **self-funded** to help popularize DIY development in the Russian-speaking community (with English translations coming next) — I genuinely believe this is an underrated niche that's becoming more accessible every year.

How I can help you:
- I don't just tap buttons in an app — I **dissect protocols, build motion trajectories, and measure physical speed and latency limits down to the millisecond**
- I turn vague complaints like "jerky / sluggish / off-beat" into concrete, testable hypotheses (from S-curves to coalescing windows and `SyncTime`). Some sites charge money for scripts like these, which keeps device adaptation stuck in an underground niche
- I test on myself and surface real issues across **hardware, firmware, network protocols, and live game integrations** (while also building my own "Hive.0" ecosystem, designed as a **platform for any integration with any device**)
- Most importantly: **limitations users are forced to put up with genuinely drive me crazy.** I won't write "verified, returns 200 OK" in a report. I'll keep digging until the hardware delivers the tactile experience I expect.
  
Got any change?

---

My contacts:
 - [Email](noliki.vr@gmail.com)
 - [Telegram](https://t.me/nthawi)
 - Links to projects, social media, and ways to support are listed in the main project section

---

*This open letter was prepared based on real tests and live logs from the "УЛЕЙ.0" (`HIVE.0`) project. All coincidences are coincidental. Let's make the user experience even better.*
Apologies for the translation; I used a translation tool. In case of any inaccuracies, please refer to the original message
