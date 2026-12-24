# An open letter to developers of intimate toys (using Lovense as an example), haptic devices, and interactive games: how I tried to make a linear actuator get along with reality

[EN](https://github.com/NolikiVR/Hive.0/blob/main/LETTER/LETTER.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/LETTER/LETTER.md)
 
 - **From:** the developer of the "УЛЕЙ.0" (`HIVE.0`) project, UX researcher, and engineer at heart
 - **To:** the engineering team and product management of **Lovense** (and other companies making smart strokers, sex machines, and their own control apps), interactive game dev studios, and Buttplug/Intiface integration modders
 - **Subject:** the anatomy of Lovense Standard API architectural limitations, a chronicle of fighting for every millimeter of travel, complaints about the quality of game patterns, and a collaboration proposal

---

**Disclaimer for fans of corporate stuffiness**
> This letter is written in a freeform style in the genre of an engineering confession and a pseudo-formal complaint. There is no goal to offend anyone here, the goal is to document the real battle experience of a person who bought a **Solace Pro**, connected real games/apps via the **Intiface / Buttplug WebSocket API**, ran into poor device support, then opened the **Lovense Standard API** documentation and spent several weeks methodically fixing and adapting what on paper looks like "just turn it on and everything works". Bottom line: *not simple*

**Bait for those who prefer watching over reading**
> A clear example and comparison was conducted on a special pattern and recorded on video. [Link with timestamp](https://www.youtube.com/watch?v=jKqfowoxnH0&t=82s)

---

## 1. Introduction: expectations vs reality

When you buy a modern linear stroker with claimed support for third-party apps and an open local API, the picture in your head is extremely noble. The game sends a movement vector: "go from point `A` to point `B` in `N` milliseconds". The app translates this vector to the device API. The device smoothly, accurately, and on beat repeats the intended scene

In practice, I got a quest on the level of "a heart transplant through the mouth", there turned out to be plenty of nuances

`SolaceWorker` in my project was planned as the simplest streaming adapter via the **Intiface / Buttplug WebSocket API**, and later, after running into various limitations, to `Lovense Remote` (`https://192-168-XX-XX.lovense.club:30010`) and even to BLE. In the end, it became a device with **three different working connection options** (at ~90% each, no exaggeration, but each is stable in its own way):

1. **HTTP via Lovense Remote** (`SolaceWorker`) - pros: does not require Bluetooth on the PC, but drags along a three-tier command router and compensation for network lags and API limitations
2. **Direct Bluetooth (BLE, `LVS-B12`)** (`SolaceBleWorker`) - custom 10-hertz interpolation with a one-tick lookahead, bypassing the smartphone and HTTPS layer, which similarly performs improvements on movement patterns
3. **Built-in `intiface-engine` (Buttplug WebSocket)** - both **Solace Pro** and **all other vibrating/rotating devices** work through it. I intentionally left regular vibration exclusively on the Intiface side: manually parsing and maintaining the entire huge library of third-party BLE protocols makes no sense. Thank you for their work

And the HTTP adapter for Solace Pro itself managed to turn into a full-fledged trajectory planner thousands of lines long:

- a three-tier command router (`Function Stroke` / `PatternV2 InitPlay` / direct `Position`)
- network clock compensation via `PatternV2 SyncTime`
- suppression of background `GetToys` during active gameplay so battery polling does not inject latency spikes
- a modified S-curve (minimum jerk per **Flash & Hogan, 1985**)
- an interactive graphical editor for the decay curve on long commands
- dynamic `Thrusting` calculation based on game speed
- fast packet coalescing
- a command frequency detector (entering continuous `Function Stroke` on a series of fast strokes)
- stochastic edge delta for a "living" feel of variation between identical commands (and disabling delta on short intervals `<= 50`)

**A good chunk of this code should never have existed at all.** It appeared as a series of compromises between API limitations, motor physics, and rough edges in how games send commands. These methods are not final - they will be refined as needed or as protocols change

<img width="1177" height="688" alt="интерфейс УЛЕЙ.0" src="https://github.com/user-attachments/assets/b7c3b23d-1f57-43c7-9d24-a751f0d09299" />

---

## 3. Three connection options, limitations, and how I worked around them

Below is a full breakdown of what I found during development and live runs, step by step from the first launch to the current state. The items are not in chronological order, but grouped by method

### 3.0. Intiface / Buttplug WebSocket API (and console `intiface-engine`)

At the start, this idea seemed like a dead end to me, largely because I initially tried the wrong modes and ran into the BLE built into my motherboard. Later it turned out that with the built-in console `intiface-engine` everything works, the games just did not like the device format I was giving them

The result was that strokers were treated as vibrators, and commands were processed incorrectly. 0 - was supposed to be a command to go to point zero, and I was passing it as stopping movement

After fixing the parameters and forwarding the real `duration_ms`, separating stroker and vibrator logic, and adding a `100 ms` pause, this method came alive in a whole new way. It started working, but still not the way I wanted and expected, there were smooth constant movements that the game did not intend, so I started looking for other methods. At the same time, **all vibrating and rotating devices still connect only through Intiface** - this way the project gets support for a huge hardware base without having to manually rewrite and parse the entire protocol library

---

### 3.1. HTTP mode: direct `Position`

**What I ran into:**  
At the start the task was trivial: I get a value and send `{"command": "Position", "value": "..."}`. Does it work? Well yes. Can you control a full game stream like that? Nope. `Position` knows nothing about transition duration (`Duration`) and just bolts toward the target from the current position. Sometimes this is pretty creepy, since it bangs against the walls, and the sensations are rather peculiar. On medium and slow strokes this produces either stepping or jerks, and frequent sending turns the movement into a monotonous maximum (even if a `0-50` command is sent at `350 ms`, it still flies at full power - probably a firmware quirk or protection). Trying to work around it with a `Position` loop over an array of points ran into network delays and motor spin-up

**How I fought it:**  
I left direct `Position` only as a specialized tool:
- for single quick impulses when a pair of points has not yet been gathered for `Stroke`
- for games that send up and down **at once** in a single tick (the **"Use Position for fast games"** option with a strict `<= 25 ms` window so as not to break normal separate commands)
- inside an already running `PatternV2` rhythm I try not to interrupt it with raw `Position` on short inserts (`>= 180 ms`), so as not to break `offsetTime` synchronization

---

### 3.2. `PatternV2 InitPlay`

**What I ran into:**
To independently create a real trajectory over time, I had to switch to `PatternV2 InitPlay`. But two limitations immediately appeared here:
1. **Minimum grid step - `100 ms`.** Anything smaller turns into actuator twitching due to startup inertia. This imposed hard rounding on any short strokes: `Duration: 350 ms` gets rounded up to `400 ms` + final hold point = `500 ms`
2. **`stopPrevious` queue policy.** If you set `stopPrevious: 0`, commands start piling up and the actuator smoothly falls out of date. If you set `stopPrevious: 1` (which is generally correct), then on frequent delivery (`350 ms`) the new command **cuts off the previous one halfway**, before it has even reached the target, causing a sharp jerk
3. **Last point bug** When stitching steps into a single `PatternV2`, it did not finish executing, stopping on the second-to-last step, after which the actuator tried to teleport in 0 ms to the starting point of the next pattern

**How I fought it:**
- Locked in `step >= 100 ms` and `stopPrevious: 1`
- Refined the logic inside the pattern builder, added a hold point at the end, and ported the **one-tick lookahead** from the BLE driver so as not to waste `ts: 0` standing still
- Limited the wait buffer to the **last 2**, so that after a network hiccup the actuator does not play back a batch of stale commands retroactively

---

### 3.3. Network, phone as a relay, and fluctuating RTT

**What I ran into:**  
The whole setup does not work directly over USB/BLE, but through **Lovense Remote** on a smartphone over local HTTPS (the Windows app works terribly on my PC, every button causes a 2-second stutter, plus the Bluetooth on my motherboard is weak). In real logs, average response jumped from `60 ms` to `160 ms`, and during congestion spikes of **`240 ms`**, **`420 ms`**, **`1440 ms`**, and even **`1780 ms`** came in. Plus, as it turned out later, background `GetToys` polling, which I had added to get the battery level, was contributing its own share, polling right in the middle of active commands

When a single synchronous HTTP request hangs for a second and a half, any rhythm turns into a pumpkin. At first I tried to compensate for this with manual and automatic lookahead, subtracting time directly from the trajectory

**How I fought it:**
- Switched to the built-in **`PatternV2 SyncTime`** (every 10 seconds the clock offset is measured and passed as `offsetTime`, in my tests consistently `61-63 ms`)
- Disabled `GetToys` polling during active gameplay (returns after 3 seconds of idle time)
- Removed unnecessary lookahead fields and send intervals from settings, switching completely to automatic calculation
- This evened out baseline synchronization, but `1.4-1.7 s` spikes in the smartphone's HTTP stack cannot be cured on the PC side

---

### 3.4. Physical speed floor, S-curve, and delta

**What I ran into:**  
In practice, the Solace Pro showed a hard lower speed limit in `PatternV2`: about **`10%` per `100 ms`** (meaning a full `0-100` pass fit into `1000 ms`). If you pass a slower straight line, the actuator starts moving in jerks and stalling

On top of that, a purely linear trajectory feels clunky and unnatural, especially on reversals at the endpoints. I am not a robosexual, so I decided to "humanize" the movement

**How I fought it:**
- Introduced **nonlinear acceleration** based on the minimum-jerk model (**Flash & Hogan, 1985**, which I found during research): a hybrid of `50%` linear + `50%` cosine S-curve to remove dead spots at 0-1% on the edges, while keeping a soft start and smooth deceleration. Thank goodness neural networks exist and made it possible to implement this
- Added **delta** (a small random restriction of the edges within the lower and upper bounds) so that long repetitions do not feel like a factory machine

---

### 3.5. Long strokes (`2.6-5.3 s`) and the birth of the graphical curve editor

**What I ran into:**  
What to do when a game sends a single `0-1` vector with `Duration: 2600` or `Duration: 5300`?  
If you just stretch the movement out, you hit the speed floor and get stepped motor motion. If you run it back and forth across the full amplitude, that does not match the expectation of a single pass

**How I fought it:**
- Came up with a **decay pattern**: instead of a boring one-way trip, the actuator moves to the target and gradually decays (for example `0, 100, 40, 100, 80, 100, 90, 100`), fitting into the allotted timer
- Realized that configuring this pattern as text is impossible, and moved it into an **interactive graph** with presets ("Straight" `0-100` for those who do not want bounces, and "Decay")
- After several bugs with fast bounces on medium strokes (`1.1-1.5 s`), tightened the activation threshold: the decay pattern only triggers when total duration is `>= 2000 ms` and each segment gets at least `450 ms`
---

### 3.6. `Function Stroke`: salvation from DDoS and a new swamp

**What I ran into:**  
When games start dumping short commands, `PatternV2` chokes. The only official way to take load off the API and get smooth movements is the v1 `Function` command with the string `Stroke:min-max,Thrusting:N`.

And here a whole bouquet of surprises popped up:
1. **`Stroke` requires `Thrusting`**, and the working range is not `0` to `20`, but actually **`2...20`** (`1` barely moves or twitches)
2. **Minimum movement window - `20`.** Any `Stroke` with a difference `max - min < 20` is silently ignored by the API
3. **`Thrusting:20` is not the absolute maximum linear stroke speed.** By my measurements over 1 second, `Thrusting:20` makes a cycle roughly **20% slower** than a direct positional move
4. **You cannot set less than 1 second!**, `timeSec: 1` causes pauses at the seams
5. **Freezes on medium series.** In my tests, `Function Stroke:50-100,Thrusting:10` on a `350 ms` series twice in a row put Lovense Remote into a stupor for about 5 seconds
6. **False `Function Stop` on a timeout that is too short** cut off movement right in the middle of small pauses between series

**How I fought it:**
- Switched to **`timeSec: 0`** (continuous operation) + explicit **`Function Stop`** on exit with a `0.70 s` timeout
- Introduced dynamic **`Thrusting` (`2...20`)** calculation via smoothed game speed (`EMA`) across a pair of commands
- Tweaked the entry threshold for `Stroke`: we only drop into it on a truly fast series (5 strokes in a row `<= 300 ms`), while `350 ms` and slower travel calmly and without freezes via `Position` or `PatternV2`

---

### 3.7. Direct Bluetooth (`LVS-B12`, without Lovense Remote)

Eventually, digging through open community work, I added a separate direct BLE driver (`SolaceBleWorker` on `bleak`) with the `FSetSite:<0-100>;` command. And here some interesting physics came to light:

- **Minimum comfortable step - `10 Hz` (`100 ms`)** Trying to push the frequency up to `25 Hz` (`40 ms`) only choked the motor: on short intervals it barely had time to spin up, whereas an honest 100 ms was basically satisfactory
- **One-tick lookahead.** Without it, the first tick was wasted on a symbolic `14 -> 15` shift, eating into the amplitude. Shifting sampling `+100 ms` forward restored honest edge-to-edge travel and visually gave **the smoothest performance of all three modes**
- **All lessons from previous protocols were taken into account**, meaning nonlinear acceleration, the decay pattern, and the limiter delta are applied for the best experience

If you have a decent Bluetooth adapter on your PC, this is the smoothest and most responsive option specifically for the Solace Pro

---

## 4. Official complaint to Lovense

Dear **Lovense** team,

You made great hardware - the **Solace Pro** genuinely knows how to move fast, accurately, and noticeably. But your **API** in a real-time context feels like it was adapted only for the app or undemanding streamers: there the pattern gets smoothed, there are strict limits, and responsibility for pattern smoothness is dumped onto the user
Here is the concrete list of things that turn game integration into fighting windmills:

| Problem | How it looks now | What is actually needed |
|---|---|---|
| **Transport and RTT** | HTTPS through a phone as a relay; response spikes up to `1.4-1.7 s` | A local low-latency stream (UDP / WebSocket / direct USB or BLE profile) without an intermediate HTTP stack (the Windows app and official dongle do not count, nowhere does it say it is mandatory, and the app lags badly anyway) |
| **`PatternV2` smoothing** | Hard minimum `step_ms >= 100 ms` | Support for automatic linear distribution at the device level, since patterns with large duration gaps simply skip |
| **Jerk-free switching** | `stopPrevious: 1` hard-cuts the current stroke. `0` piles up a queue | A mode allowing seamless dynamic overriding of the start via a separate API parameter |
| **`Stroke`** | Nonlinear and unintuitive `Thrusting` (`0...20`), no real `mm/s` speed table | A transparent calibration curve `Thrusting -> mm/s` (or `% stroke/s`), support for any ranges, smooth boundary updates without restarting the cycle, and stable operation at medium/fast tempos |
| **Feedback** | The driver blindly guesses `ref_pos` using formulas | Telemetry of the actual current carriage position while executing `PatternV2` and `Stroke`, or a separate procedure to get the current position |

**Conclusions:** until the firmware can accept a **target position, time, and smoothing curve** over a low-latency channel with smooth course changes, every third-party developer will keep reinventing handlers with S-curves, averaging windows, `SyncTime` hacks, and magic variables

---

## 5. Minor remarks and constructive complaints to game developers

Dear interactive game authors,

Part of the pain honestly belongs to the API, but the second half you deliver to the user yourselves. Even in scripts adapted for strokers, logs regularly surface very real jumps that then have to be sorted out on the third intermediate side (hardware cannot do it, game demands it):

1. **Physically tough timings and mixed patterns.** Logs still contain very sharp transitions (`Duration: 75-230 ms` for a noticeable stroke) or alternating `470 ms` with double `232 ms` inserts. On an OSR2+ with powerful servos that might work, but on a regular stroker with a stepper motor over Wi-Fi with `80-200 ms` RTT, that is already a lottery
3. **"There-and-back" packets in one tick.** Sending two opposite commands `0-25 ms` apart is more of a dump into the device queue than a meaningful trajectory. If commands are expected to queue up, you need to account for the fact that at minimum some of them will not have time to execute
4. **Monolithic 3-5 second vectors.** `Duration: 2670` or `5300` on a single `0-1` stroke dumps the job onto the driver/firmware of figuring out what exactly happens during those five seconds given the minimum motor speed (what it comes up with is jerks due to low speed, and the official API cannot do linear distribution)
5. **Lack of movement semantics.** The protocol only knows `(Position, Duration)` and does not hint whether it is a smooth glide, a short thrust, or a `120 BPM` rhythm series - so the driver has to **guess the game's intent** from a counter of several `~350 ms` commands in a row

**What can be done even better (even within the existing Buttplug):**
- Account for the device's physical minimum in `Duration` and Wi-Fi/BLE network latency on real hardware
- Avoid opposite endpoints in the same tick. For rhythm series, a stable tempo and amplitude feel orders of magnitude better. At least add a corresponding toggle in the settings
- Play around with patterns in your games, giving feedback that matches the visuals. Admit it, it would be nicer to get 0-0.8-0.5-1 over a long distance than a boring 0-1

---

## 6. Summary and appeal to manufacturers / developers: hire me unofficially for R&D / QA

I am addressing product, engineering, and HR teams directly:
- **Lovense**,
- **Ohdoki Inc. / SweetTech AS (The Handy)**,
- **Triple A Internetshops GmbH / EIS GmbH (Satisfyer)**,
- and other companies making smart strokers, sex machines, and their own control apps

As well as game developers who would like to research and explore integrating haptic experiences into their projects

If you need someone for the role of **R&D researcher or product / software tester** - **write to me**. I am currently employed, but I do research and tech in my free time. All device purchases and research are funded out of **my own pocket** to popularize DIY development among the Russian-speaking audience (and in the future with translations for English speakers), and I believe this is a very underrated niche that with the current pace of technology is becoming more and more accessible

How I can be useful to you:
- I care about quality results, not fast ones - I **take apart protocols, build motion trajectories, measure physical limits of speed and response in milliseconds**
- I try to translate the feeling of "jerky / sluggish / off-beat" into concrete, testable hypotheses and patterns (from S-curves to coalescing windows and `SyncTime`). Some sites charge money for such scripts, which keeps device adaptation stuck in an "underground" niche
- I experiment on myself and bring up issues of **hardware, firmware, network protocols, and real game integrations** (and I am also building my own "УЛЕЙ.0" ecosystem, planned as a **platform for any integrations of any haptic devices**)
- And most importantly: **I am genuinely infuriated by the limitations users are forced to put up with**. I will not write in a report "tested, command returns 200 OK". I will push until the hardware starts giving the haptic experience I expect, if it is within my power

Got any change?

---

My contact details:
 - [Email](noliki.vr@gmail.com)
 - [Telegram](https://t.me/nthawi)
 - Links to projects, social networks, and ways to support are listed in the main project block

---

*This open letter was prepared based on the results of real tests and live logs from the "УЛЕЙ.0" (`HIVE.0`) project. Any coincidences are accidental. Let's make the user experience even better*

The original was written in Russian; in case of any inaccuracies, please refer to the original
