# Testing Terminal Dogma

## Host tests

Run the canonical host test suite:

```bash
bash tests/run.sh
```

This builds `tests/c/test_logic.c` against `src/c/td_logic.c` with the host C compiler (`-Wall -Wextra -Werror`) and runs `tests/js/test_phone.js` with Node against `src/pkjs/phone.js`. Neither needs the Pebble SDK.

**C tests cover:**

- Settings defaults, migrations, clamping, and avoiding flash writes for identical values.
- Weather freshness bands, timestamp validation, clock skew, cache recovery, refresh pacing, and bounded retry behavior.
- Missing health data, battery states, clock formatting, and link-flap filtering.
- MAGI votes and the launch/recovery transition state machine, including cooldown, cancellation, low battery, Quick View, and non-advancing clocks.
- Shake-to-show settings and migrations, forecast validation and expiry, weather labels and conversion, and heart-rate statistics with gaps, and bucketing per-minute history (invalid and out-of-window minutes skipped).
- Shake-screen transitions: every transition's duration, Shuffle's pick (always valid, never the same twice in a row, kept for the return), open, hold, reverse return, early return on another shake, reversing during the opening, debounce, and hard-cut behavior with animations off or low battery.
- Steps pace (rail fill, marker, ahead/behind text), second-zone formatting, next sunrise/sunset choice, the disconnect alert timing, and glyph coverage for every string drawn in the 3x5 HUD font.
- Disconnect alert policy: arming at startup offline and when enabled mid-outage (10-second floor), once per outage, Quiet Time, and silent relaunch in the same outage (marker accepted, rejected when absent, in the future or older than 6 hours).
- Second-zone offset handling: store, clear on unavailable or invalid, clear on city change, keep on weather-only messages.

**JavaScript tests cover:**

- Recovering settings from the watch when phone storage is empty or corrupt.
- AppMessage serialization, bounded retries, lost callbacks, and same-kind coalescing.
- Weather caching and refresh behavior, including incomplete hourly forecasts, stale readings, request failures, and geolocation timeouts.
- Forecast encoding and validation, shake settings, and the configuration page.
- Second-zone offsets across daylight saving, with Intl forced to fail: no standard-time fallback, explicit unavailable on settings, weather and recovery sends; offsets withheld until the watch has acked or reported the city; weather-only sends never carry settings; recovery of the city from the watch after phone storage loss.
- Sunrise/sunset accuracy against published times, and the once-a-day location lookup on the plugin weather path.

## Not covered by host tests

The host suite covers decisions in `td_logic.c`, not the full Pebble runtime. For 1.0.23, 735 C and 174 JS checks passed and a clean Pebble SDK 4.44 build succeeded. On the built PBW in private Emery QEMU, a mismatched city update left the displayed clock intact and a matching unavailable update cleared it. With debugger-injected offline state, changing the alert setting armed the native timer and showed the inverted `LINK LOST` plate; after the delay the timer completed and marked the alert handled. This does not verify a Bluetooth transition or physical vibration. Physical-watch checks:

- Disconnect alert on: start the face with the phone disconnected (expect one buzz about 10 s later); enable it from the phone mid-outage; reconnect within 10 s (silent); enable Quiet Time (silent, and no late buzz); switch to another watchface and back during the outage (silent).
- Second zone on: change city and confirm the old city's time never shows; force Intl failure on the phone if possible and confirm the zone clears.

## Emery emulator checks

With the Pebble SDK and Emery emulator available:

```bash
pebble build
PBW="build/$(basename "$PWD").pbw"
pebble install --emulator emery "$PBW"
pebble emu-tap --emulator emery
pebble screenshot --emulator emery emery.png
```

The PBW filename uses the checkout directory name. To test Shake to show, enable it in the watchface settings, trigger a tap with `pebble emu-tap --emulator emery`, then check the selected screen. Trigger another tap after the first 1.5 seconds to test early return. To reverse during opening, trigger the second tap after the debounce interval but before the opening transition finishes. Leave the screen open to check the timed return. Also check the hard cut with animations Off or low battery.

The emulator may have no Pebble Health history. In that case the heart-rate screen should say `NO HEART RATE DATA`; it must not invent readings. Emulator checks do not replace testing on a physical Pebble Time 2.

## 1.0.25 release verification

- Source review of Claude's PR #8 at `3ef7b5079506dc0f14880fa186e0d4021eb227c9` found no release-blocking defects. Reviewed the real drawing dispatch, setting clamps, Shuffle selection, reverse-return state and bounded timer lifecycle. Squash merge `a3ac685b01b5ca720421ff783fb19f1e9065ac17` has identical source contents.
- `tests/run.sh`: 2,239 C checks and 215 JavaScript checks passed. `git diff --check` passed. Clean SDK 4.44 / pebble-tool 5.5.1 build succeeded; the existing forecast tuple-array and linker RWX warnings remain. No GitHub CI checks were reported.
- Candidate/public PBW: 139,636 bytes, SHA-256 `950a4d4b7271965e05671f915c9861377319bb7806fd9e3eef9ef18853333633`. Embedded version `1.0.25`, Emery target and UUID `44201a31-161f-4e94-ad74-24429abe073e` verified.
- Private pristine-flash Emery QEMU captured MAGI Vote, Entry Plug and Umbilical openings, held heart-rate screen, full timed reverse return and early second-shake reverse return. Actual 200x228 QEMU screendumps were captured at about 15 fps and normalized using the SDK's exact Emery backlight mapping; these are emulator frames, not host approximations. The emulator correctly showed no heart-rate data.
- Runtime logs and frames verified Animations Off and Quick View cancel each new transition, and 20% battery opens each with a hard cut. Six Shuffle openings chose `1,2,1,2,1,3`, without adjacent repeats; host tests separately cover reaching all five transitions. Every sampled Shuffle return closed successfully.
- Store authenticated and anonymous readback confirmed 1.0.25 published/listed for Emery, updated transition description with the Hermes explanation preserved, and unchanged Store screenshots. The public PBW matched the tested artifact byte-for-byte and was reinstalled in the emulator.
- Real-watch frame cadence, battery impact and physical shake behavior remain untested. Hermes live phone/plugin acceptance remains as documented for 1.0.24. Transition votes, sync values and power countdowns are decorative, not actual agent approvals or measured reserves.

## 1.0.24 release verification

- PR #7 independently reviewed at `e053988a4c39110b8e0d4c87538575420b78ddd9`; no release-blocking findings. Squash merge `f2355df019fa6c50211ccaab1e2ed7653eb1b633` has identical source contents.
- `tests/run.sh`: 799 C checks and 213 JavaScript checks passed. `git diff --check` passed. No GitHub Actions checks were configured/reported for this PR.
- Clean SDK 4.44 build with pebble-tool 5.5.1 succeeded. Existing forecast tuple zero-length-array and linker RWX warnings remain. PBW retains UUID `44201a31-161f-4e94-ad74-24429abe073e`, Emery target and embedded version `1.0.24`.
- Tested PBW SHA-256: `8d6eca0ee82593d0e9541856283293125c9c478282d5f808440acbca487301d5`.
- Private pristine-flash Emery QEMU installed the candidate. Actual framebuffer captures checked the unchanged default face, unread ticker, pending-approval plate, Hermes shake dashboard, timed return, Hermes switched off, and missing-plugin state. Hermes values were injected using AppMessage fixtures, not received from a live phone plugin. No invented fixture values were used in Store screenshots; existing Store screenshots were preserved.
- Authenticated Store readback confirmed 1.0.24 published and listed for Emery. Anonymous API confirmed the version and new Hermes setup/limitations description; the public PBW matched the tested candidate byte-for-byte (134,753 bytes). The downloaded bytes were reinstalled in private Emery QEMU.
- No physical-watch or live phone/plugin acceptance was performed. Optional-permission prompting, plugin envelope interoperability on a phone, refresh cadence, Bluetooth, Health readings and battery cost remain real-device acceptance items. Emulator fixtures verify watch-side display behavior only.

## 1.0.21 release verification

- `bash tests/run.sh`: 342 C checks and 104 JavaScript checks passed.
- `git diff --check` passed.
- A clean (`pebble clean` followed by `pebble build`) Pebble SDK 4.9.169 build completed. GCC emitted three `-Wzero-length-bounds` warnings at the Pebble `Tuplet` byte-array reads in `receive_forecast` (the SDK declares the variable-length `data` member as `data[0]`); the linker also emitted its RWX LOAD-segment warning. PBW metadata retained UUID `44201a31-161f-4e94-ad74-24429abe073e` and the Emery target.
- The candidate PBW was installed in a private Emery QEMU. The default heart-rate screen opened; timed return, a second-shake return, and reversal during the opening returned to the normal face. The emulator had no Health history and displayed `NO HEART RATE DATA`.
- Version 1.0.21 was verified published and listed on the existing Pebble Store listing.
- No physical-watch test was performed. Real-watch battery cost, timing, Health API behavior, phone GPS, HTTP, and AppMessage behavior remain hardware acceptance items.

## Historical 1.0.18 release verification

- Host tests: 193 C checks and 72 JavaScript checks passed.
- Built with SDK 4.9.169; PBW metadata had the existing UUID and Emery target.
- Private Emery QEMU captures checked the Quiet Time indicator absent, present, and present with Quick View open.
- The on-state was injected into `s_quiet_time` using GDB without changing source or the PBW. This verifies drawing, not a real firmware Quiet Time toggle. The normal minute tick subsequently cleared the injected state using the firmware API.
- A physical-watch Quiet Time on/off check remained outstanding at that release. The indicator could take up to one minute to reflect a toggle.
