# An open letter to developers of intimate toys (using Lovense as an example), haptic devices, and interactive games: how I tried to make a linear actuator get along with reality

[EN](https://github.com/NolikiVR/Hive.0/blob/main/LETTER/LETTER.en.md) | [RU](https://github.com/NolikiVR/Hive.0/blob/main/LETTER/LETTER.md)
 
 - **From:** the developer of the "УЛЕЙ.0" (`HIVE.0`) project, UX researcher, and engineer at heart
 - **To:** the engineering team and product management of **Lovense** (and other companies making smart strokers, sex machines, and their own control apps), interactive game dev studios, and Buttplug/Intiface integration modders
 - **Subject:** the anatomy of Lovense Standard API architectural limitations, a chronicle of fighting for every millimeter of travel, complaints about the quality of game patterns, and a collaboration proposal

---

**A Disclaimer for Fans of Corporate Stiff-Neckedness**
> This letter is written in a free-form style—an ode to time well (or perhaps not so well) spent, and an attempt to bridge the gap between two separate camps. My goal is not to offend anyone, but rather to document my own experience: I bought **Solace Pro**, set everything up, ran into limitations on both sides, and then spent several weeks methodically fixing and adapting what, on paper, was supposed to be a "plug-and-play" solution. The bottom line: it’s *not* just 

**Bait for those who prefer watching over reading**
> A clear example and comparison was conducted on a special pattern and recorded on video. [Link with timestamp](https://www.youtube.com/watch?v=jKqfowoxnH0&t=82s)

---


## 1. Vvedeniye: narushennyye ozhidaniya Kogda vy pokupayete lineynyy stroker s zayavlennoy podderzhkoy storonnikh prilozheniy i otkrytym lokal'nym API, vy predstavlyayete sebe obychno sleduyushcheye: igra prisylayet vektor dvizheniya - "poyezzhay iz tochki `A` v tochku `B` za `N` millisekund". Prilozheniye perekladyvayet etot vektor na API ustroystva. Ustroystvo plavno, tochno povtoryayet zadumannuyu stsenu Na praktike ya poluchil krolich'yu noru iz ogranicheniy v popytkakh sdelat' chtoby vse pravil'no rabotalo. Nyuansov okazalos' prilichno `SolaceWorker` v moyem proyekte planirovalsya kak prosteyshiy potokovyy adapter cherez Intiface, a posle, stolknuvshis' s ogranicheniyami, k `Lovense Remote` i dazhe na BLE. Po itogu on stal ustroystvom na **trekh razlichnykh rabochikh variantakh podklyucheniya** (na ~90% kazhdyy, no kazhdyy stabilen po svoyemu): 1. **HTTP cherez Lovense Remote** (`SolaceWorker`) - iz plyusov: ne trebuyet Bluetooth na PK, no tyanet za soboy trekhurovnevyy router komand i kompensatsiyu setevykh lagov i ogranicheniy API 2. **Pryamoy Bluetooth** (`SolaceBleWorker`) - sobstvennaya 10-gertsovaya interpolyatsiya s uprezhdeniyem na odin tik, minuya smartfon i HTTPS-prosloyku, kotoryy analogichno vypolnyayet uluchsheniya v patternakh dvizheniya 3. **Vstroyennyy `intiface-engine`** - cherez nego rabotayut i **Solace Pro**, i **vse ostal'nyye vibriruyushchiye/vrashchayushchiyesya ustroystva**. Obychnuyu vibratsiyu ya soznatel'no ostavil isklyuchitel'no na storone Intiface: parsit' i podderzhivat' vruchnuyu vsyu ogromnuyu biblioteku chuzhikh BLE-protokolov ne imeyet nikakogo smysla. Spasibo za ikh rabotu A sam HTTP-adapter dlya Solace Pro uspel prevratit'sya v polnotsennyy planirovshchik trayektoriy: - trekhurovnevyy router komand (`Function Stroke` / `PatternV2 InitPlay` / pryamoy `Position`) - kompensatsiya zaderzhke `PatternV2 SyncTime` - modifitsirovannaya S-krivaya - interaktivnyy graficheskiy redaktor krivoy ugasaniya dlya dlinnykh komand - dinamicheskiy raschet `Thrusting` po skorosti igry - koalestsentsiya bystrykh paketov - detektor chastoty komand (vkhod v nepreryvnyy `Function Stroke` na serii bystrykh khodov) - del'ta krayev dlya "zhivogo" oshchushcheniya raznosti odinakovykh komand **Dobraya chast' etogo koda voobshche ne dolzhna byla sushchestvovat'.** Ona poyavilas' kak seriya kompromissov mezhdu ogranicheniyami API, fizikoy motora i v tom, kak igry otpravlyayut komandy. Dannyye metody ne konechnyye - oni budut dorabatyvat'sya po mere neobkhodimosti ili izmeneniy v protokolakh <img width="1177" height="688" alt="interfeys ULEY.0" src="https://github.com/user-attachments/assets/b7c3b23d-1f57-43c7-9d24-a751f0d09299" /> --- ## 3. Tri varianta podklyucheniyai i problemy s nimi Nizhe polnyy razbor togo, chto ya nashel v protsesse razrabotki i zhivykh progonov, po shagam ot pervogo zapuska do tekushchego sostoyaniya. Punkty nakhodyatsya ne v khronologicheskom poryadke, a sgruppirovany po metodam ### 3.0. Intiface / Buttplug WebSocket API (i konsol'nyy `intiface-engine`) Na starte eta ideya pokazalas' mne tupikovoy, vo mnogom potomu, chto ya snachala proboval ne te rezhimy i upersya v vstroyennyy v materinskuyu platu BLE. Pozzhe okazalos', chto so vstroyennym konsol'nym `intiface-engine` vse rabotayet, prosto igry ne ustraival format ustroystv kotoryye ya im otdaval Itogom bylo to chto strokery schitalis' vibratorami, i neverno obrabatyvalis' kommandy. 0 - dolzhna byla byt' komandoy idti v tochku nol', a ya peredaval kak ostanovku dvizheniya Posle pochinki parametrov i probrosa real'nogo `duration_ms`, razdeleniya logiki strokerov i vibratorov, i zakladki `100 ms` pauzy etot sposob zaigral novymi kraskami. Stalo rabotat', no vse yeshche ne tak kak ya khotle i ozhidal, byli plavnyye postoyannyye dvizheniya kotoryye ne zakladyvala igra, tak chto ya nachal iskat' drugiye metody. Pri etom **vse vibriruyushchiye i vrashchayushchiyesya ustroystva po-prezhnemu podklyuchayutsya tol'ko cherez Intiface** - tak proyekt poluchayet podderzhku ogromnoy bazy zheleza bez neobkhodimosti vruchnuyu perepisyvat' i parsit' vsyu biblioteku protokolov --- ### 3.1. HTTP-rezhim: pryamoy `Position` **S chem stolknulsya:** Na starte zadacha byla banal'noy: poluchayu znacheniye i shlyu `{"command": "Position", "value": "..."}`. Rabotayet? Nu da. Upravlyat' tak polnotsennym igrovym potokom? Nea. `Position` ne znayet o dlitel'nosti perekhoda (`Duration`) i prosto sryvayetsya k tseli s tekushchey pozitsii. Inogda eto dovol'no zhutko, tak kak on b'yetsya o stenki, da i oshchushcheniya spetsificheskiye. Na srednikh i medlennykh khodakh eto dayet libo stupen'ki, libo ryvki, a chastaya otpravka prevrashchayet dvizheniye v monotonnyy maksimum (dazhe yesli otpravlyayetsya s `350 ms` komanda `0-50`, on vse ravno letit na vsyu moshch' - veroyatno, osobennost' proshivki ili zashchita). Popytka obkhoda tsiklom `Position` po massivu tochek upiralas' v setevyye zaderzhki i razgon motora **Kak borolsya:** Ostavil pryamoy `Position` tol'ko kak spetsializirovannyy instrument: - dlya odinochnykh bystrykh impul'sov, kogda dlya `Stroke` yeshcho ne nabralas' para tochek - dlya igr, kotoryye prisylayut vverkh i vniz **razom** v odnom tike (optsiya **"Ispol'zovat' Position dlya bystrykh igr"** s zhostkim oknom `<= 25 ms`, chtoby ne lomat' obychnyye razdel'nyye komandy) - vnutri uzhe i
5 000
## 1. Introduction: Shattered Expectations

When you purchase a linear stroker that claims to support third-party applications and features an open local API, you generally expect the following: a game sends a motion vector—"move from point `A` to point `B` in `N` milliseconds"—which the application then relays to the device's API. The device should then smoothly and precisely replicate the intended action.

In practice, however, trying to get everything to work correctly turned into a rabbit hole of limitations. There were far more nuances than anticipated.

In my project, `SolaceWorker` was initially intended to be a simple streaming adapter using Intiface. But, after running into various constraints, it evolved to support `Lovense Remote` and even direct Bluetooth (BLE) connections. Ultimately, it became a system capable of operating via **three distinct connection methods** (each about 90% complete, yet each stable in its own way):

1. **HTTP via Lovense Remote** (`SolaceWorker`) — The advantage here is that it doesn't require Bluetooth on the PC; however, it introduces a three-tier command routing layer and necessitates compensation for network latency and API limitations.
2. **Direct Bluetooth** (`SolaceBleWorker`) — This utilizes a custom 10Hz interpolation algorithm with one-tick look-ahead. It bypasses both the smartphone and the HTTPS middleware, while also enhancing the motion patterns.
3. **Integrated `intiface-engine`** — This handles both the **Solace Pro** and a wide range of other vibrating or rotating devices. I deliberately left standard vibration functionality entirely to Intiface; manually parsing and maintaining a massive library of proprietary BLE protocols would be entirely impractical. Thanks for their work.

The HTTP adapter for the Solace Pro has evolved into a full-fledged trajectory planner, featuring:

- A three-level command router (`Function Stroke` / `PatternV2 InitPlay` / direct `Position`)
- Latency compensation via `PatternV2 SyncTime`
- A modified S-curve
- An interactive graphical editor for fade-out curves used in long-duration commands
- Dynamic `Thrusting` calculation based on game speed
- Coalescence of rapid-fire packets
- A command frequency detector (triggering a continuous `Function Stroke` during a sequence of rapid inputs)
- Edge-delta adjustments to provide a "natural" feel when repeating identical commands

**A significant portion of this code arguably shouldn't have needed to exist at all.** It emerged as a series of compromises—balancing API limitations, motor physics, and the specific ways in which games issue commands. These methods are not final; they will continue to be refined as requirements evolve or protocols change.

<img width="1177" height="688" alt="ULEY.0 interface" src="https://github.com/user-attachments/assets/b7c3b23d-1f57-43c7-9d24-a751f0d09299" />

---

## 3. Three Connection Methods and Their Associated Challenges

Below is a comprehensive breakdown of my findings during development and live testing, covering the journey from the initial launch to the current state. The points are not presented chronologically, but rather grouped by connection method.

### 3.0. Intiface / Buttplug WebSocket API (and the console-based `intiface-engine`)

Initially, this approach seemed like a dead end—largely because I was testing the wrong modes and struggling with the motherboard’s built-in BLE. It turned out that everything actually worked fine with the `intiface-engine` console app; the issue was simply that the games didn't like the device format I was presenting to them.

As a result, strokers were being misidentified as vibrators, leading to incorrect command handling. For instance, a command to move to position "0" was being interpreted as a "stop" command instead.

After fixing the parameters, correctly passing the `duration_ms` value, separating the logic for strokers and vibrators, and introducing a 100ms pause, this method finally started to show real potential. It worked, but not quite as I had hoped or expected—there were persistent, fluid movements that the game hadn't actually triggered—so I began looking for alternatives. That said, all vibrating and rotating devices are still connected exclusively via Intiface; this allows the project to support a vast array of hardware without the need to manually rewrite or parse an entire library of device protocols.

---

### 3.1. HTTP Mode: Direct `Position`

**The Challenge:**
Initially, the task seemed straightforward: receive a value and send `{"command": "Position", "value": "..."}`. Does it work? Sure. Is it suitable for controlling a full-fledged interactive gaming stream? Definitely not. The `Position` command has no concept of transition duration (`Duration`); it simply rushes toward the target from its current position. This can be quite jarring—the device might slam into its physical limits, and the tactile feedback feels unnatural. At medium or slow speeds, this results in either "stair-stepping" (stuttery, incremental movement) or sudden jerks. Furthermore, sending these commands frequently causes the motion to max out—even if you send a command like `0–50` over a 350ms interval, the device still moves at full speed (likely due to firmware behavior or a built-in safety mechanism). Attempting to iterate through an array of points using `Position` proved ineffective due to network latency and the motor's acceleration characteristics.

**The Solution:**
I relegated the direct `Position` command to specific, specialized use cases:
- For single, rapid pulses—instances where there aren't enough data points yet to construct a proper `Stroke`.
- For games that send "up" and "down" commands simultaneously within a single tick (implemented via an **"Use Position for fast-paced games"** option, with a strict threshold of `<= 25ms` to avoid interfering with standard, discrete commands).
- During an active `PatternV2` rhythm, I avoid interrupting the sequence with raw `Position` commands (for intervals `>= 180ms`) to prevent breaking the `offsetTime` synchronization.

---

### 3.2. `PatternV2 InitPlay`

**The Challenge:**
To generate a realistic, time-based motion trajectory, I had to switch to using `PatternV2 InitPlay`. However, two immediate limitations arose:
1. **Minimum grid step: `100 ms`.** Anything shorter causes the actuator to jerk due to its initial inertia. This imposed strict rounding on any short movements: a `Duration` of `350 ms` is rounded up to `400 ms`, plus a final hold point, resulting in a total of `500 ms`.
2. **`stopPrevious` queue policy.** If `stopPrevious` is set to `0`, commands accumulate, and the actuator’s state becomes outdated. If it is set to `1` (which is generally the correct approach), a new command issued frequently (e.g., every `350 ms`) will **interrupt the previous command mid-motion**—before it reaches its target—causing a sharp, sudden jerk.
3. **Final point error.** When chaining steps into a single `PatternV2`, the sequence would fail to complete, stopping at the penultimate step; the actuator would then attempt to "teleport" (in `0 ms`) to the starting point of the next pattern.

**My solution:**
- Enforced a minimum step duration of `100 ms` and set `stopPrevious` to `1`.
- Refined the pattern-builder logic by adding a hold point at the end and shifting the **one-tick look-ahead** (previously handled by the BLE driver) into the builder itself, ensuring no time (`ts: 0`) is wasted while the actuator is stationary.
- Limited the command buffer to the **2 most recent entries** to prevent the actuator from executing a backlog of stale commands following a network lag or interruption.

---

### 3.3. The Smartphone as an Intermediary and the Issue of Network Latency

**The Problem:**
The entire setup does not communicate directly via USB/BLE; instead, it routes through the **Lovense Remote** app on a smartphone using local HTTPS. (The Windows version of the app performs extremely poorly on my PC—every button press causes a 2-second stutter—and the Bluetooth adapter on my motherboard is quite weak.) In actual logs, the average response time fluctuated between `60 ms` and `160 ms`, with spikes reaching **`240 ms`** or even **`1780 ms`** during periods of congestion. Furthermore, a background `GetToys` polling process—which I had implemented to monitor battery levels—was interfering by triggering requests right in the middle of active command sequences.

When a single synchronous HTTP request hangs for 1.5 seconds, any sense of immersion is completely lost (compounded by the fact that the action then "jumps" abruptly to its intended state). Initially, I attempted to compensate for this using both manual and automatic "look-ahead" (anticipation) logic, subtracting the latency directly from the trajectory.

**The Solution:**
- Switched to the built-in **`PatternV2 SyncTime`** mechanism (which measures clock drift every 10 seconds and transmits an `offsetTime` value—consistently measured at `61–63 ms` in my tests).
- Disabled `GetToys` polling during active gameplay (it resumes automatically after 3 seconds of inactivity).
- Removed redundant anticipation settings and manual transmission intervals, shifting entirely to an automated calculation method.
- While this stabilized the baseline synchronization, it is impossible to resolve the 1.4–1.7 second HTTP-stack spikes occurring on the smartphone side from the PC.

---

### 3.4. Physical Speed ​​Floor, S-Curve, and Delta

**The Challenge:**
In practice, the Solace Pro exhibited a hard lower speed limit within `PatternV2`: approximately **`10%` per `100 ms`** (meaning a full `0–100` stroke would take `1000 ms`). Attempting to execute a slower, purely linear movement caused the actuator to jerk and get stuck.

Furthermore, a strictly linear trajectory feels clunky and unnatural, especially during reversals at the endpoints. Since I’m not a "robot-fetishist," I decided to make the movement feel more "human."

**The Solution:**
- I implemented **non-linear acceleration** based on the "minimum-jerk" model (**Flash & Hogan, 1985**—a discovery made during my research). It’s a hybrid—`50%` linear and `50%` cosine-based S-curve—designed to eliminate the "dead zones" (0–1%) at the extremes while ensuring smooth acceleration and deceleration. (Thank goodness for neural networks; they made implementing this possible!)
- I added a **"delta"**—a small, randomized constraint applied to the endpoints (within the defined lower and upper bounds)—so that long, repetitive sequences don’t feel like a rigid, mechanical machine.

---

### 3.5. Long-Duration Strokes (`2.6–5.3 s`) and the Creation of a Graphical Curve Editor

**The Challenge:**
How should the system handle a single `0–1` vector with a duration of `2600 ms` or `5300 ms`?
If you simply stretch the movement, you hit that speed floor, resulting in jerky, "stepped" motor motion. Moving back and forth repeatedly contradicts the expectation of a single, clean stroke.

**How ​​I addressed this:**
- I devised a **damping pattern**: instead of simply sending the actuator in one direction, it moves toward the target while gradually dampening its intensity (e.g., `0, 100, 40, 100, 80, 100, 90, 100`), all while staying within the allotted timer.
- After encountering several bugs involving rapid "bouncing" during medium-length strokes (`1.1–1.5s`), I tightened the activation threshold: the damping pattern now only triggers when the total duration is `>= 2000ms` and each individual segment lasts at least `450ms`.
---

### 3.6. `Function Stroke`: a fix for "DDoS-ing" (overloading) and a new quagmire

**The challenge:**
When games began flooding the system with short, rapid-fire commands, `PatternV2` would get overwhelmed. The only standard way to reduce the load on the API while ensuring smooth motion is to use the v1 `Function` command with the string `Stroke:min-max,Thrusting:N`. And here, a whole bunch of surprises emerged:
1. **`Stroke` requires `Thrusting`**; furthermore, the effective range isn't `0` to `20`, but rather **`2...20`** (at `1`, it barely moves or just twitches).
2. **The minimum movement window is `20`.** The API silently ignores any `Stroke` command where the difference between `max` and `min` is less than `20`.
3. **`Thrusting:20` is not the absolute maximum linear speed.** Based on my measurements, a cycle at `Thrusting:20` takes about 20% longer than a direct positional move.
4. **You cannot set a duration of less than 1 second!** Using `timeSec: 1` introduces pauses at the transition points.
5. **Freezing during medium-speed sequences.** In my tests, a command like `Function Stroke:50-100, Thrusting:10`—when applied to a sequence with a 350ms interval—caused the Lovense Remote app to freeze for about 5 seconds, twice in a row.
6. **Spurious `Function Stop` commands**—triggered by a timeout that was too short—would cut off movement right in the middle of the brief pauses between sequences.

**How ​​I addressed this:**
- Switched to **`timeSec: 0`** (continuous operation) combined with an explicit **`Function Stop`** command, triggered after a timeout of `0.70s`.
- Implemented a dynamic calculation for **`Thrusting` (`2...20`)** based on a smoothed (EMA) version of the gameplay speed, derived from a rolling window of commands.
- Adjusted the threshold for triggering `Stroke`: it now only activates during genuinely fast sequences (5 consecutive strokes at `<= 300ms` intervals). Sequences with intervals of `350ms` or longer are handled via `Position` or `PatternV2`, which ensures smooth operation without any freezing.
---

### 3.7. Direct Bluetooth (`LVS-B12`, without Lovense Remote)

After analyzing the community’s open-source developments, I added a dedicated direct BLE driver (`SolaceBleWorker` based on `bleak`) that utilizes the `FSetSite:<0-100>;` command. This finally delivered the responsive control I was looking for:

- **Minimum comfortable step: `10 Hz` (`100 ms`).** Attempting to increase the frequency to `25 Hz` (`40 ms`) only choked the motor; it barely had time to spin up during such short intervals. A solid 100 ms, however, proved quite effective.
- **One-tick look-ahead.** Without this, the first tick would be "wasted" on a marginal shift (e.g., from `14` to `15`), which effectively reduced the amplitude. Shifting the sample window forward by `100 ms` restored the full range of motion—from one extreme to the other—and resulted in the **smoothest operation of all three modes.**
- **All refinements from previous protocols have been incorporated,** including non-linear acceleration, damping patterns, and limiter delta adjustments, all to ensure the best possible user experience.

If your PC is equipped with a reliable Bluetooth adapter, this is the smoothest and most responsive option specifically for the Solace Pro.

---

## 4. Formal Grievance Addressed to Lovense

Dear **Lovense** team,

You have created excellent hardware—the **Solace Pro** is a truly high-quality product. However, in a real-time context, your **API** feels as though it were designed exclusively for a mobile app or casual streamers: patterns are subjected to smoothing, there are rigid limitations, and the responsibility for ensuring smooth pattern execution is shifted entirely onto the user.
Here is a specific list of issues that turn game integration into an unnecessarily arduous ordeal:

| Issue | Current State | What Is Actually Needed |
|---|---|---|
| **Transport & RTT** | HTTPS routed through a phone; latency spikes reaching `1.4–1.7s` | A low-latency local stream (UDP / WebSocket / direct USB or BLE profile) that bypasses the HTTP stack (The Windows app and official dongle don’t count—there’s no indication that the latter is mandatory, and the app itself is highly laggy) |
| **`PatternV2` Smoothing** | A hard minimum of `step_ms >= 100ms` | Support for automatic linear interpolation at the device level, as patterns with long intervals between steps currently result in "skipping" |
| **Seamless Switching** | `stopPrevious: 1` abruptly cuts off the current motion; `0` creates a queue | A mode allowing for seamless, dynamic overrides of the motion start point via a dedicated API parameter |
| **`Stroke`** | Non-linear and unintuitive `Thrusting` values ​​(`0...20`); no actual speed reference in `mm/s` | A transparent calibration curve mapping `Thrusting` to `mm/s` (or `% stroke/s`), support for arbitrary ranges, smooth boundary updates without restarting the cycle, and stable performance at medium-to-high speeds |
| **Feedback** | The driver guesses the `ref_pos` "blindly" using formulas | Telemetry of the carriage's actual current position during the execution of `PatternV2` and `Stroke`, or a dedicated procedure for retrieving the current position |

**Conclusions:** As long as the firmware cannot accept a **target position, time, and smoothing curve** via a low-latency channel—allowing for seamless trajectory adjustments—every third-party developer will continue to reinvent the wheel, implementing their own handlers complete with S-curves, averaging windows, `SyncTime` workarounds, and "magic" variables.

---

## 5. Minor Observations and Constructive Feedback for Game Developers

Dear creators of interactive games,

While some of the friction is inherent to the API, the rest is something you introduce yourselves. Even in scripts adapted for strokers, the logs frequently reveal abrupt, extreme movements—forcing a third-party intermediary to step in and reconcile the gap between the game’s demands and the hardware’s physical limitations:

1. **Physically demanding timings and mixed patterns.** Scripts still contain instances of jarring transitions (e.g., a significant stroke occurring over just `75–230 ms`) or sequences that alternate between a `470 ms` stroke and rapid-fire `232 ms` bursts. While this might be manageable on an OSR2+ setup with high-performance servos, it becomes a total gamble on a standard stepper-motor-based stroker—especially when operating over a Wi-Fi connection with an RTT of `80–200 ms`.
3. **"Back-and-forth" commands within a single tick.** Sending two opposing movement commands with an interval of only `0–25 ms` is less of a coherent trajectory and more of a chaotic dump into the device’s command queue. If commands are expected to be queued, one must account for the fact that some commands may not be executed in time. Specifically:
4. **Monolithic vectors lasting 3–5 seconds.** Sending a command like `Duration: 2670` or `5300` for a single `0–1` transition forces the driver or firmware to figure out exactly what should happen during those five seconds—given the device's minimum motor speed. This often results in jerky, uneven movement, as the official API lacks the capability for linear interpolation.
5. **Lack of movement semantics.** The protocol only recognizes `(Position, Duration)` pairs; it provides no context—such as whether the movement is a smooth glide, a sharp strike, or a rhythmic sequence at `120 BPM`. Consequently, the driver is left to "guess" the intended action by analyzing a series of consecutive commands (each lasting ~350 ms).

**Potential improvements (even within the existing Buttplug framework):**
- Factor in the device’s physical limitations (minimum speed) and network latency (Wi-Fi/BLE) when calculating `Duration`.
- Avoid commanding movement between opposite extremes (e.g., 0 to 1) within a single tick. For rhythmic sequences, consistent tempo and amplitude provide a significantly better user experience. At the very least, an option for this could be added to the settings.
- Design patterns in your games that provide feedback aligned with the visuals. Surely, a sequence like `0–0.8–0.5–1` over a longer duration is more engaging than a dull, binary `0–1` transition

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
