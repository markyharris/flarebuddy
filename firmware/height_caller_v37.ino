// height_caller_v37.ino - FlareBuddy (AirCam landing height caller).
// v37 changes from v36 (bug fix, Dec 20): the Wi-Fi page image
// was STILL broken in v36, and Mark's new heap readout showed
// why: with Bluetooth and Wi-Fi both running, free heap is only
// ~21 KB (dipping to ~16 KB) - the 65 KB full-screen canvas can
// never be allocated, so every image request failed before the
// BMP was even built. v37 deletes the canvas: the screen is
// drawn into a 16-row strip buffer (4.3 KB, static, no heap) in
// 15 passes via the StripCanvas class below - drawPixel keeps
// only the current strip's rows - and each strip is converted
// and streamed before the next is drawn.
// v36 changes from v35 (bug fix, Dec 20): the Wi-Fi page loaded
// and its status line was live (Vol 6 held, Ladder FULL, GROUND),
// but the screen image came back broken on Mark's phone. The BMP
// handler built the whole image in one 98 KB malloc - with
// Bluetooth and Wi-Fi both running there is no contiguous block
// that big, so it answered 500 "no memory". v36 streams the BMP
// header + rows via sendContent (one 408-byte row buffer), and
// the /status text now includes free heap for diagnosis.
// v35 changes from v34 (bug fix, Dec 20): v34 crash-looped Mark's
// board - the backtrace dies in vTaskStartScheduler, before
// setup() ever runs. The only new boot-time code in v34 was two
// GLOBAL objects for the Wi-Fi page: the WebServer and the
// GFXcanvas16 screen canvas (whose constructor grabs 65 KB the
// moment the chip boots). Both are now created lazily, on first
// use inside startWifiPage()/handleScreenBmp(), so v35's boot is
// exactly v33's boot plus nothing. Everything else is v34.
// v34 changes from v33 (Mark's flight test, Dec 20 - the callouts
// came through this time; these are his refinements, specced the
// same day): (1) Delay tightened: a new callout now FLUSHES any
// queued-but-unplayed callouts (latest wins) and a queued callout
// goes stale at 0.4 s instead of 1.5 s - on Dec 20 the "1 foot"
// callout was still playing at touchdown, about one clip of pure
// queue backlog. The descent hysteresis tightens 0.2 -> 0.1 ft,
// the median only takes FRESH sensor frames (the TFmini's cached
// value no longer re-enters the window), and the loop runs at
// 20 ms instead of 50. (2) TAKEOFF MUTE (SETTINGS, default ON):
// a ground latch (wheel height <= 0.5 ft for 2 s) -> taking off
// stays silent through the ladder; callouts re-arm above the zone
// exit, or after a sustained 2 s descent back through the ladder
// (touch-and-go). The main screen shows GROUND / TAKEOFF / ARMED.
// Mute OFF restores v33 behaviour. (3) LEVEL REPEAT (SETTINGS,
// OFF / 3 s / 5 s, default 3 s): sitting level in the zone repeats
// the current height instead of going silent. (4) Volume is now
// 1-10 (10 = 127, 1 = 40), default 10, saved under a NEW NVS key
// ("vol10") so a pre-v34 saved step cannot defeat the default -
// and the saved volume is re-applied the moment Bluetooth
// connects, the fix for Mark's report that a SETTINGS visit
// brought his volume back lower (the settings exit restarts
// Bluetooth, and the reconnect landed on a lower level).
// (5) The ladder now DEFAULTS to FULL RANGE when nothing is
// saved. (6) WIFI PAGE (SETTINGS, on-demand only, never on at
// boot, auto-off after 5 min): the board broadcasts a
// "FlareBuddy" access point and serves a page at 192.168.4.1
// showing the main screen (rendered afresh about once a second)
// plus a text status line, so the screen can be read from a
// phone while the unit is down on the gear leg. Bench use only -
// Wi-Fi shares the radio with Bluetooth. (7) Surface note from
// the same flight: pavement reads cleanest, saturated ground
// less so, water/ice least - the dropout behaviour (hold the
// last good height; the zone resets only after 3 s without a
// reading) already absorbs brief dropouts, and the fresh-frame
// median keeps single wild frames out.
// v33 changes from v32 (Mark's bench report, Dec 19): the height
// digits are now centred on the screen by their true pixel width.
// They were always anchored at x=4 - a 4-character reading nearly
// fills the width and looks centred, but a 3-character one sat
// visibly left; v32's bigger device line drew the eye to it. The
// NO RETURN caption centres too. The size-2 device name (which
// Mark likes) and everything else are v32 unchanged.
// v32 changes from v31 (Mark's request, Dec 19): the connected
// device name on the main screen doubles in size (text size 2).
// At 12 px per character the name needs the full 135 px width, so
// the speaker icon moves out of that row to the top-right corner,
// beside the FLAREBUDDY title, and the line drops its "BT: "
// prefix: connected shows the device name alone (up to 10 chars,
// 120 px), otherwise CONNECTED or SEARCHING. The settings screens
// keep their size-1 status text. Nothing else changes from v31.
// v31 changes from v30 (Mark's bench request, Dec 19): the proof
// signal was one double beep - easy to miss while you are doing
// something else in the cockpit. It now plays the double-beep motif
// SIX times (about 5 s in all), fed into the segment queue one motif
// at a time as room frees up (the queue only holds 5 segments, so
// the six motifs cannot be queued at once). Timing (after 1.5 s of
// continuous audio readiness) and everything else are v30. Also:
// the WHEEL OFFSET screen now OPENS on the ZERO entry - Mark went
// looking for it and did not find it buried mid-list - so auto-zero
// is the first option presented; VOL- steps on into the manual
// values from there. (It stays inside WHEEL OFFSET, not a menu
// item of its own - Mark's call.)
// v30 changes from v29 (Mark's bench report, Dec 19): the v29 proof
// beep never sounded. The volume beeps - same queue, same tone -
// worked fine once the connection was up, and the speaker icon was
// lit, so the tone path is good: the beep was queued the instant
// audioReady() first turned true, in the first unsteady second of
// the connection, and either crossed the Scosche before its output
// opened or was dropped as stale (segments die at 1.5 s) when the
// young stream stalled. Fix: the beep now waits for 1.5 s of
// CONTINUOUS audio readiness, then plays as a DOUBLE beep so it
// cannot be mistaken for a volume beep. The height announcement at
// the liveAnnounced moment is unchanged from v28. Nothing else
// changes from v29.
// v29 changes from v28 (Mark's requests, Dec 19, after the first
// installed flight attempt: the unit showed CONNECTED on the ground
// but no callouts were heard in flight, and it was SEARCHING again
// after landing - it had most likely connected to his phone, which
// cannot receive A2DP audio, instead of the Scosche panel dongle):
// (1) Connection proof beep: the moment audio is genuinely live
// after a connect (the liveAnnounced moment in loop), a 0.1 s pause
// + 0.15 s 1500 Hz beep is queued ahead of any height announcement -
// once per connection, so a preflight check hears the audio path
// work, not just the link. A TEST TONE inside SETTINGS was the
// original idea, but the settings boot never starts Bluetooth, so
// the beep lives in normal mode where the audio path exists.
// (2) The main screen's BT line now shows the connected device's
// NAME (first 10 characters) instead of the bare word CONNECTED -
// but only when a device address is saved (v28+ picks): then the
// name is certainly the device being paged. With no saved address
// the library pages its own stored address, whose device the name
// might not match, so the line keeps the plain CONNECTED wording.
// SEARCHING is unchanged. (3) Offset auto-zero: the WHEEL OFFSET
// list gains a ZERO entry at the top. Choosing it samples the
// sensor for 2 s, averages the clean readings, snaps the result to
// the nearest 0.5 ft, clamps it to 0.0-4.0 ft, saves it as the
// wheel offset and shows what was set - the plane sits on its gear
// and the sensor reads its own mounting height, so no tape measure
// and no list-stepping. Fewer than 5 clean readings in the window
// leaves the offset untouched and says so. The manual list stays.
// v28 changes from v27 (bug fix, Nov 25): device selection now
// also saves the picked device's Bluetooth address, and both
// connect paths arm the library's auto-reconnect with THAT
// address. Root cause of the Scosche/earbuds selection failures:
// the A2DP library stores the last successfully connected
// device's address in its own NVS and pages only that address on
// start() - after the Bose A20 connected once, this board paged
// the A20 forever, whatever name was picked in the menu (the A20
// connecting "instantly, no menu" while the picked device sat in
// pairing mode was the tell). The v27 bond-clearing was not wrong,
// just not the fault. See armAutoReconnect().
// v27 changes from v26 (Mark's request, Nov 25): picking a device
// in the BT selection screen now clears any stored pairing (bond)
// for it first, and KEEP OLD clears all stored pairings. A device
// that was paired with something else in between (the Scosche
// BTAXS3 with a phone) keeps a new key while ours stays stale, and
// the connection died at the last step of pairing; with the bond
// gone, the next boot pairs fresh and just-works devices re-pair
// on their own. The discovery callback now also records each
// found device's address, which is what bond removal needs.
// Nothing else changes.
// v26 changes from v25 (Mark's request, Nov 25): bigger fonts in
// the settings sub-menus where the 135-px-wide screen allows.
// The BT DEVICE screen is now text size 2 throughout (header,
// scanning / found count, pairing instructions, entry counter,
// device name, signal, footer) - at size 2 a line holds ~10
// characters, so wording is trimmed ("Entry 1/3", "VOL+ : pick").
// Every sub-screen header is size 2 (WHEEL OFFSET wraps to two
// lines), every footer hint is size 2 ("VOL- : next" / "VOL+ :
// set"), and the offset screen's range note is size 2. The
// SETTINGS menu items were already size 2; its header is now too.
// What stays size 1: the multi-line explanatory notes on the
// SENSOR / DISPLAY / LADDER screens and the menu's status block -
// at size 2 they would need twice the lines and crowd out the
// footers. printWrapped gained a line-pitch parameter (20 px at
// size 2, 12 px at size 1); the device name already printed at
// size 2 with a 12 px pitch, which crowded its lines.
// v25 changes from v24 (Mark's request, Nov 25): on the CHARGING
// screen the word CHARGING is centred on the panel (horizontally
// and vertically) instead of sitting on the battery line at the
// bottom - it is the only text on that screen, so it may as well
// sit in the middle. Nothing else changes.
// v24 changes from v23 (bug fix, Nov 25): CHARGING never appeared
// on Mark's bench test. Cause: v23 counted audioReady() as
// activity, but a connected A2DP stream runs its data callback
// continuously even in silence - with the Scosche panel dongle
// connected, "audio flowing" was permanently true and the 5-min
// idle timer could never lapse. Activity is now stamped only by
// real events: button presses, sounds actually queued
// (queueSegment), and Bluetooth connect/disconnect. Also the
// serial boot banner finally prints the real version - it had
// said "v16" in every build since v16.
// v23 changes from v22 (Mark's requests, Nov 25): (1) The battery
// colour bands lowered a bit - green >= 3.75 V, yellow 3.55-3.74 V,
// red below 3.55 V (was green >= 3.90, yellow to 3.70). His pack
// rests at 3.877 V after a full overnight charge on the board's
// charger, so the old bands cried yellow on a charged battery; the
// new red floor still sits well above the ~3.3 V empty floor.
// (2) CHARGING display: on USB with no activity for 5 minutes (no
// button press - the button helpers stamp lastActivityMs - and no
// audio flowing), the battery line switches from "USB POWER" to
// "CHARGING", same sky blue, and every other field on the screen
// turns off - CHARGING is the only text left. A unit plugged in
// and left alone is recharging; 5 idle minutes is long enough
// that bench testing, which always involves buttons or audio,
// never trips it. Any press or callout restores the full screen.
// (Flashing a new version does NOT count as activity: while code
// downloads the app is not running at all - the bootloader is -
// so after a flash the idle timer simply starts fresh at boot.)
// v22 changes from v21 (Mark's requests, Nov 25): the battery line
// shows the actual battery VOLTAGE instead of a percentage - the
// voltage-to-percent lookup wandered badly under load (35% one
// minute, 70% the next, same battery) and Mark called it, fairly,
// "very misleading". Colour still guides: green >= 3.90 V, yellow
// 3.70-3.89 V, red below 3.70 V. "USB POWER" is now sky blue
// (queued since v21) and the screen header reads FLAREBUDDY
// instead of HEIGHT - FEET (also queued since v21).
// v21 changes from v20 (Mark's request, Nov 24): the battery line
// no longer cries wolf on USB. The board has no USB-detect pin, so
// USB is inferred from the battery voltage: with USB plugged in,
// the onboard charger holds the battery node at ~4.2 V and the old
// gauge pegged at 100% whatever the battery was really doing. Now
// a sustained >= 4.18 V (latch releases below 4.12 V) shows
// "USB POWER" in green instead of a percentage; on battery the
// percentage shows as before. A freshly charged battery just
// unplugged can read as USB for a short while until its voltage
// settles under load - the only false positive, and a brief one.
// v20 changes from v19 (Mark's requests, Nov 24): a LADDER item in
// the SETTINGS menu - ORIGINAL (the 20 ft ladder, every foot) or
// FULL RANGE. Full range arms the zone at 50 ft and calls 40, 35,
// 30 and 25 on the way down (new voice clips, same Helio voice),
// then every foot from 20 as before - a callout is spoken as the
// height descends through its number, the same threshold rule the
// 1 ft ladder always used. Saved to NVS ("ladder"); the original
// ladder is the default. The TFmini validity caps rise to 1550 cm
// so genuine long returns are not discarded (the sensor is rated
// to 12 m - anything past that is gravy, and still strength-gated).
// v19 changes from v18 (Mark's request, Nov 22): a DISPLAY item in
// the SETTINGS menu - UPRIGHT or FLIPPED (screen rotated 180
// degrees) - for boxes that mount the board USB-end down. Saved to
// NVS ("rot"), applied at boot before anything draws, and applied
// the moment it is chosen so the menu itself flips for confirmation.
// The button helpers swap roles when flipped: the physical buttons
// trade places, so VOL- stays on the user's left and VOL+ on the
// right in either mounting. Set once at install; survives power
// cycles and firmware updates.
// v18 changes from v17 (Mark's request, Nov 22): a callout quality
// check. The sensor can hand the ladder a wildly wrong distance for
// a few frames - a reflection off a hand, clothing, the gear leg -
// and two bad frames in a row defeat the 3-reading median, so the
// caller would announce heights the plane cannot have reached:
// 10, then 2, then 11, then 5. A real AirCam cannot teleport, so
// every ladder announcement now passes through speakBand(): a step
// is spoken only if it is physically plausible - one foot, or a
// bigger step that the time since the last spoken callout makes
// possible at a generous 10 ft/s. An implausible step is squelched
// and watched: if the readings hold at the new level for 750 ms it
// was real after all (sensor re-aimed, genuine step) and the
// current height is spoken once; if they wander off, nothing is
// ever said. In smooth flight every step is one foot, so the gate
// never engages.
// v17 changes from v16 (Nov 22 bench session + Mark's requests):
// (1) The TFmini Plus proved itself on the bench - rock solid at
// every taped distance - so the callout ladder stretches to 20 ft:
// new voice clips for eleven through twenty (same Helio voice,
// avocado_v2:MAI_03), zone ceiling raised to 21 ft, callouts for
// bands 1..20. (2) The main loop's validity cap is now sensor-aware:
// v16 discarded every reading at or beyond 600 cm - a leftover from
// the ultrasonic, whose no-echo default is ~604 cm - which made the
// LiDAR dash out at 19.6 ft even though its parser accepts frames to
// ~39 ft. TFmini readings are now valid to 1250 cm; the ultrasonic
// keeps its 600 cm guard. (3) Battery monitor (Mark's request): the
// T-Display senses its battery on GPIO34 through the onboard divider
// (enabled by GPIO14); the screen shows BAT: percent, averaged over
// 16 samples every 2 s, colour-coded (green >= 50, yellow 25-49,
// red < 25). Voltage-based LiPo percent is approximate - a low-
// battery gauge, not a precision instrument. Below 2.5 V it shows
// BAT: --- (no battery fitted, e.g. USB bench power). (4) Screen:
// VOL, OFF and BAT lines are now text size 2, the speaker icon is
// drawn ~1.5x larger, and the LAST CALL and IN ZONE / ABOVE ZONE
// lines are removed to make room (Mark's request).
// v16 changes from v15 (Mark's requests, Nov 20): (1) A speaker icon
// now appears at the right end of the BT line only while audio is
// actually flowing (the v6 audioReady test: connected AND the audio
// callback has run within the last second). "BT: CONNECTED" alone
// can precede usable audio by several seconds; the icon is the
// unambiguous "callouts are live" signal for a new user. (2) The
// volume step is saved to NVS ("vol") on every button change and
// restored at boot - it no longer resets to maximum on a power
// cycle. Default on a fresh board is still maximum.
// v15 changes from v14 (Mark's bench report, Nov 20): the earbuds had
// to be put into pairing mode before EVERY connect, even after a
// reset. Root cause, verified in the ESP32-A2DP 1.8.12 source: the
// library's reconnect_status defaults to NoReconnect, and our sketch
// never enabled it - so the library never saved the connected
// device's address, and every boot fell back to name discovery,
// which only sees devices in pairing mode. Fix: set_auto_reconnect
// (true) on the normal start paths, so the first successful connect
// stores the device address (the library keeps it in its own NVS)
// and later boots PAGE that address directly - no discovery, no
// pairing mode, the buds just have to be on. Selection boots keep it
// OFF: selection must run a real discovery scan, not page the old
// device. If the paged address never answers, the library falls back
// to the name scan on its own.
// v14 changes from v13 (Mark's request, Nov 20): the weatherproof
// TFmini Plus LiDAR is coming, so the SETTINGS menu gains a SENSOR
// entry - ULTRASONIC or TFMINI, saved in NVS ("sensor"). Both sensors
// share the same physical port (GPIO 25/26 + 5 V); the menu picks
// which protocol the firmware speaks on those pins. The LiDAR talks
// UART at 115200 (Serial2), 9-byte 0x59 0x59 frames; a reading counts
// only with signal strength >= 30 and a frame fresher than 300 ms.
// The callout ladder is unchanged (10 ft top) so the two sensors can
// be compared apples-to-apples on the bench; the 20 ft ladder is the
// follow-up build once the LiDAR proves itself.
// v13 changes from v12 (Mark's photo, Nov 20): leaving the menu via
// DONE left the SETTINGS menu and the normal screen painted on top of
// each other. Cause: the loop called the menu's draw function in the
// same pass that processed the DONE press, and that draw consumed the
// forceRedraw flag meant for the normal screen - so the normal screen
// never did its one full clear-and-paint, and its incremental patches
// landed on top of the menu. (The offset -> menu transition had the
// same flaw.) Fix: after polling buttons, a screen is drawn ONLY if
// the UI is still on that screen; state transitions now hand the
// forceRedraw to the incoming screen untouched.
// v12 changes from v11 (Mark's bench report, Nov 20): after setting an
// offset in the menu, his earbuds stayed disconnected. Nothing was
// wrong with the saved device - entering the menu restarts the board
// (dropping Bluetooth), Bluetooth stays off while in settings, and in
// v11 the only way back was DONE -> another restart -> reconnect.
// v12 smooths the exit: DONE now starts Bluetooth to the saved device
// directly and drops into normal operation with no second restart
// (the menu boot never started the stack, so the one-start()-per-boot
// rule still holds). The saved BT device is never written by the menu
// or offset flows - only the "offset" key is.
// v11 changes from v10 (Mark's request, Nov 20): the wheel offset list
// now runs 0.0 to 4.0 ft in 0.5 ft steps (was 2.0-4.0). The 0.0 entry
// makes bench testing read true probe distance again. (The v10 scare -
// screen showing 5.0 and only "Four" announced - was the 2.5 ft offset
// working as designed against a ~7.5 ft bench distance, confirmed by
// Mark.)
// v10 changes from v9 (Mark's bench report, Nov 20): in the menu, VOL-
// did nothing at all. Suspected cause: the VOL+ button's resting level
// was LEARNED in the first instant after boot - and the both-hold
// restart that opens the menu fires while the user is still holding
// the buttons, so the board could learn "pressed" as the resting
// level. The button then read backwards all boot, and the v9 safety
// gate (wait for both buttons released) could never stand down,
// leaving the menu deaf. Fixes: the resting level is now hard-coded
// HIGH (both T-Display buttons are active-low with board pull-ups),
// and the gate also stands down on a 2.5 s timeout so it can never
// stay deaf even if a button read sticks.
// v9 changes from v8 (Mark's bench report, Nov 20): the SETTINGS menu
// flashed up and instantly jumped into BT selection. Cause: the menu
// opens via a 2 s both-button hold + restart, and the still-held VOL+
// button counted as a fresh "choose" press on the menu's first poll,
// selecting BT DEVICE before the user ever saw the menu. (This also
// explains the v7 "no wheel offset" confusion.) Fix: every settings
// screen now ignores the buttons until BOTH have been released once -
// the opening gesture has to end before any input counts.
// v8 changes from v7 (Mark's bench report, Nov 20): the screen strobed -
// every screen was fully erased and repainted many times a second. Now
// nothing is repainted unless what it shows actually changed: the
// normal screen updates field by field (only the patch that changed is
// erased and redrawn, the panel is never blanked), and the settings
// screens redraw only on a button press or a scan update. Also fixed:
// the SETTINGS menu's WHEEL OFFSET label was too wide for the screen
// at that font size and wrapped - it is now a deliberate two-line entry.
// Everything else is v7: on-device settings menu (hold both buttons
// 2 s) with Bluetooth device selection and the wheel offset list
// (2.0-4.0 ft in 0.5 ft steps), both saved in NVS; stale-callout
// protection; all-spoken callouts 10..1 counting up and down;
// median-filtered sensor; volume buttons with confirmation beep.
// Board: LilyGo T-Display (classic ESP32), ESP32 core 3.3.13,
// Partition Scheme: Huge APP. Libraries: ESP32-A2DP 1.8.12, Adafruit GFX,
// Adafruit ST7735 and ST7789. voice_clips.h must sit in this sketch folder.

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include "BluetoothA2DPSource.h"
#include "voice_clips.h"

#define TFT_CS 5
#define TFT_DC 16
#define TFT_RST 23
#define TFT_BL 4

#define TRIG_PIN 25
#define ECHO_PIN 26
#define LIDAR_RX_PIN 26   // TFmini TX -> GPIO26 (the Echo pin)
#define LIDAR_TX_PIN 25   // TFmini RX -> GPIO25 (the Trig pin)

#define BATT_ADC_PIN 34   // battery voltage via the onboard 1:2 divider
#define BATT_EN_PIN 14    // ADC power enable for the divider (LilyGo)

#define BTN_A 0     // front button on GPIO0 (pressed = LOW)   - VOL- / NEXT
#define BTN_B 35    // front button on GPIO35 (learned idle)   - VOL+ / CHOOSE

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);
BluetoothA2DPSource a2dp_source;
Preferences prefs;

// Set whenever a different screen (or a fresh boot) takes over the
// display; the draw functions do one full paint, then go incremental.
bool forceRedraw = true;

// ---------------- Settings state ----------------
// Wheel offset: the probe's height above the ground when the plane is
// parked on its gear, in feet. Callouts report WHEEL height =
// sensor reading minus this. Set from the on-device list (NVS "offset").
float wheelOffsetFt = 0.0;
int sensorSel = 0;             // 0 = ultrasonic, 1 = TFmini Plus (NVS)
int sensorIdx = 0;             // cursor in the sensor list
bool flipDisplay = false;      // screen rotated 180 degrees (NVS "rot")
int dispIdx = 0;               // cursor in the display list
int ladderSel = 0;             // 0 = original 20 ft, 1 = full range (NVS "ladder")
int ladderIdx = 0;             // cursor in the ladder list
// v34 settings.
bool tkoMute = true;           // takeoff mute (NVS "tkomute", default ON)
int tkoIdx = 0;                // cursor in the takeoff list
int rptSec = 3;                // level repeat seconds: 0/3/5 (NVS "rptsec")
int rptIdx = 1;                // cursor in the repeat list (0=OFF, 1=3 s, 2=5 s)
int wifiIdx = 0;               // cursor in the wifi page list
// v34 flight state machine (takeoff mute). FS_ARMED is the boot
// default: a unit powered in the air must call out; the ground
// latch takes it to FS_GROUND whenever it sits on its gear.
enum FlightState { FS_GROUND, FS_TAKEOFF, FS_ARMED };
int flightState = FS_ARMED;
unsigned long groundSinceMs = 0;   // wheel height <= 0.5 ft since
float takeoffPeakFt = 0.0;         // highest height since leaving the ground
unsigned long descendSinceMs = 0;  // sustained descent in TAKEOFF since
bool calloutsMuted() { return tkoMute && flightState != FS_ARMED; }
// v34 Wi-Fi screen page runtime (never persisted, never on at boot).
// v35: the server object is created lazily by startWifiPage() -
// a global WebServer was one of the two new boot-time objects
// that crash-looped v34 before setup() could run.
bool wifiPageOn = false;
unsigned long wifiStartMs = 0;
WebServer *wifiServerObj = nullptr;
// TFmini Plus UART parser state (Serial2 on the ultrasonic's pins).
float lastLidarCm = -1;
unsigned long lastLidarMs = 0;
uint8_t lidarBuf[9];
int lidarIdx = 0;
const float OFFSET_VALUES[9] = {0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0};
const int OFFSET_COUNT = 9;
// The offset screen's list has OFFSET_COUNT + 1 entries (v29):
// index 0 is ZERO (auto-zero from the sensor), index i >= 1 is
// OFFSET_VALUES[i - 1].
int offsetIdx = 0;
// Offset auto-zero sampling state (settingsState 6, v29). The
// settings loop polls pollButtonsZero() every ~80 ms; it collects
// clean sensor readings for 2 s, decides, shows the result for 2 s,
// then returns to the menu on its own.
unsigned long zeroStartMs = 0;   // when sampling began
unsigned long zeroDoneMs = 0;    // when the result was decided (0 = still sampling)
float zeroSumCm = 0.0;
int zeroSamples = 0;
float zeroResultFt = 0.0;
bool zeroFailed = false;

// UI states for the settings flow (normal running is all zero/false).
bool selectMode = false;    // collecting + choosing a Bluetooth device
int settingsState = 0;      // 1 = menu, 2 = offset, 3 = sensor, 4 = display, 5 = ladder, 6 = offset auto-zero (v29), 7 = takeoff mute, 8 = level repeat, 9 = wifi page (v34)
int menuIdx = 0;   // 0 = BT DEVICE, 1 = OFFSET, 2 = SENSOR, 3 = DISPLAY, 4 = LADDER, 5 = TAKEOFF, 6 = REPEAT, 7 = WIFI PAGE, 8 = DONE (v34)
bool buttonsArmed = true;   // settings screens: see buttonsGate()

// ---------------- Bluetooth target + selection ----------------
char savedName[64] = "";    // device chosen previously (NVS "btname")
char targetName[64] = "";   // device to connect to this boot
esp_bd_addr_t savedAddr;    // chosen device's address (NVS "btaddr")
bool haveSavedAddr = false;

// v28: arm the library's auto-reconnect for the device the user
// actually picked. The library remembers the last SUCCESSFULLY
// connected device's address in its own NVS and, with plain
// set_auto_reconnect(true), pages only that address - the saved
// name is not consulted until its retries run out. That is how a
// board whose last success was the Bose A20 kept paging the A20
// while the picked Scosche / earbuds sat in pairing mode
// untouched (Nov 25, 2026). set_auto_reconnect(address) plants
// the picked address in the library before start(), and start()
// only falls back to its stored address when none was planted.
// Devices chosen before v28 have no saved address; they keep the
// old behaviour until they are picked once under v28.
void armAutoReconnect() {
  if (haveSavedAddr) {
    a2dp_source.set_auto_reconnect(savedAddr);
    char buf[18];
    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             savedAddr[0], savedAddr[1], savedAddr[2],
             savedAddr[3], savedAddr[4], savedAddr[5]);
    Serial.print("Auto-reconnect armed for picked address ");
    Serial.println(buf);
  } else {
    a2dp_source.set_auto_reconnect(true);
  }
}

struct FoundDev {
  char name[48];
  int rssi;
  esp_bd_addr_t addr;   // v27: kept so a stale pairing can be cleared
};
FoundDev foundList[8];
volatile int foundCount = 0;
volatile bool discoveryStopped = false;
int selIdx = 0;             // entry currently shown in the selection list

// Called by the library for every device its scan finds. In select mode
// we record the device and decline to connect; in connect mode we accept
// only the saved target name.
bool ssidCallback(const char *ssid, esp_bd_addr_t address, int rssi) {
  if (selectMode) {
    if (ssid != nullptr && ssid[0] != '\0' && foundCount < 8) {
      for (int i = 0; i < foundCount; i++) {
        if (strcmp(foundList[i].name, ssid) == 0) return false;  // dupe
      }
      strncpy(foundList[foundCount].name, ssid, sizeof(foundList[0].name) - 1);
      foundList[foundCount].name[sizeof(foundList[0].name) - 1] = '\0';
      foundList[foundCount].rssi = rssi;
      memcpy(foundList[foundCount].addr, address, sizeof(esp_bd_addr_t));
      foundCount++;
      Serial.print("Found: ");
      Serial.println(ssid);
    }
    return false;
  }
  return strcmp(ssid, targetName) == 0;
}

void discoveryModeCallback(esp_bt_gap_discovery_state_t state) {
  if (state == ESP_BT_GAP_DISCOVERY_STOPPED) discoveryStopped = true;
}

// Selection list = found devices, then RESCAN, then KEEP OLD (if any).
int selEntryCount() {
  int n = (int)foundCount + 1;              // + RESCAN
  if (savedName[0] != '\0') n++;            // + KEEP OLD
  return n;
}

void activateSelection() {
  int fc = (int)foundCount;
  if (selIdx < fc) {
    // v27: clear any stored pairing (bond) for the chosen device
    // first. If the device was paired with something else in
    // between (a phone, say), its key changed while ours stayed
    // stale, and the connection then dies at the last step of
    // pairing - seen with the Scosche BTAXS3 on Nov 25, 2026,
    // after it had been paired to a phone. Removing our bond
    // makes the next boot pair from a clean slate; just-works
    // devices re-pair on their own, no prompt anywhere. The short
    // delay lets the stack commit the removal before the restart.
    esp_err_t rc = esp_bt_gap_remove_bond_device(foundList[selIdx].addr);
    Serial.print("Bond clear for chosen device: ");
    Serial.println(rc == ESP_OK ? "ok" : "failed");
    delay(500);
    prefs.begin("hcaller", false);
    prefs.putString("btname", foundList[selIdx].name);
    // v28: save the address too, so the next boot pages THIS
    // device (see armAutoReconnect).
    prefs.putBytes("btaddr", foundList[selIdx].addr, 6);
    prefs.end();
    Serial.print("Chosen: ");
    Serial.println(foundList[selIdx].name);
  } else if (selIdx == fc) {
    prefs.begin("hcaller", false);          // RESCAN
    prefs.putBool("btselect", true);
    prefs.end();
  } else {
    // KEEP OLD (last entry): nothing to save, savedName is still
    // in NVS. v27: clear ALL stored pairings while we are here.
    // We do not keep the saved device's address ourselves, and
    // this unit only ever pairs with the one audio device it is
    // about to use, so clearing the whole (short) list is the
    // precise-enough tool: the kept device re-pairs fresh on the
    // next boot, which cures the same stale-key failure on this
    // path too.
    int num = esp_bt_gap_get_bond_device_num();
    if (num > 0) {
      esp_bd_addr_t list[8];
      int n = num < 8 ? num : 8;
      esp_bt_gap_get_bond_device_list(&n, list);
      for (int i = 0; i < n; i++) esp_bt_gap_remove_bond_device(list[i]);
      Serial.print("KEEP OLD: cleared ");
      Serial.print(n);
      Serial.println(" stored pairing(s)");
      delay(500);
    }
  }
  ESP.restart();
}

void restartIntoSelection() {
  prefs.begin("hcaller", false);
  prefs.putBool("btselect", true);
  prefs.end();
  ESP.restart();
}

void restartIntoMenu() {
  prefs.begin("hcaller", false);
  prefs.putBool("menu", true);
  prefs.end();
  ESP.restart();
}

// Enter Bluetooth device selection from the settings menu. The A2DP
// stack has not been started yet this boot, so this is still the one
// and only start() call.
void enterBtSelect() {
  settingsState = 0;
  selectMode = true;
  forceRedraw = true;
  buttonsArmed = false;
  a2dp_source.set_auto_reconnect(false);   // selection must discover
  a2dp_source.start();
  Serial.println("Settings: Bluetooth device selection");
}

// ---------------- Audio segment queue ----------------
// The A2DP callback (Bluetooth task) consumes segments; loop() produces
// them. A segment is either a voice clip (PCM) or a generated tone
// (toneHz 0 = silence, used as a spacer). Segments carry the time they
// were queued and are dropped if they wait too long: tones and beeps
// keep the old 1.5 s, but a height CALLOUT goes stale at 0.4 s (v34 -
// a callout heard late is worse than one skipped; see the header).
struct Segment {
  const int16_t *pcm;  // nullptr means "generate from toneHz"
  uint32_t len;        // length in samples
  float toneHz;
  uint32_t queuedMs;
  bool callout;        // v34: height callout (tight stale limit)
};
static Segment segQueue[6];
static volatile uint8_t segHead = 0;  // next to play
static volatile uint8_t segTail = 0;  // next free slot
volatile uint32_t lastDataCbMs = 0;   // last time the audio callback ran

// Last sign of bench activity: any button press (the button
// helpers stamp it), any real sound queued (queueSegment, below),
// any Bluetooth connect/disconnect. The battery line uses it for
// the CHARGING display: a unit left on USB untouched is charging,
// not being tested. NOTE (v24 fix): audioReady() must NOT stamp
// this - a connected A2DP stream runs its callback continuously
// even in silence, so with the panel dongle connected "audio
// flowing" was permanently true and CHARGING could never appear.
unsigned long lastActivityMs = 0;
// True while the CHARGING display owns the screen: drawScreen then
// suppresses every field except the battery line (Mark's request).
bool chargingUi = false;

bool queueSegmentEx(const int16_t *pcm, uint32_t len, float toneHz,
                    bool callout) {
  uint8_t next = (segTail + 1) % 6;
  if (next == segHead) return false;  // queue full: drop
  lastActivityMs = millis();   // real sound going out = activity
  segQueue[segTail].pcm = pcm;
  segQueue[segTail].len = len;
  segQueue[segTail].toneHz = toneHz;
  segQueue[segTail].queuedMs = millis();
  segQueue[segTail].callout = callout;
  segTail = next;
  return true;
}

bool queueSegment(const int16_t *pcm, uint32_t len, float toneHz) {
  return queueSegmentEx(pcm, len, toneHz, false);
}

// v34: latest wins. Before a new callout is queued, any callouts
// still WAITING in the queue (not yet playing) are dropped - in a
// descent they are already history, and playing them is what made
// the callouts run a step behind the aeroplane. The segment
// currently playing is not in the queue (the callback holds it),
// so it always finishes. Tones and beeps are left untouched.
void flushQueuedCallouts() {
  Segment keep[5];
  int n = 0;
  for (uint8_t i = segHead; i != segTail; i = (i + 1) % 6) {
    if (!segQueue[i].callout) keep[n++] = segQueue[i];
  }
  uint8_t t = segHead;
  for (int i = 0; i < n; i++) {
    segQueue[t] = keep[i];
    t = (t + 1) % 6;
  }
  segTail = t;
}

// True only while sound is genuinely flowing to the device: connected
// AND the audio callback has run within the last second.
bool audioReady() {
  return a2dp_source.is_connected() && lastDataCbMs != 0 &&
         (millis() - lastDataCbMs) < 1000;
}

int32_t get_sound_data(Frame *data, int32_t frameCount) {
  lastDataCbMs = millis();
  static Segment cur = {nullptr, 0, 0, 0, false};
  static uint32_t curPos = 0;
  static bool curActive = false;
  static float tonePhase = 0.0;
  for (int32_t i = 0; i < frameCount; i++) {
    int16_t sample = 0;
    if (!curActive) {
      // Pop the next segment, discarding any that waited too long.
      while (segHead != segTail) {
        uint32_t staleMs = segQueue[segHead].callout ? 400 : 1500;   // v34
        if (millis() - segQueue[segHead].queuedMs > staleMs) {
          segHead = (segHead + 1) % 6;  // stale: drop it
          continue;
        }
        cur = segQueue[segHead];
        segHead = (segHead + 1) % 6;
        curPos = 0;
        tonePhase = 0.0;
        curActive = true;
        break;
      }
    }
    if (curActive) {
      if (cur.pcm != nullptr) {
        sample = cur.pcm[curPos];
      } else {
        float env = 1.0;
        if (curPos < 220) env = curPos / 220.0;                 // 5 ms fade in
        if (cur.len - curPos < 220) env = (cur.len - curPos) / 220.0;  // out
        sample = (int16_t)(16000.0 * env * sin(tonePhase));
        tonePhase += 2.0 * PI * cur.toneHz / 44100.0;
        if (tonePhase >= 2.0 * PI) tonePhase -= 2.0 * PI;
      }
      curPos++;
      if (curPos >= cur.len) curActive = false;
    }
    data[i].channel1 = sample;
    data[i].channel2 = sample;
  }
  return frameCount;
}

bool liveAnnounced = false;  // current height announced since audio came up
// v30: proof-beep timing. audioReadySinceMs stamps when audio last
// became CONTINUOUSLY ready (reset whenever readiness lapses);
// connectBeepDone latches once the double beep has been queued for
// this connection. Both reset on disconnect.
// v31: the proof signal is PROOF_BEEP_MOTIFS double-beep motifs,
// fed to the queue one motif at a time by loop(); beepMotifsLeft
// counts the motifs still owed for this connection.
unsigned long audioReadySinceMs = 0;
bool connectBeepDone = false;
const int PROOF_BEEP_MOTIFS = 6;
int beepMotifsLeft = 0;

void on_connection_state_changed(esp_a2d_connection_state_t state, void *ptr) {
  Serial.print("Bluetooth connection state: ");
  Serial.println(a2dp_source.to_str(state));
  lastActivityMs = millis();   // a connect/disconnect is user action
  if (state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
    // v34: re-apply the saved volume at connect. A reconnect (the
    // settings exit restarts Bluetooth) could otherwise land on a
    // lower level than the one the user last picked - the volume
    // he chose is the volume he gets, every connection.
    applyVolume();
  }
  if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
    segHead = segTail;        // flush anything left over
    liveAnnounced = false;
    connectBeepDone = false;  // v30: the next connection beeps again
    audioReadySinceMs = 0;
    beepMotifsLeft = 0;       // v31: silence any motifs still owed
  }
}

// ---------------- Buttons ----------------
int btn35Idle = HIGH;
bool btnAWasPressed = false;
bool btnBWasPressed = false;
unsigned long bothHeldSince = 0;
// (lastActivityMs and chargingUi are declared up by the audio
// queue - queueSegment stamps activity and sits earlier in the
// file than the button helpers.)

// Logical buttons. With the display flipped 180 degrees the
// physical buttons trade places, so the helpers swap them: VOL-
// (this helper) is always the button on the user's left, VOL+ the
// right, whichever way the board is mounted. Every screen and the
// buttons gate read buttons through these two functions.
bool btnAPressed() {
  bool r = flipDisplay ? (digitalRead(BTN_B) != btn35Idle)
                       : (digitalRead(BTN_A) == LOW);
  if (r) lastActivityMs = millis();
  return r;
}
bool btnBPressed() {
  bool r = flipDisplay ? (digitalRead(BTN_A) == LOW)
                       : (digitalRead(BTN_B) != btn35Idle);
  if (r) lastActivityMs = millis();
  return r;
}

// Settings screens arm their buttons only after both have been
// released once, so the gesture that opened the screen (a long hold,
// a choose press on the previous screen) cannot leak into it as a
// phantom press. Set buttonsArmed = false on every screen entry.
bool buttonsGate() {
  static unsigned long gateStartMs = 0;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (!buttonsArmed) {
    if (gateStartMs == 0) gateStartMs = millis();
    if ((!a && !b) || millis() - gateStartMs > 2500) {
      buttonsArmed = true;
      gateStartMs = 0;
      Serial.println("Settings buttons armed");
    }
    btnAWasPressed = a;
    btnBWasPressed = b;
    return true;   // swallow this poll
  }
  gateStartMs = 0;
  return false;
}

// ---------------- Volume ----------------
// v34: the user-facing volume is 1-10 (Mark's request), mapped to
// A2DP levels from a floor of 40 (still audible in the cockpit) up
// to the full 127. Default is 10. Saved under the NEW NVS key
// "vol10": the pre-v34 key held a 0-4 index, and reusing it would
// have read a saved mid step as the new value and defeated the
// full-volume first-boot default. One live value (volStep), loaded
// once in setup, changed only by setVolumeStep, saved on every
// change, and re-applied at every Bluetooth connect - entering and
// leaving SETTINGS can never move it (Mark's Dec 20 report).
const int VOL10_STEPS[10] = {40, 50, 59, 69, 78, 88, 97, 107, 116, 127};
int volStep = 10;  // 1..10, restored from NVS in setup; 10 = maximum
unsigned long lastVolChangeMs = 0;

void applyVolume() {
  a2dp_source.set_volume(VOL10_STEPS[volStep - 1]);
}

void setVolumeStep(int step) {
  volStep = step;
  prefs.begin("hcaller", false);
  prefs.putUChar("vol10", (uint8_t)volStep);   // survives power cycles
  prefs.end();
  applyVolume();
  lastVolChangeMs = millis();
  Serial.print("Volume step: ");
  Serial.print(volStep);
  Serial.print(" (");
  Serial.print(VOL10_STEPS[volStep - 1]);
  Serial.println(")");
  if (audioReady()) {
    queueSegment(nullptr, 4410, 0.0);       // 0.1 s pause for the buds
    queueSegment(nullptr, 6615, 1500.0);    // 0.15 s beep at the new level
  }
}

void pollButtonsNormal() {
  bool a = btnAPressed();
  bool b = btnBPressed();
  // Both buttons held 2 s: open the settings menu.
  if (a && b) {
    if (bothHeldSince == 0) bothHeldSince = millis();
    if (millis() - bothHeldSince >= 2000) restartIntoMenu();
  } else {
    bothHeldSince = 0;
  }
  if (millis() - lastVolChangeMs < 250) { btnAWasPressed = a; btnBWasPressed = b; return; }
  if (a && !btnAWasPressed && volStep > 1) setVolumeStep(volStep - 1);
  if (b && !btnBWasPressed && volStep < 10) setVolumeStep(volStep + 1);
  btnAWasPressed = a;
  btnBWasPressed = b;
}

void pollButtonsSelect() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (!discoveryStopped) { btnAWasPressed = a; btnBWasPressed = b; return; }
  if ((int)foundCount == 0) {
    if ((a && !btnAWasPressed) || (b && !btnBWasPressed)) restartIntoSelection();
  } else {
    if (a && !btnAWasPressed) selIdx = (selIdx + 1) % selEntryCount();
    if (b && !btnBWasPressed) activateSelection();
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

void pollButtonsMenu() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (a && !btnAWasPressed) {
    menuIdx = (menuIdx + 1) % 9;
    Serial.print("Menu step: ");
    Serial.println(menuIdx);
  }
  if (b && !btnBWasPressed) {
    if (menuIdx == 0) {
      enterBtSelect();
    } else if (menuIdx == 1) {
      // v31: the offset screen opens on the ZERO entry (list index
      // 0) so auto-zero is the first option presented; VOL- steps
      // on into the manual values (index i + 1 = OFFSET_VALUES[i]).
      offsetIdx = 0;
      settingsState = 2;
      forceRedraw = true;
      buttonsArmed = false;
    } else if (menuIdx == 2) {
      sensorIdx = sensorSel;   // open the list on the current sensor
      settingsState = 3;
      forceRedraw = true;
      buttonsArmed = false;
    } else if (menuIdx == 3) {
      dispIdx = flipDisplay ? 1 : 0;   // open the list on the current choice
      settingsState = 4;
      forceRedraw = true;
      buttonsArmed = false;
    } else if (menuIdx == 4) {
      ladderIdx = ladderSel;   // open the list on the current ladder
      settingsState = 5;
      forceRedraw = true;
      buttonsArmed = false;
    } else if (menuIdx == 5) {
      tkoIdx = tkoMute ? 0 : 1;   // open the list on the current choice
      settingsState = 7;
      forceRedraw = true;
      buttonsArmed = false;
    } else if (menuIdx == 6) {
      rptIdx = rptSec == 0 ? 0 : (rptSec == 3 ? 1 : 2);
      settingsState = 8;
      forceRedraw = true;
      buttonsArmed = false;
    } else if (menuIdx == 7) {
      wifiIdx = wifiPageOn ? 0 : 1;   // open the list on the current state
      settingsState = 9;
      forceRedraw = true;
      buttonsArmed = false;
    } else {
      // DONE: Bluetooth was never started this boot, so start it now
      // and drop straight into normal operation - no restart needed.
      settingsState = 0;
      forceRedraw = true;
      applySensor();   // the sensor choice may have changed in the menu
      strncpy(targetName, savedName, sizeof(targetName) - 1);
      Serial.print("Settings done, Bluetooth target: ");
      Serial.println(targetName);
      armAutoReconnect();   // page the picked device's address (v28)
      a2dp_source.start(targetName);
    }
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

void pollButtonsOffset() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (a && !btnAWasPressed) offsetIdx = (offsetIdx + 1) % (OFFSET_COUNT + 1);
  if (b && !btnBWasPressed) {
    if (offsetIdx == 0) {
      // ZERO (v29): hand over to the auto-zero screen, which
      // samples the sensor itself - see pollButtonsZero().
      zeroStartMs = millis();
      zeroDoneMs = 0;
      zeroSumCm = 0.0;
      zeroSamples = 0;
      zeroResultFt = 0.0;
      zeroFailed = false;
      settingsState = 6;
      forceRedraw = true;
      buttonsArmed = false;
      Serial.println("Offset auto-zero: sampling");
    } else {
      wheelOffsetFt = OFFSET_VALUES[offsetIdx - 1];
      prefs.begin("hcaller", false);
      prefs.putFloat("offset", wheelOffsetFt);
      prefs.end();
      Serial.print("Wheel offset set: ");
      Serial.println(wheelOffsetFt, 1);
      settingsState = 1;   // back to the settings menu
      forceRedraw = true;
      buttonsArmed = false;
    }
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

// Offset auto-zero (settingsState 6, v29). Runs on the settings
// loop's ~80 ms cadence: collect clean readings for 2 s, average
// them, snap to the nearest 0.5 ft, clamp to the manual list's
// 0.0-4.0 ft range and save. The result (or a failure) stays on
// screen for 2 s, then the flow returns to the menu by itself.
// Buttons are ignored throughout - it is over in 4 seconds.
void pollButtonsZero() {
  unsigned long now = millis();
  if (zeroDoneMs == 0) {
    float d = readCm();
    bool valid = (d > 0 && d < (sensorSel == 1 ? 1550 : 600));
    if (valid) {
      zeroSumCm += d;
      zeroSamples++;
    }
    if (now - zeroStartMs >= 2000) {
      zeroDoneMs = now;
      forceRedraw = true;
      if (zeroSamples >= 5) {
        float ft = (zeroSumCm / zeroSamples) / 30.48;
        float snapped = floor(ft / 0.5 + 0.5) * 0.5;
        if (snapped < 0.0) snapped = 0.0;
        if (snapped > 4.0) snapped = 4.0;
        zeroResultFt = snapped;
        wheelOffsetFt = snapped;
        prefs.begin("hcaller", false);
        prefs.putFloat("offset", wheelOffsetFt);
        prefs.end();
        // Leave the offset list cursor on the value just set.
        offsetIdx = 1;
        for (int i = 0; i < OFFSET_COUNT; i++) {
          if (OFFSET_VALUES[i] == wheelOffsetFt) offsetIdx = i + 1;
        }
        Serial.print("Offset auto-zero: ");
        Serial.print(zeroSamples);
        Serial.print(" samples, raw ");
        Serial.print(ft, 2);
        Serial.print(" ft, set ");
        Serial.println(wheelOffsetFt, 1);
      } else {
        zeroFailed = true;
        Serial.println("Offset auto-zero failed: no clean reading");
      }
    }
  } else if (now - zeroDoneMs >= 2000) {
    settingsState = 1;   // back to the settings menu
    forceRedraw = true;
    buttonsArmed = false;
  }
}

void pollButtonsSensor() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (a && !btnAWasPressed) sensorIdx = (sensorIdx + 1) % 2;
  if (b && !btnBWasPressed) {
    sensorSel = sensorIdx;
    prefs.begin("hcaller", false);
    prefs.putUChar("sensor", (uint8_t)sensorSel);
    prefs.end();
    Serial.print("Sensor set: ");
    Serial.println(sensorSel == 1 ? "TFmini Plus" : "ultrasonic");
    settingsState = 1;   // back to the settings menu
    forceRedraw = true;
    buttonsArmed = false;
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

void pollButtonsDisplay() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (a && !btnAWasPressed) dispIdx = (dispIdx + 1) % 2;
  if (b && !btnBWasPressed) {
    flipDisplay = (dispIdx == 1);
    prefs.begin("hcaller", false);
    prefs.putUChar("rot", flipDisplay ? 1 : 0);
    prefs.end();
    Serial.print("Display set: ");
    Serial.println(flipDisplay ? "FLIPPED" : "UPRIGHT");
    // Apply at once: the menu repaints in the new orientation, and
    // the button helpers follow flipDisplay from this moment.
    tft.setRotation(flipDisplay ? 0 : 2);
    settingsState = 1;   // back to the settings menu
    forceRedraw = true;
    buttonsArmed = false;
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

void pollButtonsLadder() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (a && !btnAWasPressed) ladderIdx = (ladderIdx + 1) % 2;
  if (b && !btnBWasPressed) {
    ladderSel = ladderIdx;
    prefs.begin("hcaller", false);
    prefs.putUChar("ladder", (uint8_t)ladderSel);
    prefs.end();
    Serial.print("Ladder set: ");
    Serial.println(ladderSel == 1 ? "FULL RANGE" : "ORIGINAL 20 FT");
    settingsState = 1;   // back to the settings menu
    forceRedraw = true;
    buttonsArmed = false;
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

void pollButtonsTakeoff() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (a && !btnAWasPressed) tkoIdx = (tkoIdx + 1) % 2;
  if (b && !btnBWasPressed) {
    tkoMute = (tkoIdx == 0);
    prefs.begin("hcaller", false);
    prefs.putUChar("tkomute", tkoMute ? 1 : 0);
    prefs.end();
    Serial.print("Takeoff mute set: ");
    Serial.println(tkoMute ? "ON" : "OFF");
    settingsState = 1;   // back to the settings menu
    forceRedraw = true;
    buttonsArmed = false;
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

const int RPT_VALUES[3] = {0, 3, 5};

void pollButtonsRepeat() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (a && !btnAWasPressed) rptIdx = (rptIdx + 1) % 3;
  if (b && !btnBWasPressed) {
    rptSec = RPT_VALUES[rptIdx];
    prefs.begin("hcaller", false);
    prefs.putUChar("rptsec", (uint8_t)rptSec);
    prefs.end();
    Serial.print("Level repeat set: ");
    Serial.println(rptSec);
    settingsState = 1;   // back to the settings menu
    forceRedraw = true;
    buttonsArmed = false;
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

void pollButtonsWifi() {
  if (buttonsGate()) return;
  bool a = btnAPressed();
  bool b = btnBPressed();
  if (wifiPageOn) {
    // The screen is the page's info display: VOL- stops the page,
    // VOL+ returns to the menu (the page keeps running until its
    // 5-minute auto-off).
    if (a && !btnAWasPressed) {
      stopWifiPage();
      settingsState = 1;
      forceRedraw = true;
      buttonsArmed = false;
    } else if (b && !btnBWasPressed) {
      settingsState = 1;
      forceRedraw = true;
      buttonsArmed = false;
    }
  } else {
    if (a && !btnAWasPressed) wifiIdx = (wifiIdx + 1) % 2;
    if (b && !btnBWasPressed) {
      if (wifiIdx == 0) {
        startWifiPage();   // this screen becomes the info display
        forceRedraw = true;
        buttonsArmed = false;
      } else {
        settingsState = 1;   // OFF chosen (page was not running)
        forceRedraw = true;
        buttonsArmed = false;
      }
    }
  }
  btnAWasPressed = a;
  btnBWasPressed = b;
}

// ---------------- Callout engine ----------------
// announcedBand is the whole foot last announced (-1 = none / out of the
// zone). A new band is accepted only after the height moves 0.2 ft past
// the boundary, so hovering on a boundary stays quiet.
bool inZone = false;
int announcedBand = -1;
char lastCallText[20] = "--";     // for the Serial log, e.g. "10 - VOICE"
unsigned long lastCalloutMs = 0;  // v34: last callout actually queued (level-repeat timer)

void fireCallout(int feet) {
  const int16_t *clip = nullptr;
  uint32_t clipLen = 0;
  switch (feet) {
    case 40: clip = CLIP_FORTY;       clipLen = CLIP_FORTY_LEN;       break;
    case 35: clip = CLIP_THIRTYFIVE;  clipLen = CLIP_THIRTYFIVE_LEN;  break;
    case 30: clip = CLIP_THIRTY;      clipLen = CLIP_THIRTY_LEN;      break;
    case 25: clip = CLIP_TWENTYFIVE;  clipLen = CLIP_TWENTYFIVE_LEN;  break;
    case 20: clip = CLIP_TWENTY;   clipLen = CLIP_TWENTY_LEN;   break;
    case 19: clip = CLIP_NINETEEN; clipLen = CLIP_NINETEEN_LEN; break;
    case 18: clip = CLIP_EIGHTEEN; clipLen = CLIP_EIGHTEEN_LEN; break;
    case 17: clip = CLIP_SEVENTEEN; clipLen = CLIP_SEVENTEEN_LEN; break;
    case 16: clip = CLIP_SIXTEEN;  clipLen = CLIP_SIXTEEN_LEN;  break;
    case 15: clip = CLIP_FIFTEEN;  clipLen = CLIP_FIFTEEN_LEN;  break;
    case 14: clip = CLIP_FOURTEEN; clipLen = CLIP_FOURTEEN_LEN; break;
    case 13: clip = CLIP_THIRTEEN; clipLen = CLIP_THIRTEEN_LEN; break;
    case 12: clip = CLIP_TWELVE;   clipLen = CLIP_TWELVE_LEN;   break;
    case 11: clip = CLIP_ELEVEN;   clipLen = CLIP_ELEVEN_LEN;   break;
    case 10: clip = CLIP_TEN;   clipLen = CLIP_TEN_LEN;   break;
    case 9:  clip = CLIP_NINE;  clipLen = CLIP_NINE_LEN;  break;
    case 8:  clip = CLIP_EIGHT; clipLen = CLIP_EIGHT_LEN; break;
    case 7:  clip = CLIP_SEVEN; clipLen = CLIP_SEVEN_LEN; break;
    case 6:  clip = CLIP_SIX;   clipLen = CLIP_SIX_LEN;   break;
    case 5:  clip = CLIP_FIVE;  clipLen = CLIP_FIVE_LEN;  break;
    case 4:  clip = CLIP_FOUR;  clipLen = CLIP_FOUR_LEN;  break;
    case 3:  clip = CLIP_THREE; clipLen = CLIP_THREE_LEN; break;
    case 2:  clip = CLIP_TWO;   clipLen = CLIP_TWO_LEN;   break;
    case 1:  clip = CLIP_ONE;   clipLen = CLIP_ONE_LEN;   break;
    default: return;
  }
  snprintf(lastCallText, sizeof(lastCallText), "%d - VOICE", feet);
  // v34: the takeoff mute gates every callout here (ladder,
  // watchdog, live announcement and level repeat all end at
  // fireCallout). speakBand() has already synced its bookkeeping,
  // so a muted callout simply never reaches the queue.
  if (calloutsMuted()) {
    Serial.print("CALLOUT (muted, takeoff): ");
    Serial.println(lastCallText);
    return;
  }
  if (audioReady()) {
    flushQueuedCallouts();              // v34: latest wins
    if (queueSegmentEx(clip, clipLen, 0, true)) lastCalloutMs = millis();
  }
  Serial.print("CALLOUT: ");
  Serial.println(lastCallText);
}

// ---------------- Ladder shape (v20) ----------------
// The ladder is a list of spoken heights. Original: every foot from
// 20 down. Full range: 40, 35, 30, 25, then every foot from 20.
// ladderBand(h) maps a height to the callout whose band it is in;
// a callout is spoken as the height descends through its number
// (the transition rules in loop() carry a small hysteresis).
float zoneEnterFt() { return ladderSel == 1 ? 50.0 : 21.0; }
float zoneExitFt()  { return ladderSel == 1 ? 50.5 : 21.5; }

int ladderBand(float h) {
  if (ladderSel == 1) {
    if (h >= 40) return 40;
    if (h >= 35) return 35;
    if (h >= 30) return 30;
    if (h >= 25) return 25;
    if (h >= 20) return 20;
  }
  return (int)h;
}

bool isCallout(int band) {
  if (band >= 1 && band <= 20) return true;
  return ladderSel == 1 && (band == 25 || band == 30 || band == 35 || band == 40);
}

// ---------------- Callout plausibility gate (v18) ----------------
// speakBand() is the only path from the ladder to fireCallout().
// lastSpokenBand / lastSpokenMs track what the pilot last heard;
// suspectBand / suspectSinceMs track a squelched step under watch
// (the watchdog itself lives in loop(), next to the ladder).
int lastSpokenBand = -1;
unsigned long lastSpokenMs = 0;
int suspectBand = -1;
unsigned long suspectSinceMs = 0;

void speakBand(int band, unsigned long now) {
  if (lastSpokenBand < 0) {
    fireCallout(band);
    lastSpokenBand = band;
    lastSpokenMs = now;
    return;
  }
  int step = abs(band - lastSpokenBand);
  float maxStep = 1.0 + (now - lastSpokenMs) / 1000.0 * 10.0;
  if (step <= maxStep) {
    fireCallout(band);
    lastSpokenBand = band;
    lastSpokenMs = now;
    suspectBand = -1;
  } else {
    suspectBand = band;      // squelched - the watchdog decides
    suspectSinceMs = now;
    Serial.print("Callout squelched: ");
    Serial.print(band);
    Serial.print(" right after ");
    Serial.println(lastSpokenBand);
  }
}

// ---------------- Battery monitor ----------------
// The T-Display reads its battery through a 1:2 divider on GPIO34
// (ADC1, so it works while Bluetooth runs). analogReadMilliVolts
// applies the chip's factory calibration; doubling gives battery
// volts. The screen shows those volts directly (v22): the old
// voltage-to-percent lookup wandered too much under load to trust.
// Below 2.5 V the divider node means no battery is fitted (e.g.
// USB bench power) and the line shows BAT: ---.
float readBatteryVolts() {
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(BATT_ADC_PIN);
  return (mv / 16.0) * 2.0 / 1000.0;
}

// ---------------- Sensor + median filter ----------------
float readUsCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, 60000UL);
  if (us == 0) return -1.0;          // no echo within timeout
  return us / 58.0;
}

// TFmini Plus: 9-byte UART frames (0x59 0x59, distance cm little-endian,
// strength, temperature, checksum). Drain the serial buffer through
// the frame parser; the freshest plausible reading wins.
void drainLidar() {
  while (Serial2.available()) {
    uint8_t b = (uint8_t)Serial2.read();
    if (lidarIdx == 0) {
      if (b == 0x59) lidarBuf[lidarIdx++] = b;
    } else if (lidarIdx == 1) {
      if (b == 0x59) lidarBuf[lidarIdx++] = b;
      else lidarIdx = 0;
    } else {
      lidarBuf[lidarIdx++] = b;
      if (lidarIdx == 9) {
        lidarIdx = 0;
        uint8_t sum = 0;
        for (int i = 0; i < 8; i++) sum += lidarBuf[i];
        if (sum == lidarBuf[8]) {
          int dist = lidarBuf[2] | (lidarBuf[3] << 8);
          int strength = lidarBuf[4] | (lidarBuf[5] << 8);
          if (dist > 0 && dist < 1550 && strength >= 30) {
            lastLidarCm = dist;
            lastLidarMs = millis();
          }
        }
      }
    }
  }
}

float readLidarCm() {
  drainLidar();
  if (millis() - lastLidarMs < 300) return lastLidarCm;
  return -1;
}

float readCm() {
  return sensorSel == 1 ? readLidarCm() : readUsCm();
}

// Point the shared sensor port (GPIO 25/26 + 5 V) at the selected
// sensor: UART for the LiDAR, GPIO pulse timing for the ultrasonic.
void applySensor() {
  if (sensorSel == 1) {
    lidarIdx = 0;
    lastLidarMs = 0;
    Serial2.begin(115200, SERIAL_8N1, LIDAR_RX_PIN, LIDAR_TX_PIN);
  } else {
    Serial2.end();
    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);
  }
}

// Last 3 valid readings (cm). Invalid readings never enter the window;
// the window is cleared whenever the caller leaves the zone.
float winCm[3] = {0, 0, 0};
int winCount = 0;

void winPush(float cm) {
  if (winCount < 3) {
    winCm[winCount++] = cm;
  } else {
    winCm[0] = winCm[1];
    winCm[1] = winCm[2];
    winCm[2] = cm;
  }
}

float winMedian() {
  if (winCount == 1) return winCm[0];
  if (winCount == 2) return (winCm[0] + winCm[1]) / 2.0;
  float a = winCm[0], b = winCm[1], c = winCm[2];
  if (a > b) { float t = a; a = b; b = t; }
  if (b > c) { float t = b; b = c; c = t; }
  if (a > b) { float t = a; a = b; b = t; }
  return b;
}

float lastGoodFt = -1.0;      // filtered wheel height for the screen
unsigned long lastValidMs = 0;

// ---------------- Screens ----------------
// All screens are change-driven: a draw function returns immediately
// when nothing it shows has changed, so the panel holds a steady image
// instead of strobing through erase-and-repaint cycles.
void printWrapped(const char *text, int x, int y, int maxChars, int lines,
                  int pitch) {
  int len = strlen(text);
  for (int line = 0; line < lines && line * maxChars < len; line++) {
    char buf[32];
    int n = len - line * maxChars;
    if (n > maxChars) n = maxChars;
    strncpy(buf, text + line * maxChars, n);
    buf[n] = '\0';
    tft.setCursor(x, y + line * pitch);
    tft.print(buf);
  }
}

int lastSelCount = -1;
bool lastSelStopped = false;
int lastSelIdxShown = -1;

void drawSelectScreen() {
  int fc = (int)foundCount;
  if (!forceRedraw && discoveryStopped == lastSelStopped &&
      fc == lastSelCount && selIdx == lastSelIdxShown) return;
  lastSelStopped = discoveryStopped;
  lastSelCount = fc;
  lastSelIdxShown = selIdx;
  forceRedraw = false;

  // v26: this whole screen is text size 2 now (Mark's request -
  // bigger sub-menu fonts). At size 2 a line holds at most 10
  // characters from x=8, so the wording is trimmed to fit.
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("BT DEVICE");
  tft.setCursor(8, 28);
  tft.print("SELECT");
  if (!discoveryStopped) {
    tft.setTextColor(ST77XX_YELLOW);
    tft.setCursor(8, 66);
    tft.print("Scanning");
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(8, 94);
    tft.print("Found: ");
    tft.print(fc);
    tft.setCursor(8, 132);
    tft.print("Put the");
    tft.setCursor(8, 154);
    tft.print("earbuds in");
    tft.setCursor(8, 176);
    tft.print("pairing");
    tft.setCursor(8, 198);
    tft.print("mode now.");
    return;
  }
  if (fc == 0) {
    tft.setTextColor(ST77XX_RED);
    tft.setCursor(8, 66);
    tft.print("No devices");
    tft.setCursor(8, 88);
    tft.print("found");
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(8, 132);
    tft.print("Press any");
    tft.setCursor(8, 154);
    tft.print("button to");
    tft.setCursor(8, 176);
    tft.print("rescan.");
    return;
  }
  tft.setCursor(8, 56);
  tft.print("Entry ");
  tft.print(selIdx + 1);
  tft.print("/");
  tft.print(selEntryCount());
  tft.setTextColor(ST77XX_GREEN);
  if (selIdx < fc) {
    printWrapped(foundList[selIdx].name, 8, 84, 10, 3, 20);
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(2, 152);
    tft.print("Signal ");
    tft.print(foundList[selIdx].rssi);
  } else if (selIdx == fc) {
    tft.setCursor(8, 84);
    tft.print("RESCAN");
  } else {
    tft.setCursor(8, 84);
    tft.print("KEEP OLD");
    tft.setTextColor(ST77XX_WHITE);
    printWrapped(savedName, 8, 112, 10, 3, 20);
  }
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(2, 196);
  tft.print("VOL- : next");
  tft.setCursor(2, 218);
  tft.print("VOL+ : pick");
}

int lastMenuIdx = -1;
float lastMenuOff = -1.0;
int lastMenuSensor = -1;
int lastMenuFlip = -1;
int lastMenuLadder = -1;

void drawMenuScreen() {
  if (!forceRedraw && menuIdx == lastMenuIdx &&
      wheelOffsetFt == lastMenuOff && sensorSel == lastMenuSensor &&
      (int)flipDisplay == lastMenuFlip && ladderSel == lastMenuLadder) return;
  lastMenuIdx = menuIdx;
  lastMenuOff = wheelOffsetFt;
  lastMenuSensor = sensorSel;
  lastMenuFlip = flipDisplay;
  lastMenuLadder = ladderSel;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 4);
  tft.print("SETTINGS");
  // v34: nine entries now, so the labels are short single lines
  // (the sub-screens carry the full names: WHEEL OFFSET, TAKEOFF
  // MUTE, LEVEL REPEAT) and the status block below is compressed -
  // the Display line gave up its row; its screen shows the choice.
  struct { const char *label; int y; } items[9] = {
    {"BT DEVICE", 24},
    {"OFFSET", 41},
    {"SENSOR", 58},
    {"DISPLAY", 75},
    {"LADDER", 92},
    {"TAKEOFF", 109},
    {"REPEAT", 126},
    {"WIFI PAGE", 143},
    {"DONE", 160},
  };
  for (int i = 0; i < 9; i++) {
    if (i == menuIdx) {
      tft.setTextColor(ST77XX_GREEN);
      tft.setCursor(2, items[i].y);
      tft.print(">");
    } else {
      tft.setTextColor(ST77XX_WHITE);
    }
    tft.setCursor(20, items[i].y);
    tft.print(items[i].label);
  }
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 182);
  tft.print("BT: ");
  printWrapped(savedName, 32, 182, 17, 2, 10);
  tft.setCursor(8, 204);
  tft.print("Offset now: ");
  tft.print(wheelOffsetFt, 1);
  tft.print(" ft");
  tft.setCursor(8, 213);
  tft.print("Sensor: ");
  tft.print(sensorSel == 1 ? "TFmini Plus" : "Ultrasonic");
  tft.setCursor(8, 222);
  tft.print("Ladder: ");
  tft.print(ladderSel == 1 ? "Full range" : "Original 20 ft");
  tft.setCursor(8, 232);
  tft.print("VOL- next  VOL+ choose");
}

int lastSensorIdx = -1;

void drawSensorScreen() {
  if (!forceRedraw && sensorIdx == lastSensorIdx) return;
  lastSensorIdx = sensorIdx;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("SENSOR");
  tft.setTextSize(1);
  tft.setCursor(8, 32);
  tft.print("Which sensor is wired up:");
  const char *names[2] = {"ULTRASONIC", "TFMINI"};
  for (int i = 0; i < 2; i++) {
    tft.setTextSize(2);
    if (i == sensorIdx) {
      tft.setTextColor(ST77XX_GREEN);
      tft.setCursor(2, 62 + i * 36);
      tft.print(">");
    } else {
      tft.setTextColor(ST77XX_WHITE);
    }
    tft.setCursor(20, 62 + i * 36);
    tft.print(names[i]);
  }
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 150);
  tft.print("TFMINI = TFmini Plus LiDAR.");
  tft.setCursor(8, 162);
  tft.print("Both use pins 25/26 + 5V.");
  tft.setTextSize(2);
  tft.setCursor(2, 196);
  tft.print("VOL- : next");
  tft.setCursor(2, 218);
  tft.print("VOL+ : set");
}

int lastDispIdx = -1;

void drawDisplayScreen() {
  if (!forceRedraw && dispIdx == lastDispIdx) return;
  lastDispIdx = dispIdx;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("DISPLAY");
  tft.setTextSize(1);
  tft.setCursor(8, 32);
  tft.print("Screen orientation:");
  const char *names[2] = {"UPRIGHT", "FLIPPED"};
  for (int i = 0; i < 2; i++) {
    tft.setTextSize(2);
    if (i == dispIdx) {
      tft.setTextColor(ST77XX_GREEN);
      tft.setCursor(2, 62 + i * 36);
      tft.print(">");
    } else {
      tft.setTextColor(ST77XX_WHITE);
    }
    tft.setCursor(20, 62 + i * 36);
    tft.print(names[i]);
  }
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 150);
  tft.print("FLIPPED turns the screen");
  tft.setCursor(8, 162);
  tft.print("180 degrees. The buttons");
  tft.setCursor(8, 174);
  tft.print("swap sides to match.");
  tft.setTextSize(2);
  tft.setCursor(2, 196);
  tft.print("VOL- : next");
  tft.setCursor(2, 218);
  tft.print("VOL+ : set");
}

int lastLadderIdx = -1;

void drawLadderScreen() {
  if (!forceRedraw && ladderIdx == lastLadderIdx) return;
  lastLadderIdx = ladderIdx;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("LADDER");
  tft.setTextSize(1);
  tft.setCursor(8, 32);
  tft.print("Callout ladder:");
  const char *names[2] = {"20 FT", "FULL"};
  for (int i = 0; i < 2; i++) {
    tft.setTextSize(2);
    if (i == ladderIdx) {
      tft.setTextColor(ST77XX_GREEN);
      tft.setCursor(2, 62 + i * 36);
      tft.print(">");
    } else {
      tft.setTextColor(ST77XX_WHITE);
    }
    tft.setCursor(20, 62 + i * 36);
    tft.print(names[i]);
  }
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 144);
  tft.print("20 FT = the original:");
  tft.setCursor(8, 156);
  tft.print("every foot from 20 down.");
  tft.setCursor(8, 170);
  tft.print("FULL = 40/35/30/25,");
  tft.setCursor(8, 182);
  tft.print("then every foot from 20.");
  tft.setTextSize(2);
  tft.setCursor(2, 196);
  tft.print("VOL- : next");
  tft.setCursor(2, 218);
  tft.print("VOL+ : set");
}

int lastTkoIdx = -1;

void drawTakeoffScreen() {
  if (!forceRedraw && tkoIdx == lastTkoIdx) return;
  lastTkoIdx = tkoIdx;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("TAKEOFF");
  tft.setCursor(8, 26);
  tft.print("MUTE");
  tft.setTextSize(1);
  tft.setCursor(8, 52);
  tft.print("Callouts on takeoff:");
  const char *names[2] = {"ON", "OFF"};
  for (int i = 0; i < 2; i++) {
    tft.setTextSize(2);
    if (i == tkoIdx) {
      tft.setTextColor(ST77XX_GREEN);
      tft.setCursor(2, 78 + i * 32);
      tft.print(">");
    } else {
      tft.setTextColor(ST77XX_WHITE);
    }
    tft.setCursor(20, 78 + i * 32);
    tft.print(names[i]);
  }
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 156);
  tft.print("ON = silent while climbing");
  tft.setCursor(8, 168);
  tft.print("away after takeoff. Landing");
  tft.setCursor(8, 180);
  tft.print("callouts arm above the zone.");
  tft.setTextSize(2);
  tft.setCursor(2, 200);
  tft.print("VOL- : next");
  tft.setCursor(2, 220);
  tft.print("VOL+ : set");
}

int lastRptIdx = -1;

void drawRepeatScreen() {
  if (!forceRedraw && rptIdx == lastRptIdx) return;
  lastRptIdx = rptIdx;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("LEVEL");
  tft.setCursor(8, 26);
  tft.print("REPEAT");
  tft.setTextSize(1);
  tft.setCursor(8, 52);
  tft.print("Repeat height when level:");
  const char *names[3] = {"OFF", "3 SEC", "5 SEC"};
  for (int i = 0; i < 3; i++) {
    tft.setTextSize(2);
    if (i == rptIdx) {
      tft.setTextColor(ST77XX_GREEN);
      tft.setCursor(2, 76 + i * 30);
      tft.print(">");
    } else {
      tft.setTextColor(ST77XX_WHITE);
    }
    tft.setCursor(20, 76 + i * 30);
    tft.print(names[i]);
  }
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 176);
  tft.print("In the zone and not climbing");
  tft.setCursor(8, 188);
  tft.print("or sinking: say it again.");
  tft.setTextSize(2);
  tft.setCursor(2, 204);
  tft.print("VOL- : next");
  tft.setCursor(2, 222);
  tft.print("VOL+ : set");
}

int lastWifiIdx = -1;
bool lastWifiOnShown = false;
int lastWifiSecs = -1;

void drawWifiScreen() {
  int secsLeft = -1;
  if (wifiPageOn) {
    unsigned long left = 300000UL - (millis() - wifiStartMs);
    secsLeft = (int)(left / 1000);
  }
  if (!forceRedraw && wifiIdx == lastWifiIdx &&
      wifiPageOn == lastWifiOnShown && secsLeft == lastWifiSecs) return;
  lastWifiIdx = wifiIdx;
  lastWifiOnShown = wifiPageOn;
  lastWifiSecs = secsLeft;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("WIFI");
  tft.setCursor(8, 26);
  tft.print("PAGE");
  if (wifiPageOn) {
    // Info display: how to join, and how long is left.
    tft.setTextColor(ST77XX_GREEN);
    tft.setCursor(8, 56);
    tft.print("PAGE ON");
    tft.setTextColor(ST77XX_WHITE);
    tft.setTextSize(1);
    tft.setCursor(8, 84);
    tft.print("Join this Wi-Fi:");
    tft.setTextSize(2);
    tft.setCursor(8, 98);
    tft.print("FlareBuddy");
    tft.setTextSize(1);
    tft.setCursor(8, 124);
    tft.print("Password: flare1234");
    tft.setCursor(8, 140);
    tft.print("Then open in a browser:");
    tft.setTextSize(2);
    tft.setCursor(8, 154);
    tft.print("192.168.4.1");
    tft.setTextSize(1);
    tft.setCursor(8, 182);
    tft.print("Turns off in ");
    tft.print(secsLeft / 60);
    tft.print(":");
    if (secsLeft % 60 < 10) tft.print("0");
    tft.print(secsLeft % 60);
    tft.setTextSize(2);
    tft.setCursor(2, 200);
    tft.print("VOL- : stop");
    tft.setCursor(2, 220);
    tft.print("VOL+ : menu");
    return;
  }
  tft.setTextSize(1);
  tft.setCursor(8, 52);
  tft.print("See this screen on a phone:");
  const char *names[2] = {"ON", "OFF"};
  for (int i = 0; i < 2; i++) {
    tft.setTextSize(2);
    if (i == wifiIdx) {
      tft.setTextColor(ST77XX_GREEN);
      tft.setCursor(2, 78 + i * 32);
      tft.print(">");
    } else {
      tft.setTextColor(ST77XX_WHITE);
    }
    tft.setCursor(20, 78 + i * 32);
    tft.print(names[i]);
  }
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 156);
  tft.print("Bench use only - Wi-Fi and");
  tft.setCursor(8, 168);
  tft.print("Bluetooth share one radio.");
  tft.setCursor(8, 180);
  tft.print("Auto-off after 5 minutes.");
  tft.setTextSize(2);
  tft.setCursor(2, 200);
  tft.print("VOL- : next");
  tft.setCursor(2, 220);
  tft.print("VOL+ : set");
}

int lastOffIdx = -1;

void drawOffsetScreen() {
  if (!forceRedraw && offsetIdx == lastOffIdx) return;
  lastOffIdx = offsetIdx;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("WHEEL");
  tft.setCursor(8, 26);
  tft.print("OFFSET");
  tft.setTextSize(1);
  tft.setCursor(8, 52);
  tft.print("Probe height on gear:");
  tft.setTextColor(ST77XX_GREEN);
  if (offsetIdx == 0) {
    // ZERO (v29): the auto-zero entry. VOL+ starts the sampling
    // screen instead of setting a listed value.
    tft.setTextSize(5);
    tft.setCursor(10, 84);
    tft.print("ZERO");
    tft.setTextColor(ST77XX_WHITE);
    tft.setTextSize(1);
    tft.setCursor(8, 150);
    tft.print("Reads the sensor with");
    tft.setCursor(8, 162);
    tft.print("the plane on its gear");
    tft.setCursor(8, 174);
    tft.print("and sets the offset.");
    tft.setTextSize(2);
    tft.setCursor(2, 196);
    tft.print("VOL- : next");
    tft.setCursor(2, 218);
    tft.print("VOL+ : zero");
    return;
  }
  tft.setTextSize(5);
  tft.setCursor(10, 84);
  tft.print(OFFSET_VALUES[offsetIdx - 1], 1);
  tft.setTextSize(2);
  tft.setCursor(105, 109);
  tft.print("ft");
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 150);
  tft.print("0.0-4.0 ft");
  tft.setCursor(8, 172);
  tft.print("0.5 steps");
  tft.setCursor(2, 196);
  tft.print("VOL- : next");
  tft.setCursor(2, 218);
  tft.print("VOL+ : set");
}

int lastZeroSamples = -1;
int lastZeroPhase = -1;   // 0 = sampling, 1 = set, 2 = failed

void drawZeroScreen() {
  int phase = zeroDoneMs == 0 ? 0 : (zeroFailed ? 2 : 1);
  if (!forceRedraw && phase == lastZeroPhase &&
      zeroSamples == lastZeroSamples) return;
  lastZeroPhase = phase;
  lastZeroSamples = zeroSamples;
  forceRedraw = false;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("ZERO");
  tft.setCursor(8, 26);
  tft.print("OFFSET");
  if (phase == 0) {
    tft.setTextSize(2);
    tft.setCursor(8, 66);
    tft.print("Measuring");
    tft.setCursor(8, 100);
    tft.print("Samples:");
    tft.setCursor(8, 122);
    tft.print(zeroSamples);
    tft.setTextSize(1);
    tft.setCursor(8, 150);
    tft.print("Keep the sensor pointed");
    tft.setCursor(8, 162);
    tft.print("at the ground, plane");
    tft.setCursor(8, 174);
    tft.print("sitting still on its gear.");
  } else if (phase == 2) {
    tft.setTextColor(ST77XX_RED);
    tft.setTextSize(2);
    tft.setCursor(8, 66);
    tft.print("NO READING");
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(8, 100);
    tft.print("Offset");
    tft.setCursor(8, 122);
    tft.print("unchanged.");
  } else {
    tft.setTextColor(ST77XX_GREEN);
    tft.setTextSize(2);
    tft.setCursor(8, 66);
    tft.print("OFFSET SET");
    tft.setTextSize(5);
    tft.setCursor(10, 96);
    tft.print(zeroResultFt, 1);
    tft.setTextSize(2);
    tft.setCursor(105, 121);
    tft.print("ft");
  }
  if (phase != 0) {
    tft.setTextColor(ST77XX_WHITE);
    tft.setTextSize(1);
    tft.setCursor(8, 196);
    tft.print("Back to the menu...");
  }
}

// Normal screen caches: what each field currently shows.
char lastHeightShown[12] = "";
uint16_t lastHeightColor = 0;
char lastBtText[20] = "";   // the BT line's current wording (v29: may carry the device name)
int lastVolShown = -1;
float lastOffShown = -1.0;
int lastBatShown = -2;
bool lastAudioShown = false;
int lastStateShown = -1;   // v34: flight-state line on the main screen

// Speaker icon (body + cone + two sound chevrons), drawn ~1.5x
// larger than v16 in a 35 x 20 box at x, y (Mark's request, v17).
void drawSpeakerIcon(int x, int y, uint16_t color) {
  tft.fillRect(x, y + 7, 6, 7, color);
  tft.fillTriangle(x + 6, y + 2, x + 6, y + 19, x + 18, y + 10, color);
  tft.drawLine(x + 22, y + 5, x + 26, y + 10, color);
  tft.drawLine(x + 26, y + 10, x + 22, y + 16, color);
  tft.drawLine(x + 28, y + 2, x + 34, y + 10, color);
  tft.drawLine(x + 34, y + 10, x + 28, y + 19, color);
}

void drawScreen() {
  unsigned long now = millis();
  bool noReturn = (lastGoodFt < 0 || now - lastValidMs >= 3000);
  bool fresh = (lastGoodFt > 0 && now - lastValidMs < 1000);
  char hbuf[12];
  uint16_t hcol;
  if (noReturn) {
    strcpy(hbuf, "----");
    hcol = ST77XX_RED;
  } else {
    snprintf(hbuf, sizeof(hbuf), "%.1f", lastGoodFt);
    hcol = fresh ? ST77XX_GREEN : ST77XX_YELLOW;
  }

  if (forceRedraw) {
    tft.fillScreen(ST77XX_BLACK);
    if (!chargingUi) {   // charging mode: CHARGING is the only text
      tft.setTextColor(ST77XX_WHITE);
      tft.setTextSize(1);
      tft.setCursor(37, 10);
      tft.print("FLAREBUDDY");
    }
    // Reset the field caches so every field paints below.
    lastHeightShown[0] = '\0';
    lastHeightColor = 0;
    lastBtText[0] = '\0';
    lastVolShown = -1;
    lastOffShown = -1.0;
    lastBatShown = -2;
    lastStateShown = -1;
    forceRedraw = false;
  }

  if (!chargingUi) {
  // Height digits (+ NO RETURN caption) share one patch.
  if (strcmp(hbuf, lastHeightShown) != 0 || hcol != lastHeightColor) {
    tft.fillRect(0, 55, 135, 80, ST77XX_BLACK);
    tft.setTextColor(hcol);
    tft.setTextSize(5);
    // v33: centre the digits by their true width (30 px per
    // character at size 5) instead of anchoring them at x=4.
    tft.setCursor((135 - (int)strlen(hbuf) * 30) / 2, 60);
    tft.print(hbuf);
    if (noReturn) {
      tft.setTextColor(ST77XX_RED);
      tft.setTextSize(1);
      tft.setCursor(40, 120);   // v33: centred (9 chars x 6 px = 54)
      tft.print("NO RETURN");
    }
    strcpy(lastHeightShown, hbuf);
    lastHeightColor = hcol;
  }

  // v34: flight state (takeoff mute) in the gap between the
  // title and the height digits: GROUND / TAKEOFF / ARMED, so a
  // preflight glance proves which mode the caller thinks it is in.
  if (flightState != lastStateShown) {
    lastStateShown = flightState;
    tft.fillRect(0, 28, 135, 20, ST77XX_BLACK);
    tft.setTextSize(2);
    tft.setCursor(4, 30);
    if (flightState == FS_GROUND) {
      tft.setTextColor(ST77XX_WHITE);
      tft.print("GROUND");
    } else if (flightState == FS_TAKEOFF) {
      tft.setTextColor(ST77XX_YELLOW);
      tft.print("TAKEOFF");
    } else {
      tft.setTextColor(ST77XX_GREEN);
      tft.print("ARMED");
    }
  }

  int bt = a2dp_source.is_connected() ? 1 : 0;
  // v29: when connected to the device whose address is saved, the
  // line names it instead of the bare word CONNECTED, so a
  // preflight glance shows WHAT is connected. Without a saved
  // address the library may be paging a different stored device,
  // so the name is not claimed.
  // v32: the line is text size 2 across the full width and drops
  // the "BT: " prefix - the name alone (first 10 characters,
  // 120 px), or CONNECTED / SEARCHING.
  char btBuf[20];
  if (bt && haveSavedAddr && savedName[0] != '\0') {
    char nm[11];
    strncpy(nm, savedName, 10);
    nm[10] = '\0';
    strcpy(btBuf, nm);
  } else {
    strcpy(btBuf, bt ? "CONNECTED" : "SEARCHING");
  }
  if (strcmp(btBuf, lastBtText) != 0) {
    tft.fillRect(0, 140, 135, 22, ST77XX_BLACK);
    tft.setTextColor(bt ? ST77XX_GREEN : ST77XX_YELLOW);
    tft.setTextSize(2);
    tft.setCursor(4, 143);
    tft.print(btBuf);
    strcpy(lastBtText, btBuf);
    // Keep the speaker icon in step: a full redraw (forceRedraw)
    // erases it, and its own repaint below only fires on a change
    // of state, so re-sync it here whenever this line repaints.
    lastAudioShown = audioReady();
    tft.fillRect(98, 2, 37, 24, ST77XX_BLACK);
    if (lastAudioShown) drawSpeakerIcon(100, 4, ST77XX_GREEN);
  }

  // Speaker icon, top-right beside the title (v32: moved out of
  // the BT row to give the device name the full width): present
  // only while audio is actually flowing, so a new user can tell
  // "connected" from "callouts are live".
  bool ready = audioReady();
  if (ready != lastAudioShown) {
    lastAudioShown = ready;
    tft.fillRect(98, 2, 37, 24, ST77XX_BLACK);
    if (ready) drawSpeakerIcon(100, 4, ST77XX_GREEN);
  }

  // Status lines at text size 2 (v17, Mark's request). The LAST
  // CALL and zone lines that used to live below these are gone.
  if (volStep != lastVolShown) {
    tft.fillRect(0, 164, 135, 20, ST77XX_BLACK);
    tft.setTextColor(ST77XX_WHITE);
    tft.setTextSize(2);
    tft.setCursor(4, 166);
    tft.print("VOL: ");
    tft.print(volStep);   // v34: the 1-10 step, not the raw level
    lastVolShown = volStep;
  }

  if (wheelOffsetFt != lastOffShown) {
    tft.fillRect(0, 186, 135, 20, ST77XX_BLACK);
    tft.setTextColor(ST77XX_WHITE);
    tft.setTextSize(2);
    tft.setCursor(4, 188);
    tft.print("OFF: ");
    tft.print(wheelOffsetFt, 1);
    lastOffShown = wheelOffsetFt;
  }
  }   // end of the !chargingUi field block

  // Battery line: sampled every 2 s, repainted only on change.
  // States: -1 = no battery ("BAT: ---"), 101 = on USB ("USB
  // POWER"), 102 = on USB and idle 5+ minutes ("CHARGING", v23),
  // anything else = on battery, shown as volts (v22).
  // USB is inferred from the voltage (v21): the charger holds the
  // node at ~4.2 V, so the latch takes USB at >= 4.18 V and
  // releases below 4.12 V. On battery the repaint key is the
  // centivolt value, so the line repaints when the shown number
  // actually changes. Colour: green >= 3.75 V, yellow to 3.55 V,
  // red below that (bands lowered in v23).
  static unsigned long lastBattMs = 0;
  static bool onUsb = false;
  if (now - lastBattMs >= 2000) {
    lastBattMs = now;
    float volts = readBatteryVolts();
    if (!onUsb && volts >= 4.18) onUsb = true;
    else if (onUsb && volts < 4.12) onUsb = false;
    bool charging = onUsb && (now - lastActivityMs >= 300000UL);
    if (charging != chargingUi) {   // entering/leaving charging mode:
      chargingUi = charging;        // blank or restore the whole screen
      forceRedraw = true;
    }
    int state = volts < 2.5 ? -1
                : (onUsb ? (charging ? 102 : 101)
                         : (int)(volts * 100.0 + 0.5));
    if (state != lastBatShown) {
      lastBatShown = state;
      tft.fillRect(0, 208, 135, 20, ST77XX_BLACK);
      tft.setTextSize(2);
      tft.setCursor(4, 210);
      if (state < 0) {
        tft.setTextColor(ST77XX_WHITE);
        tft.print("BAT: ---");
      } else if (state == 101) {
        tft.setTextColor(0x867D);   // sky blue (Mark's v22 request)
        tft.print("USB POWER");
      } else if (state == 102) {
        tft.setTextColor(0x867D);   // sky blue, same as USB POWER
        // Centred on the otherwise-blank screen (v25, Mark's
        // request): "CHARGING" at text size 2 is 8 chars x 12 px
        // = 96 px wide and 16 px tall; the panel is 135 x 240.
        tft.setCursor(19, 112);
        tft.print("CHARGING");
      } else {
        tft.setTextColor(volts >= 3.75 ? ST77XX_GREEN
                         : (volts >= 3.55 ? ST77XX_YELLOW : ST77XX_RED));
        tft.print("BAT: ");
        tft.print(volts, 2);
        tft.print("V");
      }
    }
  }
}

// ---------------- Wi-Fi screen page (v34) ----------------
// On-demand bench tool (SETTINGS > WIFI PAGE): the board runs a
// "FlareBuddy" access point and serves a page at 192.168.4.1 that
// shows the main screen (rendered afresh on each request) plus a
// one-line text status. Never on at boot; auto-off after 5 min.
// The ST7789 is write-only over SPI, so the page image is drawn
// into a GFX canvas from the same state the real screen shows -
// it mirrors the MAIN screen; while in the settings screens, the
// text status line is the live view.
// v37: no full-screen canvas (see the header). StripCanvas is a
// plain Adafruit_GFX whose drawPixel keeps only the rows of the
// strip currently being rendered - the same pattern GFXcanvas
// uses, just windowed. Its constructor allocates nothing, so a
// static instance is safe (v34's lesson was about malloc'ing
// constructors, and this one has none).
#define STRIP_ROWS 16
class StripCanvas : public Adafruit_GFX {
public:
  StripCanvas() : Adafruit_GFX(135, 240), stripBase(0) {}
  void beginStrip(int base) { stripBase = base; memset(buf, 0, sizeof(buf)); }
  const uint16_t *rowPtr(int r) const { return buf + (size_t)r * 135; }
  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    int ly = (int)y - stripBase;
    if (x < 0 || x >= 135 || ly < 0 || ly >= STRIP_ROWS) return;
    buf[ly * 135 + x] = color;
  }
private:
  int stripBase;
  uint16_t buf[135 * STRIP_ROWS];
};
static StripCanvas stripCanvas;

void drawSpeakerIconTo(Adafruit_GFX &g, int x, int y, uint16_t color) {
  g.fillRect(x, y + 7, 6, 7, color);
  g.fillTriangle(x + 6, y + 2, x + 6, y + 19, x + 18, y + 10, color);
  g.drawLine(x + 22, y + 5, x + 26, y + 10, color);
  g.drawLine(x + 26, y + 10, x + 22, y + 16, color);
  g.drawLine(x + 28, y + 2, x + 34, y + 10, color);
  g.drawLine(x + 34, y + 10, x + 28, y + 19, color);
}

String wifiStatusText() {
  char buf[192];
  const char *mode = selectMode ? "BT SELECT"
                     : (settingsState == 0 ? "NORMAL" : "SETTINGS");
  const char *st = flightState == FS_GROUND ? "GROUND"
                   : (flightState == FS_TAKEOFF ? "TAKEOFF" : "ARMED");
  snprintf(buf, sizeof(buf),
           "Mode %s | Height %.1f ft | %s | BT %s | Vol %d | Off %.1f | Ladder %s | Heap %u",
           mode, lastGoodFt, st,
           a2dp_source.is_connected() ? "connected" : "searching",
           volStep, (double)wheelOffsetFt, ladderSel == 1 ? "FULL" : "20 FT",
           (unsigned)ESP.getFreeHeap());
  return String(buf);
}

// Draw the main screen into any Adafruit_GFX target. Used by
// handleScreenBmp() with the strip canvas, one strip at a time.
void drawScreenForWeb(Adafruit_GFX &g) {
  g.fillScreen(0x0000);
  g.setTextColor(0xFFFF);
  g.setTextSize(1);
  g.setCursor(37, 10);
  g.print("FLAREBUDDY");
  bool noRet = (lastGoodFt < 0 || millis() - lastValidMs >= 3000);
  char hbuf[12];
  if (noRet) strcpy(hbuf, "----");
  else snprintf(hbuf, sizeof(hbuf), "%.1f", lastGoodFt);
  g.setTextSize(2);
  g.setCursor(4, 30);
  if (flightState == FS_GROUND) { g.setTextColor(0xFFFF); g.print("GROUND"); }
  else if (flightState == FS_TAKEOFF) { g.setTextColor(0xFFE0); g.print("TAKEOFF"); }
  else { g.setTextColor(0x07E0); g.print("ARMED"); }
  g.setTextColor(noRet ? 0xF800 : 0x07E0);
  g.setTextSize(5);
  g.setCursor((135 - (int)strlen(hbuf) * 30) / 2, 60);
  g.print(hbuf);
  if (noRet) {
    g.setTextColor(0xF800);
    g.setTextSize(1);
    g.setCursor(40, 120);
    g.print("NO RETURN");
  }
  char btBuf[20];
  if (a2dp_source.is_connected() && haveSavedAddr && savedName[0] != '\0') {
    strncpy(btBuf, savedName, 10);
    btBuf[10] = '\0';
  } else {
    strcpy(btBuf, a2dp_source.is_connected() ? "CONNECTED" : "SEARCHING");
  }
  g.setTextSize(2);
  g.setTextColor(a2dp_source.is_connected() ? 0x07E0 : 0xFFE0);
  g.setCursor(4, 143);
  g.print(btBuf);
  if (audioReady()) drawSpeakerIconTo(g, 100, 4, 0x07E0);
  g.setTextColor(0xFFFF);
  g.setCursor(4, 166);
  g.print("VOL: ");
  g.print(volStep);
  g.setCursor(4, 188);
  g.print("OFF: ");
  g.print(wheelOffsetFt, 1);
}

// Serve the main screen as a 24-bit top-down BMP, drawn and
// streamed strip by strip (v37 - see the header).
void handleScreenBmp() {
  const int W = 135, H = 240;
  const uint32_t rowStride = (W * 3 + 3) & ~3u;   // BMP rows pad to 4 bytes
  const uint32_t imgSize = rowStride * H;
  const uint32_t fileSize = 54 + imgSize;
  // v36: stream header + rows - no 98 KB malloc (see the header).
  uint8_t hdr[54];
  memset(hdr, 0, sizeof(hdr));
  hdr[0] = 'B'; hdr[1] = 'M';
  memcpy(hdr + 2, &fileSize, 4);
  uint32_t dataOff = 54;
  memcpy(hdr + 10, &dataOff, 4);
  uint32_t hdrSize = 40;
  memcpy(hdr + 14, &hdrSize, 4);
  int32_t w32 = W, h32 = -H;   // negative height = top-down rows
  memcpy(hdr + 18, &w32, 4);
  memcpy(hdr + 22, &h32, 4);
  uint16_t planes = 1, bpp = 24;
  memcpy(hdr + 26, &planes, 2);
  memcpy(hdr + 28, &bpp, 2);
  memcpy(hdr + 34, &imgSize, 4);
  wifiServerObj->setContentLength(fileSize);
  wifiServerObj->send(200, "image/bmp", "");
  wifiServerObj->sendContent((const char *)hdr, sizeof(hdr));
  static uint8_t rowBuf[408];
  for (int base = 0; base < H; base += STRIP_ROWS) {
    stripCanvas.beginStrip(base);
    drawScreenForWeb(stripCanvas);
    for (int r = 0; r < STRIP_ROWS; r++) {
      memset(rowBuf, 0, rowStride);
      const uint16_t *srcRow = stripCanvas.rowPtr(r);
      for (int x = 0; x < W; x++) {
        uint16_t c = srcRow[x];
        rowBuf[x * 3 + 0] = (uint8_t)((c & 0x001F) << 3);   // blue
        rowBuf[x * 3 + 1] = (uint8_t)((c & 0x07E0) >> 3);   // green
        rowBuf[x * 3 + 2] = (uint8_t)((c & 0xF800) >> 8);   // red
      }
      wifiServerObj->sendContent((const char *)rowBuf, rowStride);
    }
  }
}

void handleWifiRoot() {
  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>FlareBuddy</title></head>"
    "<body style='background:#111;color:#eee;font-family:sans-serif;text-align:center'>"
    "<h3>FlareBuddy screen</h3>"
    "<img id='s' src='/screen.bmp' width='270' height='480' style='image-rendering:pixelated;border:1px solid #444'>"
    "<p id='t'></p>"
    "<script>setInterval(function(){document.getElementById('s').src='/screen.bmp?'+Date.now();"
    "fetch('/status').then(r=>r.text()).then(x=>document.getElementById('t').textContent=x);},1000);</script>"
    "</body></html>";
  wifiServerObj->send(200, "text/html", html);
}

void startWifiPage() {
  if (wifiPageOn) return;
  if (wifiServerObj == nullptr) {
    wifiServerObj = new WebServer(80);   // v35: lazy, see the header
    wifiServerObj->on("/", handleWifiRoot);
    wifiServerObj->on("/screen.bmp", handleScreenBmp);
    wifiServerObj->on("/status", []() { wifiServerObj->send(200, "text/plain", wifiStatusText()); });
  }
  WiFi.mode(WIFI_AP);
  WiFi.softAP("FlareBuddy", "flare1234");
  wifiServerObj->begin();
  wifiPageOn = true;
  wifiStartMs = millis();
  lastActivityMs = millis();
  Serial.println("Wi-Fi screen page ON: join 'FlareBuddy', open 192.168.4.1");
}

void stopWifiPage() {
  if (!wifiPageOn) return;
  wifiServerObj->stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  wifiPageOn = false;
  Serial.println("Wi-Fi screen page OFF");
}

// Called at the top of every loop pass, whatever the mode: serve
// any waiting page request and enforce the 5-minute auto-off.
void handleWifiPage() {
  if (!wifiPageOn) return;
  wifiServerObj->handleClient();
  if (millis() - wifiStartMs >= 300000UL) {
    stopWifiPage();
    if (settingsState == 9) forceRedraw = true;
  }
}

void setup() {
  Serial.begin(115200);
  // T-Display screen wiring: data on GPIO 19, remap SPI before tft.init.
  SPI.begin(18, -1, 19, 5);   // SCK 18, no MISO, MOSI 19, SS 5
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BATT_EN_PIN, OUTPUT);
  digitalWrite(BATT_EN_PIN, HIGH);   // power the battery divider
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  pinMode(BTN_A, INPUT_PULLUP);
  pinMode(BTN_B, INPUT);
  // Both buttons are active-low with board pull-ups, so the resting
  // level is HIGH (btn35Idle's initial value). It is NOT learned at
  // boot: the both-hold restart can leave a button held during the
  // learn window, which taught "pressed" as resting and inverted the
  // button for the whole boot (the v9 deaf-menu bug).
  tft.init(135, 240);
  tft.setRotation(2);
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setTextSize(1);
  tft.setCursor(8, 100);

  // Load saved settings and decide this boot's mode.
  prefs.begin("hcaller", true);
  String saved = prefs.getString("btname", "");
  haveSavedAddr = prefs.getBytes("btaddr", savedAddr, 6) == 6;
  bool forceSelect = prefs.getBool("btselect", false);
  bool wantMenu = prefs.getBool("menu", false);
  wheelOffsetFt = prefs.getFloat("offset", 0.0);
  sensorSel = prefs.getUChar("sensor", 0);
  volStep = prefs.getUChar("vol10", 10);   // v34: new key, default = full
  if (volStep < 1 || volStep > 10) volStep = 10;
  flipDisplay = prefs.getUChar("rot", 0) != 0;
  ladderSel = prefs.getUChar("ladder", 1);   // v34: FULL RANGE is the default
  if (ladderSel > 1) ladderSel = 1;
  tkoMute = prefs.getUChar("tkomute", 1) != 0;   // v34: default ON
  rptSec = prefs.getUChar("rptsec", 3);          // v34: default 3 s
  if (rptSec != 0 && rptSec != 3 && rptSec != 5) rptSec = 3;
  prefs.end();
  if (flipDisplay) tft.setRotation(0);   // before anything is printed
  strncpy(savedName, saved.c_str(), sizeof(savedName) - 1);
  if (forceSelect || wantMenu) {
    prefs.begin("hcaller", false);
    prefs.putBool("btselect", false);   // consume the requests
    prefs.putBool("menu", false);
    prefs.end();
  }
  selectMode = forceSelect || savedName[0] == '\0';
  if (!selectMode && wantMenu) settingsState = 1;
  applySensor();

  a2dp_source.set_on_connection_state_changed(on_connection_state_changed);
  a2dp_source.set_data_callback_in_frames(get_sound_data);
  applyVolume();   // v34
  a2dp_source.set_ssid_callback(ssidCallback);
  a2dp_source.set_discovery_mode_callback(discoveryModeCallback);

  if (selectMode) {
    buttonsArmed = false;
    tft.print("BT SETUP...");
    Serial.println("Height caller v37: device selection mode");
    a2dp_source.set_auto_reconnect(false);   // selection must discover
    a2dp_source.start();   // discovery only; ssidCallback records devices
  } else if (settingsState == 1) {
    buttonsArmed = false;
    tft.print("SETTINGS...");
    Serial.println("Height caller v37: settings menu");
    // Bluetooth is NOT started in the menu; it starts only if the user
    // picks BT DEVICE (enterBtSelect) - still one start() per boot.
  } else {
    strncpy(targetName, savedName, sizeof(targetName) - 1);
    tft.print("STARTING BT...");
    Serial.print("Height caller v37, Bluetooth target: ");
    Serial.print(targetName);
    Serial.print(", wheel offset ");
    Serial.print(wheelOffsetFt, 1);
    Serial.print(" ft, sensor ");
    Serial.print(sensorSel == 1 ? "TFmini Plus" : "ultrasonic");
    Serial.print(", ladder ");
    Serial.print(ladderSel == 1 ? "full range" : "original 20 ft");
    Serial.print(", takeoff mute ");
    Serial.print(tkoMute ? "on" : "off");
    Serial.print(", repeat ");
    Serial.print(rptSec);
    Serial.print(" s, volume step ");
    Serial.println(volStep);
    armAutoReconnect();   // page the picked device's address (v28)
    a2dp_source.start(targetName);
  }
  Serial.println("Setup done");
}

void loop() {
  handleWifiPage();   // v34: serve the screen page + enforce its auto-off
  // After polling, draw a settings screen ONLY if the UI is still on
  // it - a button press may have changed state (DONE, choosing an
  // entry), and the incoming screen must get the forceRedraw.
  if (selectMode) {
    pollButtonsSelect();
    if (selectMode) drawSelectScreen();
    delay(80);
    return;
  }
  if (settingsState == 1) {
    pollButtonsMenu();
    if (settingsState == 1 && !selectMode) drawMenuScreen();
    delay(80);
    return;
  }
  if (settingsState == 2) {
    pollButtonsOffset();
    if (settingsState == 2) drawOffsetScreen();
    delay(80);
    return;
  }
  if (settingsState == 3) {
    pollButtonsSensor();
    if (settingsState == 3) drawSensorScreen();
    delay(80);
    return;
  }
  if (settingsState == 4) {
    pollButtonsDisplay();
    if (settingsState == 4) drawDisplayScreen();
    delay(80);
    return;
  }
  if (settingsState == 5) {
    pollButtonsLadder();
    if (settingsState == 5) drawLadderScreen();
    delay(80);
    return;
  }
  if (settingsState == 6) {
    pollButtonsZero();
    if (settingsState == 6) drawZeroScreen();
    delay(80);
    return;
  }
  if (settingsState == 7) {
    pollButtonsTakeoff();
    if (settingsState == 7) drawTakeoffScreen();
    delay(80);
    return;
  }
  if (settingsState == 8) {
    pollButtonsRepeat();
    if (settingsState == 8) drawRepeatScreen();
    delay(80);
    return;
  }
  if (settingsState == 9) {
    pollButtonsWifi();
    if (settingsState == 9) drawWifiScreen();
    delay(80);
    return;
  }
  pollButtonsNormal();
  float d = readCm();
  unsigned long now = millis();
  // Validity cap is sensor-aware (v17): the ultrasonic's no-echo
  // default sits at ~604 cm, so its readings cap at 600; the TFmini
  // cap is 1550 cm (v20 - past its 12 m rating; the strength gate
  // still decides which frames count).
  bool valid = (d > 0 && d < (sensorSel == 1 ? 1550 : 600));
  if (valid) {
    lastValidMs = now;
    // v34: only a FRESH frame enters the median. The TFmini path
    // returns its last frame for up to 300 ms, and re-pushing that
    // cached value made the filtered height trail reality; the
    // ultrasonic measures on every call, so its reads are always
    // fresh. Brief dropouts (water, ice) simply pause the window:
    // the last good height holds and nothing resets for 3 s.
    static unsigned long lastPushedLidarMs = 0;
    bool freshFrame = true;
    if (sensorSel == 1) {
      freshFrame = (lastLidarMs != lastPushedLidarMs);
      if (freshFrame) lastPushedLidarMs = lastLidarMs;
    }
    if (freshFrame) winPush(d);
    float h = winMedian() / 30.48 - wheelOffsetFt;
    lastGoodFt = h;
    // v34 flight state machine (takeoff mute). The ground latch
    // needs 2 continuous seconds at wheel height <= 0.5 ft, so a
    // bounce or a firm arrival that lifts straight off never
    // latches. Leaving the latch starts a TAKEOFF (silent while
    // the mute is on); the caller re-arms above the zone exit, or
    // - touch-and-go - after a sustained 2 s descent back through
    // the ladder from at least a foot below the takeoff peak.
    if (h <= 0.5) {
      if (groundSinceMs == 0) groundSinceMs = now;
      if (now - groundSinceMs >= 2000 && flightState != FS_GROUND) {
        flightState = FS_GROUND;
        Serial.println("Flight state: GROUND");
      }
    } else {
      groundSinceMs = 0;
      if (flightState == FS_GROUND && h > 1.0) {
        flightState = FS_TAKEOFF;
        takeoffPeakFt = h;
        descendSinceMs = 0;
        Serial.println("Flight state: TAKEOFF");
      }
    }
    if (flightState == FS_TAKEOFF) {
      if (h > takeoffPeakFt) takeoffPeakFt = h;
      if (h > zoneExitFt()) {
        flightState = FS_ARMED;
        Serial.println("Flight state: ARMED (above zone)");
      } else if (h <= zoneEnterFt() && h < takeoffPeakFt - 1.0) {
        if (descendSinceMs == 0) descendSinceMs = now;
        if (now - descendSinceMs >= 2000) {
          flightState = FS_ARMED;
          Serial.println("Flight state: ARMED (descent)");
        }
      } else if (h >= takeoffPeakFt - 0.5) {
        descendSinceMs = 0;
      }
    }
    if (h > zoneExitFt()) {
      if (inZone) { inZone = false; announcedBand = -1; winCount = 0; lastSpokenBand = -1; suspectBand = -1; }
    } else if (h <= zoneEnterFt()) {
      int band = ladderBand(h);       // the callout whose band h is in
      if (!inZone) {
        inZone = true;
        if (h - band > 1.0) {
          // Entered well above the band's number (full range arms
          // at 50 but first calls 40): stay silent now and let the
          // descent rule speak the band as its number is crossed.
          announcedBand = band + (band >= 20 ? 5 : 1);
        } else {
          announcedBand = band;
          if (isCallout(band)) speakBand(band, now);
        }
      } else if (band < announcedBand && h <= band + 0.9) {   // v34: 0.1 ft past the boundary (was 0.2)
        announcedBand = band;         // descended to a new callout
        if (isCallout(band)) speakBand(band, now);
      } else if (band > announcedBand && h >= band + 0.1) {   // v34: tightened with the descent side
        announcedBand = band;         // floated back up to a callout
        if (isCallout(band)) speakBand(band, now);
      }
    }
    // enterFt < h <= exitFt is a dead band so the zone edge does not flap.
    // Squelch watchdog (v18): a step speakBand() suppressed is
    // watched here. If the readings hold at that level for 750 ms
    // it was real after all - speak the current band once and
    // re-sync. If they return near the last spoken band, forget
    // the episode silently; if they settle somewhere else
    // implausible, watch that level instead.
    if (suspectBand >= 0) {
      if (announcedBand == suspectBand) {
        if (now - suspectSinceMs >= 750) {
          fireCallout(suspectBand);
          lastSpokenBand = suspectBand;
          lastSpokenMs = now;
          suspectBand = -1;
        }
      } else if (abs(announcedBand - lastSpokenBand) <= 1) {
        suspectBand = -1;
      } else {
        suspectBand = announcedBand;
        suspectSinceMs = now;
      }
    }
  } else {
    if (inZone && now - lastValidMs > 3000) {
      inZone = false;
      announcedBand = -1;
      winCount = 0;
      lastSpokenBand = -1;
      suspectBand = -1;
    }
  }
  // The moment audio is genuinely live, announce the current height
  // once - the pilot should not have to wait for the next foot to know
  // the caller is with him.
  if (!liveAnnounced && audioReady()) {
    if (inZone && isCallout(announcedBand) &&
        lastGoodFt - announcedBand >= 0 && lastGoodFt - announcedBand <= 1.0) {
      fireCallout(announcedBand);
      lastSpokenBand = announcedBand;
      lastSpokenMs = now;
      suspectBand = -1;
    }
    liveAnnounced = true;
  }
  // v30: connection proof beep. The v29 beep fired the instant
  // audio first came up and was never heard - too early in the
  // connection's life (see the header). Now it waits for 1.5 s of
  // continuous audio readiness before starting.
  if (audioReady()) {
    if (audioReadySinceMs == 0) audioReadySinceMs = now;
  } else {
    audioReadySinceMs = 0;
  }
  if (!connectBeepDone && audioReadySinceMs != 0 &&
      now - audioReadySinceMs >= 1500) {
    beepMotifsLeft = PROOF_BEEP_MOTIFS;   // v31: six double beeps
    connectBeepDone = true;
    Serial.println("Proof beeps started");
  }
  // v31: feed the proof motifs into the queue one at a time as
  // room frees up - a motif is beep, 0.1 s pause, beep, 0.4 s gap
  // (0.8 s in all), so the six take about 5 s. A height callout
  // queued in the meantime just delays the next motif a little.
  if (beepMotifsLeft > 0) {
    int usedSegs = (segTail - segHead + 6) % 6;   // queue holds 5
    if (5 - usedSegs >= 4) {
      queueSegment(nullptr, 6615, 1500.0);    // beep
      queueSegment(nullptr, 4410, 0.0);       // 0.1 s pause
      queueSegment(nullptr, 6615, 1500.0);    // beep
      queueSegment(nullptr, 17640, 0.0);      // 0.4 s gap
      beepMotifsLeft--;
    }
  }
  // v34: level repeat. Sitting in the zone at a steady height
  // used to go silent after the first callout; with LEVEL REPEAT
  // set, the current band is spoken again every rptSec seconds.
  // Only while landing-armed (the takeoff mute would gate it in
  // fireCallout anyway), only on a fresh reading, and the timer
  // restarts at every real callout (lastCalloutMs).
  if (rptSec > 0 && !calloutsMuted() && inZone &&
      isCallout(announcedBand) && announcedBand >= 1 &&
      lastGoodFt > 1.0 && audioReady() &&
      now - lastValidMs < 1000 &&
      now - lastCalloutMs >= (unsigned long)rptSec * 1000UL) {
    fireCallout(announcedBand);
  }
  drawScreen();
  delay(20);   // v34: 20 ms loop (was 50) for the delay tightening
}
