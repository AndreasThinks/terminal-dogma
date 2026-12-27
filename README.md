# Terminal Dogma

A NERV / Evangelion-inspired Pebble Time 2 watchface for **Emery** devices, 200×228.

The face is built as a dense MAGI-style HUD: large readable time, NERV logo block, PWR chevrons, BIO monitor, configurable lower data modules, live weather, and a slanted SYNC rail.

- **Source:** [AndreasThinks/terminal-dogma](https://github.com/AndreasThinks/terminal-dogma)
- **Pebble Store:** [Terminal Dogma](https://apps.repebble.com/83a45005b95f438590f63b26)
- **Latest published version:** 1.0.25

![Terminal Dogma Emery screenshot](emery_screenshot.png)

## Features

- Pebble Time 2 / Emery only.
- Large system-font time display using `LECO_42_NUMBERS`. In 12-hour mode the label reads `LOCAL TIME // AM` or `PM`.
- NERV logo asset and MAGI/PWR HUD framing.
- Battery: PWR chevrons plus a numeric tag in the top corner.
  - `PWR 70%` is the normal state.
  - `LOW 20%` turns yellow at 20% or less.
  - At 10% or less it becomes an inverted red plate.
  - `CHG 40%` shows while charging. `EXT 100%` shows when plugged in but not charging.
- Phone link: the `MAGI` tag becomes `LINK LOST` while the Pebble app is disconnected.
  - Optional **Phone disconnect alert** (off by default). Exact policy:
    - **When:** twice-short buzz once the link has been down for 10 seconds, plus `LINK LOST` as an inverted yellow plate for the first minute of the outage. A link back within 10 seconds cancels it, so a brief flap stays silent.
    - **Armed:** on a disconnect while the face runs; when the face starts while the phone is already disconnected (10 seconds from launch); and when the setting is turned on during an outage (10 seconds from the loss, or about a second later if the outage is already older).
    - **Quiet Time:** checked when the 10 seconds are up. If it is on, there is no buzz, and that outage does not buzz later when Quiet Time ends.
    - **Once per outage:** the buzz is decided once for each outage, whether or not it buzzed. Turning the setting off and on again, or a repeated disconnect callback, does not buzz again. A reconnect ends the outage, so the next loss can buzz.
    - **Relaunching the face:** the outage's start is saved when it is decided, and cleared on reconnect. A relaunch while still offline within 6 hours of that start (for example after another watchface or app was used) stays silent and shows no new plate. If the phone reconnected while the face was not running, the saved marker is stale and the next outage in those 6 hours stays silent too.
- Optional **Second time zone** (off by default): the label above the time reads `LOCAL TIME // TYO 04:05` (or `PM NYC 2:05PM` in 12-hour mode). Choose from 17 cities. The phone works out the city's current UTC offset, daylight saving included, and refreshes it with each weather update.
  - If the phone cannot compute the offset (no Intl time-zone data) it sends an explicit "unavailable" instead of standard time. The watch then shows no second zone and clears the stored offset, rather than showing a time an hour out. Changing city also clears the old offset until the new one arrives.
  - Weather updates carry only the offset, never watch settings. The phone sends an offset only for a city it knows the watch has: one the watch acknowledged, or one the watch reported itself after the phone's storage was lost (the phone then asks the watch for its settings). Until then the second zone stays blank rather than risk another city's offset under this city's label. If the settings send fails, the offset is not sent either.
- Quiet Time: a cyan crescent moon and `QUIET` tag sits in the top bar while Quiet Time is on. It is checked every minute, so it can lag a toggle by up to a minute.
- Honest health data:
  - BIO shows the firmware's filtered heart rate. The SDK guarantees it is at most 15 minutes old.
  - BIO shows `--` when there is no reading. It never holds an old value.
  - Steps show `--` when Health data is unavailable. No placeholder numbers are shown.
- Configurable bottom modules:
  - Date | Steps | Weather
  - Date | Battery | Weather
  - Date | Steps | Battery
- Weather from the Pebble app's weather source (Pebble plugins, mobile app 2.0+) when it can supply the current temperature plus hourly temperature and rain chance. Otherwise, and on older phone apps, the face fetches Open-Meteo itself using the phone's location:
  - The watch keeps the last reading and its observation time, so a relaunch does not blank it.
  - After 60 minutes without an update it turns grey and is labelled `STALE`.
  - After 6 hours it shows `--°`.
  - While the reading is fresh, the column label shows the current hour's condition from the forecast (`CLEAR`, `CLOUD`, `FOG`, `RAIN`, `SNOW`, `STORM`) in yellow instead of `WEATHER`.
- Weather unit setting: Celsius (`18°C`) or Fahrenheit (`64°F`).
- Configurable HUD accent colour: NERV red, Amber, Green, Cyan.
- Configurable SYNC rail source:
  - **Data freshness:** fills after a successful weather update and drains over 30 minutes.
  - **Steps progress:** fills toward a 10,000-step daily goal. It stays empty without Health data.
  - **Battery level:** mirrors the watch battery percentage.
  - **Aesthetic diagnostic:** fixed at 85% for pure HUD flavour.
  - **Steps vs typical day:** fills with today's steps against the watch's own average for a whole weekday or weekend day. A yellow caret and pad mark where you usually are by this time. It stays empty without Health averages.
- Transitions: **Off**, **Subtle** or **Full**, set in the settings page. Full is the default. Details are below.
- Shake to show: shake your wrist to open the heart-rate graph by default, or choose the hourly forecast, today's steps or Hermes in settings. The default transition is Sync Graph. Details are below.
- Optional **Hermes agent** status (off by default). Details are below.

## Look detection (experimental, Time 2)

Off by default. Backlight requests the system light on a calm wrist raise. MAGI adds a short SYNC sweep and header pulse unless Animations is Off. The light still follows system settings. Shake to show remains separate. Leave the arm down briefly between looks; requests have an eight-second cooldown while the face runs.

Off unsubscribes from continuous motion data. Otherwise the detector uses 10 Hz accelerometer data locally, usually batched in fours. It pauses at or below 20% battery, in Quick View, in Quiet Time and during Health-reported sleep. Sleep and Quiet Time are checked at activation and on the minute tick; sampling can take a minute to resume. No detection during boot, recovery animation or a shake screen. Battery impact and false triggers need testing on the wrist.

Detector adapted from John Metsn's [Look to Light](https://github.com/JohnMetsn/look-to-light/tree/834b1167647ad25c281f2db4e2c6de07b5a75896) with reset and saturated rest counter. See [MIT notice](src/c/look.LICENSE).

## Shake to show

The default is **Heart rate, last 3 hours** with the **Sync Graph** transition. In settings, choose **Off**, **Weather, next 6 hours**, **Heart rate, last 3 hours**, **Steps, today**, or **Hermes status**. **Shake transition** picks **Sync Graph**, **Emergency Hex**, **MAGI Vote**, **Entry Plug** or **Umbilical**, or **Shuffle** for a different one each time (never the same twice in a row). Upgrading from 1.0.19 moves its old Off default to Heart rate; an explicit Weather choice remains unchanged.

- **Weather.** The current temperature, the condition for this hour, the first hour with at least a 50% chance of rain (or `DRY 6H`), and six hourly bars with temperature and rain chance. Hours already past are dropped, so an older forecast shows fewer bars. The forecast follows the same freshness rules as the weather reading: `STALE` after an hour, and `NO FORECAST` once it expires at six hours. Beside `PRECIP` it shows the next sunrise or sunset. The phone works these out from your location, looked up at most once a day (no extra network request), and they are hidden during polar day or night.
- **Steps.** Today's steps, your typical count by now and how far ahead or behind you are, one bar per hour since midnight, walked distance (miles with Fahrenheit, otherwise kilometres) and active minutes. Without Health data it says `NO STEP DATA`.
- **Heart rate.** The current BPM as on the BIO monitor, plus 18 ten-minute averages over the last three hours, built from Pebble Health's per-minute history, with max, min, average and how many slots had a reading. Slots without a reading are gaps in the line, never filled in. With no readings at all the screen says `NO HEART RATE DATA`.
- **Sync Graph (about 1.65 s).** A ruled frame opens out of the face, phase-shifted sync waves sweep through it under the EVA 01 badge, then collapse onto the screen's own line (the heart-rate trace, or the tops of the forecast or step bars) before the labels type in.
- **Emergency Hex (about 1.45 s).** Red EMERGENCY hexagons cascade in from the right, with the clock, WARNING and NERV panels among them. They strobe, then drop away left to right to show the screen.
- **MAGI Vote (about 1.6 s).** The face scans out, then BALTHASAR-2, CASPER-3 and MELCHIOR-1 deliberate and vote APPROVE one at a time. At CONSENSUS 3/3 the three panels split apart to show the screen.
- **Entry Plug (about 1.6 s).** Orange LCL floods up over the face, the plug's rainbow interior rushes past while the A10 nerve link sync climbs, then the bands drain off the screen.
- **Umbilical (about 1.5 s).** The power cable ejects from the face, the internal-power countdown runs with its battery cells draining, then the screen powers on from a line in the middle like an old CRT.
- After 10 seconds the same transition plays in reverse back to the face. Shake again to start the return sooner; shaking while the opening is still playing reverses it from the frame on screen. Taps in the first 1.5 seconds are ignored, because one shake fires several.
- The Back button cannot close it: Pebble does not send button presses to watchfaces.
- Quick View closes it, so the face can switch to its compact layout instead of the card covering the screen's lower rows.
- With animations **Off**, or at 20% battery or less, the screen opens and closes with a hard cut and no transition frames. If the battery reaches critical while a transition plays, it cuts to where it was going.
- A running MAGI sequence is cancelled when the screen opens, and recoveries do not animate while it is showing.
- The accelerometer tap service is only subscribed while Shake to show is on. Health is read once when the screen opens, not every frame.

## Transitions

The transitions combine two ideas: a NERV system boot and a MAGI consensus check. Both are drawn on the original face, and both end on it.

- **Full launch sequence (about 1.8 s).** The HUD builds in stages. The time digits are visible from the first frame. The MAGI triad (BALTHASAR-2 / CASPER-3 / MELCHIOR-1) replaces the logo while three real checks resolve:
  - PWR checks the battery.
  - LINK checks the phone connection.
  - DATA checks weather freshness.

  Each check reads `PASS`, `LOW`, `LOST`, `OLD` or `NONE`. The corner tag reports the real tally (for example `MAGI 2/3`), then the logo powers back up. The sequence never waits for GPS and never claims everything is nominal when it is not.
- **MAGI-only response (about 1.25 s).** Only the logo area changes. It is used for a launch in Subtle mode, for a launch at low battery or with Quick View showing, and for a real recovery.
- **When animations play:**

  | Event | What plays |
  |---|---|
  | Face shown | Full sequence, at most once every 30 minutes. The cooldown is persisted, so closing a notification or leaving an app does not replay it. |
  | Phone link back after an outage of 1 minute or more | MAGI-only response |
  | Weather goes from missing or stale to fresh | MAGI-only response |

  - Recoveries are limited to one response per 5 minutes.
  - A routine weather refresh (fresh to fresh) never animates.
  - Nothing animates every minute. A wrist shake only opens the Shake to show screen, when that is turned on.
- **Skips and cancellation:**
  - Battery at 10% or less (not charging): nothing plays.
  - Battery at 20% or less: launch shortens to the MAGI-only response.
  - Quick View: launch shortens to the MAGI-only response, and Quick View appearing during the full sequence cancels it.
  - Changing the animation setting cancels any running sequence. Unloading the face cancels the timer.
- **Off** starts no animation timers. With Shake to show on, Off makes the shake screen a hard cut with a single 10-second timer to return.
- **Frame budget:** one 66 ms app timer while a sequence runs. Each sequence is hard-capped at a fixed number of steps.

## Repository layout

```text
package.json                  Pebble app metadata, capabilities, message keys
src/c/pebble-watchface.c      Native watchface: drawing, services, AppMessage
src/c/td_logic.[ch]           Pure decision logic (settings, weather, health/power
                              formatting, transition state machine); host-tested
src/pkjs/index.js             PebbleKit JS entry point (wires phone.js to Pebble APIs)
src/pkjs/phone.js             Weather fetch, settings page, serialised AppMessage queue
tests/run.sh                  Host tests (C logic with cc, phone logic with node)
resources/images/             NERV logo asset
emery_screenshot.png          App Store screenshot (real Emery emulator framebuffer)
CHANGELOG.md                  Release notes
docs/TESTING.md               Test and emulator-capture procedure
wscript                       Pebble SDK build config
```

## Build and test

```bash
tests/run.sh      # host tests, needs cc and node
pebble build      # writes build/<checkout-directory-name>.pbw
```

Building needs Pebble SDK 4.44+ and pebble-tool 5.1.0+ (for `usesPermissions` and the plugin weather source).

See [docs/TESTING.md](docs/TESTING.md) for emulator capture and what is not covered.

## Publish

Bump the version in `package.json` and build. Refresh `emery_screenshot.png` from a real emulator capture, then publish:

```bash
pebble publish \
  --non-interactive \
  --no-gif-all-platforms \
  --is-published \
  --release-notes 'Release notes here' \
  --screenshots emery_screenshot.png
```

Notes:

- Re-publishing the same version fails. Always bump the version first, and check the latest Store version before choosing it.
- Screenshot filenames must start with the platform name, e.g. `emery_screenshot.png`.
- `pebble publish --description` does not update the public description for an existing app. It is effectively new-app metadata. Use the dashboard for existing app description edits.

## Hermes (optional)

For people who run the [Hermes agent](https://hermes-agent.nousresearch.com/) with the **Hermes for Index** Pebble plugin ([hermes-wristbound](https://github.com/AndreasThinks/hermes-wristbound/tree/main/pebble-plugin)). Everyone else can ignore it: it is **Off** by default, and while it is off the face subscribes to nothing, sends nothing and draws exactly as before.

Turn on **Hermes agent** in settings. The phone then reads the plugin's `hermes/watch` and `hermes/approvals` sources and sends the watch a short summary:

- **Corner tag:** an inverted yellow `WAITING` plate while Hermes waits on you (an approval or a question), an amber `2 UNREAD` plate for unread replies, or cyan `MAGI ...` while it works. Link loss and the MAGI check still take precedence.
- **Time line:** while a reply is unread, `HERMES // ` and the start of the reply replace `LOCAL TIME // ...` (the second zone included) until you read it in Hermes. Reading it on the watch does not mark it read.
- **Approval plate:** a pending approval replaces the NERV logo with the command, its chat and when it expires (Hermes gives up after 5 minutes). Answer it in Pebble's Dashboard or Index: a watchface gets no button presses, so the face only shows it.
- **Hermes status** shake screen: the MAGI triad for state, unread replies and approvals, the latest reply (up to 100 characters), and the oldest pending approval. Without data it says why: plugin missing, permission not yet given, sign-in needed, or no recent read.

Limits: plugins cannot push, so everything is as fresh as the plugin's last refresh (every 1-2 minutes); a read older than 10 minutes is hidden. The summary is kept in RAM only and arrives again whenever the face starts. The face declares the plugin's `ReadHermes` permission as optional, so it is asked for only when the setting is first used, and it never asks for `AnswerApprovals` or `InvokeAction`.

## License

There is no `LICENSE` file. Public repository visibility does not itself grant an open-source license; ask before reusing or redistributing the code or included artwork.

## Development notes

- Keep `MINUTE_UNIT` for the tick timer unless seconds are explicitly required.
- Use Pebble system fonts for small labels. 1×1 hand-drawn pixel text disappears in QEMU.
- Never show plausible fake data. Missing or stale values render as `--`, `STALE` or grey.
- Settings live on the watch (persist keys 1001, 1003-1009, 1015-1016, and 1021 for Hermes). The hourly forecast is persisted at 1014. The phone sends only values the user actually saved. If phone storage is empty, it asks the watch (`REQUEST_SETTINGS`) instead of pushing defaults.
- Message keys are append-only. The keys used up to 1.0.16 keep their order, so they keep their numeric ids.
- The UUID `44201a31-161f-4e94-ad74-24429abe073e` must not change. It is the existing Store listing.
