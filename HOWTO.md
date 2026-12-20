# FlareBuddy — HOWTO

Build, wire, flash, set up, and install the FlareBuddy landing height
caller. Read the [README](README.md) first for what it is and what it
isn't (an uncertified advisory aid — fly the airplane).

## 1. Parts

| Part | Notes |
|---|---|
| LilyGo TTGO T-Display, **16 MB**, classic ESP32 | The brain. Must be the **classic ESP32** version — Bluetooth Classic A2DP carries the audio. The T-Display-**S3** is a different board (BLE only) and **will not work**. USB chip may be CH340K or CH9102 depending on production run; both work, they just need different Windows drivers. |
| Benewake TFmini Plus LiDAR | 0.1–12 m, IP65, UART. The sensor the case is designed around. |
| LiPo battery, 3.7 V, 2000 mAh, **JST-GH 1.25** plug | The T-Display battery socket is JST-GH 1.25 mm — *not* the common JST-PH 2.0. **Check polarity with a meter before the first plug-in**: these plugs are wired both ways by different makers, and reversed polarity kills the board. |
| 5 V boost regulator board | Generic 3-pin style (pins marked **Vo / GRD / V1**) or a Pololu U1V11F5. Feeds the sensor a steady 5 V from the battery. |
| Slide switch, SPST | In the battery + lead. |
| 3D-printed case | ABS for cockpit heat. The reference build integrates a GoPro-pattern fork into the case. Board 51.4 × 25.2 mm; display glass 29.5 × 17.6 mm, offset 7.6 mm from the board's bottom (LILYGO) end. |
| Strut mount | FlightFlix / Rock Steady pattern cushioned strap mount with a ball or GoPro hinge for tilt. Plus a safety lanyard — always. |
| Bluetooth audio target | Galaxy Buds Pro and Bose A20 headset (both proven), or any A2DP earbuds/headset; or a direct-plug Bluetooth receiver (Scosche BTAXS3, proven) in the audio panel's aux input. |
| Optional: [AJ-SR04M ultrasonic](https://probots.co.in/aj-sr04m-waterproof-ultrasonic-distance-sensor-module.html) + its blue driver board | Bench/backup sensor. The firmware's SENSOR menu supports it on the same pins. Its ladder tops out around 19 ft, so it's a fallback, not the flight sensor. (A commodity part — the same kit is on Amazon, eBay and AliExpress for roughly $10–15.) |

**What it costs** (November 2026 prices, before shipping and tax):
the electronics total **≈ $85** — TTGO T-Display ~$9, TFmini Plus
~$52, battery ~$12, boost regulator ~$9, switch ~$2.50. Add a few
dollars of filament and the M5/M3 hardware and the finished unit
lands **under $100**; the strut mount is separate (about $99 new).

The enclosure has its own guide — part files (STL + STEP), print
notes, and step-by-step assembly instructions:
**[hardware/README.md](hardware/README.md)**. Start there for
anything about the case; this HOWTO covers wiring, firmware, setup,
and installation.

## 2. Wiring

Everything shares one small harness. The TFmini's factory cable is
30 cm and is **not cut** in the reference build — the slack coils
inside the case.

![FlareBuddy wiring schematic](schematic.png)

*The whole harness on one page: battery → switch → board, with the
boost regulator feeding the sensor its own steady 5 V. The text below
is the same wiring, spelled out.*

**Power**

```
Battery + ── slide switch ──┬── board battery socket (+)
                            └── regulator V1 (input)
Battery − ───────────────────── board battery socket (−)
Regulator GRD ───────────────── board GND
Regulator Vo ────────────────── sensor red wire ONLY
```

- Never connect the regulator's Vo to the board's 5V pin. That pin
  back-feeds raw battery voltage when USB is absent (measured 3.5 V on
  battery) and must not be tied to the regulated rail.
- Charge the battery over USB-C **with the slide switch ON** — the
  switch disconnects the battery from the charger too.
- Expect ≈5.26 V measured at Vo; the sensor's window is 4.5–5.5 V.

**Charging, honestly.** The board's TP4054 charger IC does the
work: it charges at up to 500 mA and terminates at 4.2 V, so the
pack cannot be overcharged by leaving it plugged in. A full charge
from empty takes roughly 4–5 hours for the 2000 mAh pack. Two
caveats: the firmware cannot tell *charging* from *fully charged* —
the CHARGING screen only means "on USB and untouched for
5 minutes", inferred from the battery voltage, which sits at
~4.2 V the whole time the unit is plugged in — and the charger's
own status LED is on the board, inside the case, where you can't
see it. To check for full: unplug and read the BAT line — a freshly
charged pack shows about 4.15–4.20 V.

**Sensor (TFmini Plus → board)**

The sensor's UART is 3.3 V logic — wire it straight to the GPIOs, no
level shifting, no driver board.

| Sensor wire (by connector position) | Board |
|---|---|
| Red end of the connector (+5 V) | Regulator Vo |
| Next to red (sensor RX) | GPIO 25 |
| Next to black (sensor TX) | GPIO 26 |
| Black end (GND) | Board GND |

Wire *colors* vary between harnesses (the reference unit's middle
wires are white and green, not the datasheet's white and blue) — go by
**position in the connector**, red end and black end, as above.

**Ultrasonic (optional)** — probe's driver board: Trig → GPIO 25,
Echo → GPIO 26 through a 1 kΩ / 2 kΩ divider (the Echo line is 5 V),
board powered from 5 V. Same connector points, which is why the menu
can swap sensors in software.

## 3. Firmware

You need the Arduino IDE 2.x on a computer.

1. **ESP32 core: install 3.3.x** (3.3.13 is the verified build).
   Decline core 4.0.0 for now — its link step fails on Windows user
   paths containing a space (e.g. `C:\Users\First Last\…`).
2. **Board**: TTGO T-Display (or ESP32 Dev Module — set the flash to
   16 MB if your board is the 16 MB variant).
3. **Partition Scheme: "Huge APP (3MB No OTA/1MB SPIFFS)"** — required.
   The A2DP stack plus the voice clips (~0.9 MB) do not fit the
   default app partition.
4. **Libraries**:
   - **ESP32-A2DP 1.8.12** — install from the project's ZIP release if
     Library Manager search doesn't find it.
   - **Adafruit GFX Library** and **Adafruit ST7735 and ST7789
     Library** — from Library Manager.
5. Put `height_caller_v37.ino` and `voice_clips.h` in the **same
   sketch folder** (the folder must be named after the sketch for the
   IDE; one standing folder reused for every version keeps the IDE's
   remembered board/port/partition settings).
6. **Check Tools → Port immediately before uploading** — Windows
   renumbers these boards between COM ports when they're replugged.
7. Upload. Success looks like the board rebooting to a screen that
   says HEIGHT - FEET with a height reading (or dashes / NO RETURN
   with nothing in front of the sensor).

One-time driver note: a CH340K board needs the Silicon Labs CP210x /
WCH CH340 driver (depending on chip) before any COM port appears; a
charge-only USB cable will light the board's LED but never enumerate —
if there's no port at all, suspect the cable first.

## 4. First setup (on-device settings)

Hold **both front buttons for 2 s** to open SETTINGS. In every menu,
**VOL− steps to the next item, VOL+ chooses it**. Settings survive
power cycles and firmware updates.

![The FlareBuddy settings screens](menu_screens.png)

*The SETTINGS menu and three of its screens, rendered from the
firmware — the layout is the device's own; a few BT-screen labels
were shortened in v26, when the menu text grew a size. The status
block at the bottom of the menu always shows the current settings at
a glance. (The DISPLAY screen follows the SENSOR screen's pattern:
UPRIGHT / FLIPPED.)*

- **BT DEVICE** — pair your audio target. Choosing it scans for
  nearby Bluetooth audio devices and lists what it finds; VOL− steps
  the list, VOL+ picks. Put the target in pairing mode first (Galaxy
  Buds Pro: buds in the case, close it, reopen it — the touchpad-hold
  method alone didn't work). The pick saves the device's name *and*
  its Bluetooth address, the board restarts, and from then on it
  connects to that specific device at power-up. Only one device is
  remembered — picking a new one replaces it, and each pick is a
  fresh pairing, so the target needs to be in pairing mode every
  time you switch. If you pair the target with a phone in between,
  just pick it here again.
- **WHEEL OFFSET** — the sensor's height above the ground with the
  airplane parked on its gear. The screen opens on **ZERO**: with
  the unit mounted and the airplane sitting on its gear, choose it
  (VOL+) and the unit measures the sensor's height itself over
  about 2 s and sets the offset (to the nearest 0.5 ft) — the
  screen confirms the value it set. VOL− instead steps from ZERO
  into the manual values, 0.0–4.0 ft in 0.5 ft steps, and VOL+
  sets the one showing. The offset is subtracted from every sensor
  reading, so callouts report *wheel* height, not sensor height.
  For bench testing set **0.0** manually (ZERO on the bench would
  faithfully measure your bench); set the real value at install
  (section 6). If a mount puts the sensor more than 4.0 ft above
  the ground, the firmware can't fully compensate — mount lower,
  or the range needs a firmware change.
- **SENSOR** — TFMINI for flight. (ULTRASONIC only if the AJ-SR04M is
  wired up.) Both sensors land on the same two pins, GPIO 25/26,
  which is what makes a software swap possible — but they are very
  different instruments, compared honestly below.
- **DISPLAY** — UPRIGHT or FLIPPED, for cases that mount the board
  USB-end down. The flip applies the moment you choose it (and at
  every boot after), and the buttons swap sides to match, so VOL−
  stays on your left.
- **LADDER** — 20 FT (the original: every foot from 20) or FULL
  (arms at 50 ft; 40/35/30/25, then every foot from 20). A fresh
  unit defaults to FULL; whichever you pick is remembered. On the
  ultrasonic, FULL changes nothing above ~19 ft — the sensor
  simply can't see that far.
- **TAKEOFF** — takeoff mute, ON or OFF (default ON). Parked, the
  unit latches **GROUND** once the wheel height sits at 0.5 ft or
  less for 2 s; the takeoff that follows stays silent through the
  ladder — no callouts on the climb-out. Callouts re-arm above the
  callout zone, or — touch-and-go — after a sustained 2 s descent
  back through the ladder. The main screen shows the state between
  the title and the height digits: **GROUND** in white, **TAKEOFF**
  in yellow, **ARMED** in green, so a preflight glance proves
  which mode the caller thinks it's in. OFF restores the older
  behavior of calling the climb-out like a descent in reverse.
- **REPEAT** — level repeat: OFF, 3 SEC, or 5 SEC (default 3 SEC).
  Sitting level inside the callout zone — neither climbing nor
  sinking — the unit repeats the current height at that interval
  instead of going silent.
- **WIFI PAGE** — a bench tool. ON starts the unit's own Wi-Fi
  network, named **FlareBuddy**; this screen then shows the
  password (**flare1234**) and a countdown. Join the network from
  a phone and open **192.168.4.1** in its browser: the page shows
  a live mirror of the main screen (refreshed about once a
  second) and a one-line text status — mode, height, flight
  state, Bluetooth, volume, offset, ladder, and free heap. It
  turns itself off 5 minutes after you turn it on and is never on
  at boot. Two things to know: turning it ON here only *starts*
  it — the sensor and Bluetooth don't run in the settings boot,
  so the mirror shows placeholder readings until you exit through
  DONE; after that it mirrors the live screen (while you're still
  in the settings screens, the text status line is the live
  view). And Wi-Fi shares one radio with Bluetooth, so keep it
  for the bench, not the flight line.
- **DONE** — back to normal operation; the height screen returns and
  Bluetooth starts and connects to the saved device.

Volume: in normal operation the front buttons step the callout volume
on a 1–10 scale (10 is full) with a confirmation beep, and the main
screen shows the step as VOL: n. The level is saved, survives power
cycles, and is re-applied the moment Bluetooth reconnects — so it
stays where you put it through SETTINGS visits too. (Before v34, a
SETTINGS visit quietly brought the volume back lower.) A fresh unit
starts at 10.

### The two sensors, honestly compared

| | AJ-SR04M ultrasonic | TFmini Plus LiDAR |
|---|---|---|
| Measures with | 40 kHz sound pulses | Infrared light (time of flight) |
| Range | 15.5 ft against a wall on the bench — but only ~10.5 ft over black asphalt and ~9 ft over damp ground | Rated 0.1–12 m (39.4 ft); read solidly to 37 ft on the bench, the limit of the test space |
| Beam | A wide cone (tens of degrees) — it hears the ground, the gear legs, anything in the cone | A narrow spot, about 3.5° — it measures the patch of ground it's actually pointed at |
| Accuracy/stability | Wanders with air temperature (the speed of sound moves) and surface; soft ground absorbs the echo | ±5 cm to 6 m, and every reading carries a signal-strength value the firmware can reject on |
| Interface | Trigger/echo pulses; the echo line is 5 V, so GPIO 26 needs a 1 kΩ / 2 kΩ divider | UART straight into GPIO 25/26 at 3.3 V — no divider, no driver board |
| Construction | Waterproof probe on a 2.5 m cable, plus a separate driver board that is *not* waterproof | One sealed IP65 unit, 12 g |
| Price | ~$10–15 | ~$52 |

**Why the LiDAR is the flight sensor.** Range, mostly: the
ultrasonic gives up over real ground at about 10 ft — exactly where
flare callouts matter most — while the LiDAR covers the whole
descent, which is what makes the Full Range ladder possible at all.
Its narrow spot also means fewer phantom readings off gear legs and
struts, and its numbers are steadier, so the callouts track the
descent crisply instead of lagging behind the median filter. The
ultrasonic earned its place — it was the prototype's first sensor,
it's nearly free, and the probe itself is waterproof — but it is a
bench and backup sensor. Fly the LiDAR.

## 5. Bench test

1. Sensor = TFMINI, offset = 0.0, ladder = FULL.
2. Connect the earbuds and confirm the connection two ways. The
   device line names the connected device in large text (SEARCHING
   or CONNECTED when there is no name to show), and the speaker
   icon at the top right, beside the FLAREBUDDY title, means audio
   is *actually flowing* — which can lag the connection by a few
   seconds. About 1.5 s after the audio comes up you should hear
   **six double beeps** — the proof signal that the whole audio
   path works — and the current height is announced once when
   audio goes live.
3. Walk the unit (or a target board) down from past 40 ft: expect
   **40, 35, 30, 25, 20, 19, 18…** each called as you descend through
   its number. Back up and it counts up again.
4. Three behaviors that are the design working, not faults:
   - After a fast move to a new height there's a **~¾ second pause**
     before it's announced — the plausibility gate confirming the step
     was real (see the README).
   - On USB power the bottom line reads **USB POWER** instead of the
     battery voltage.
   - Left untouched on USB for 5 minutes, the screen blanks to a
     single centered **CHARGING** — the idle charging display. Any
     button press brings the normal screen straight back.
5. Range expectations: rock-solid readings to ~37 ft were measured on
   the prototype (through the lens film). The sensor is rated to
   39.4 ft; treat anything beyond as best-effort.
6. Takeoff mute and the Wi-Fi page, quickly. Set the unit down with
   the sensor a few inches from the bench and wait 2 s — the state
   line under the title reads **GROUND**. Lift it: the line flips
   to **TAKEOFF** and the climb stays silent. Bring it back down
   slowly and hold the descent for 2 s — it re-arms (**ARMED**)
   and the callouts resume. Then SETTINGS → WIFI PAGE → ON, exit
   with DONE, join the **FlareBuddy** network on your phone
   (password **flare1234**), and open **192.168.4.1** — the page
   mirrors the screen in front of you, refreshing about once a
   second.

## 6. Installation

1. **Peel the protective film off the sensor's lens windows before
   flight.** The manual is blunt: anything transparent in front of
   the windows makes the sensor misread. (Leaving the film on during
   the build is good practice — the windows are acrylic and scratch
   easily.)
2. Mount the case so the sensor points **straight down in flight
   attitude** — either level the airplane (tail up) while you set the
   tilt, or offset by the parked deck angle and mark the mount with
   index lines so a reinstall lands in the same place. A few degrees
   of tilt costs almost nothing (~0.4% at 10 ft); a big angle costs
   real height.
3. **Safety lanyard**, always. Check door swing and gear clearance at
   the strut root.
4. Set the **WHEEL OFFSET**: either measure the parked
   sensor-to-ground distance and pick the value, or — with the
   unit mounted and the airplane on its gear — choose **ZERO** in
   the WHEEL OFFSET screen and let the unit measure it itself,
   then check the value it reports. If your installation puts the
   sensor more than 4 ft up parked, the offset list tops out at
   4.0 — extend `OFFSET_VALUES` in the sketch and rebuild.
5. First flight: calm day, a runway you know, and treat the callouts
   as a second opinion while you learn how its numbers feel against
   your own picture.
6. After the flight, snap the **lens cover** back on before the unit
   goes in the bag (section 7) — the windows stay clean and
   scratch-free between flights.

## 7. Sensor care

- The lens windows are **acrylic IR-pass filters**. **Never clean
  them with alcohol** (it damages acrylic). Air blower or a clean
  microfiber, water-damp at most. Keep them dust-free — a dirty
  window is the top cause of bad readings.
- No covers, caps, or clear guards in front of the lens in flight.
- **Use the printed lens cover whenever the unit is off the
  airplane.** The enclosure set includes a slip-on cover
  (`hardware/Lens Cover.stl`) that keeps dust, fingerprints, and
  hangar rash off the acrylic windows while the unit is stored or
  riding in a flight bag. Snap it on when you put FlareBuddy away —
  and treat taking it off as part of the pre-flight: a covered lens
  means no callouts, so *remove before flight*, every time.

## 8. Troubleshooting

| Symptom | Likely cause |
|---|---|
| No COM port at all | Charge-only USB cable, or the USB-serial driver isn't installed. |
| Earbuds won't pair | They aren't in pairing mode — for Galaxy Buds Pro, buds in case, close, reopen. |
| Shows the device name (or CONNECTED) but no callouts | Audio isn't flowing yet — watch for the speaker icon at the top right and listen for the six double beeps — or you're above the ladder's zone / outside sensor range. |
| No callouts above ~19 ft on the ultrasonic | Expected — that's its ceiling. The TFmini is the flight sensor. |
| Wild height announced once, then quiet | A bad reflection got through for a moment; the plausibility gate and watchdog handle it. Repeated wild readings = check for a dirty lens or something in the sensor's view. |
| Screen upside down | SETTINGS → DISPLAY → FLIPPED. |
| Bottom line reads USB POWER and never shows a voltage | It's on USB power — by design. On battery the line shows the measured voltage, color-banded (green ≥3.75 V, yellow to 3.55 V, red below): a warning gauge, not a fuel gauge. |
| Screen shows only CHARGING | It's been sitting untouched on USB for 5 minutes — the idle charging display. Press any button. |
| Screen reads CHARGING for hours — is it overcharging? | No. The TP4054 charger terminates at 4.2 V, and CHARGING is only the idle-on-USB display — it reads the same whether the pack is half-full or full (see section 2). |
| Picked a device in BT DEVICE, but it connects to a different one (or the picked one sits flashing, never contacted) | Firmware older than v28: the Bluetooth library paged the *last successfully connected* device's address whatever you picked — update to the current firmware (v37), which saves the picked device's address. On current firmware, also make sure the target is in pairing mode when you pick it, and re-pick it here if it was paired with a phone in between. |
| Sketch too big / upload fails at link | Partition scheme isn't Huge APP, or the ESP32 core is 4.0.0 on a spaced Windows path. |

## 9. Voice clips

The callouts are synthesized speech, baked in as PCM arrays in
`voice_clips.h` (44100 Hz mono 16-bit, trimmed at 3% of peak,
peak-normalized). To regenerate or change a word: synthesize the word
as an MP3 in the same voice, drop it in `voice/` next to the others,
and run `voice/make_clips_v20.py` — it rebuilds the header. The
existing 1–20 clips are sample-identical across every regeneration
since v17, so a rebuild only changes what you changed.
