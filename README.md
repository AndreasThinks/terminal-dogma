# Terminal Dogma

A watchface for Pebble Time 2 inspired by the control room at NERV HQ in *Neon Genesis Evangelion*.

[Try the watch](https://andreasthinks.github.io/terminal-dogma/) · [Install from the Pebble Store](https://apps.repebble.com/83a45005b95f438590f63b26) · [Latest release and PBW](https://github.com/AndreasThinks/terminal-dogma/releases/latest) · [Settings guide](docs/GUIDE.md)

![Main watchface](emery_screenshot.png) ![Three hours of heart rate](https://github.com/AndreasThinks/terminal-dogma/releases/download/v1.0.26/emery_heart.png) ![MAGI wrist raise](https://github.com/AndreasThinks/terminal-dogma/releases/download/v1.0.27/look.gif)

*Emulator previews: main face, heart rate history and the optional MAGI sweep.*

## Try a shake

Shake once to see your last three hours of heart rate. Shake again to go back, or wait ten seconds and watch the animation run in reverse.

Heading out? Change **Shake to show** to the six-hour forecast to see when rain is due. Choose Steps to compare today's walk with your usual pace at this time of day.

## Raise your wrist

In watchface settings, set **Look detection** to **Backlight** to request light on a gentle wrist raise. **MAGI** adds a brief sweep across the SYNC bar. Look detection is off by default and may shorten battery life when enabled.

## Hermes on the watchface

[Preview Hermes](https://andreasthinks.github.io/terminal-dogma/#hermes) working, replying and asking for approval. Install [Hermes for Index](https://apps.repebble.com/77caeb14dc3f4d3c8367ab82) for a read-only display. For conversations, alerts and actions, see [Hermes Wristbound](https://andreasthinks.github.io/hermes-wristbound/#setup).

## Make it yours

Change the accent colour, add a second city or turn animations off. The [settings guide](docs/GUIDE.md) covers the status indicators, weather and Health permissions, and [optional Hermes setup](docs/GUIDE.md#hermes-optional). You don't need a plugin to use the watchface.

<details>
<summary>Build, test and publish</summary>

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

## Development notes

- Keep `MINUTE_UNIT` for the tick timer unless seconds are explicitly required.
- Use Pebble system fonts for small labels. 1×1 hand-drawn pixel text disappears in QEMU.
- Never show plausible fake data. Missing or stale values render as `--`, `STALE` or grey.
- Settings live on the watch (persist keys 1001, 1003-1009, 1015-1016, 1021 for Hermes and 1022 for Look detection). The hourly forecast is persisted at 1014. The phone sends only values the user actually saved. If phone storage is empty, it asks the watch (`REQUEST_SETTINGS`) instead of pushing defaults.
- Message keys are append-only. The keys used up to 1.0.16 keep their order, so they keep their numeric ids.
- The UUID `44201a31-161f-4e94-ad74-24429abe073e` must not change. It is the existing Store listing.

</details>

## License

There is no `LICENSE` file. Public repository visibility does not itself grant an open-source license; ask before reusing or redistributing the code or included artwork.
