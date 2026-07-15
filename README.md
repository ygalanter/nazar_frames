# Meyer Objects (nazar_frames)

A minimalistic wireframe watchface for Pebble smartwatches. Hour and minute
hands are drawn as open rectangular "frames" radiating from a red center
dot; shake or tap the watch to briefly reveal a digital time/date/battery/
Bluetooth overlay.

## Supported platforms

Built with Pebble SDK 4 and targets every platform the modern (Rebble)
toolchain supports, with the analog hands scaled proportionally to each
screen size:

| Platform | Device | Resolution | Shape | Color |
|---|---|---|---|---|
| aplite | Pebble / Pebble Steel | 144x168 | Rectangular | Black & white |
| basalt | Pebble Time / Time Steel | 144x168 | Rectangular | Color |
| chalk | Pebble Time Round | 180x180 | Round | Color |
| diorite | Pebble 2 / 2 SE | 144x168 | Rectangular | Black & white |
| emery | Pebble Time 2 | 200x228 | Rectangular | Color |
| flint | Pebble 2 Duo | 144x168 | Rectangular | Black & white |
| gabbro | Core Time 2 | 260x260 | Round | Color |

Nothing about the layout is hard-coded to a particular screen. The analog hands
are scaled from the window bounds, and the digital overlay sizes its three rows
as a share of the screen height, then fills each one with the largest font that
fits. On the round watches the fit is measured against the chord of the circle
at each row's height rather than a bounding box, so text uses the full width
available without running under the bezel.

## Configuration

Settings are configured through [Clay](https://github.com/pebble-dev/clay),
the standard Rebble configuration framework — no external web page required.
Open the watchface's settings from the Pebble/Rebble mobile app to change:

- **Show second hand** — adds a sweeping second hand (uses more battery).
- **On shake/tap** — what happens when you shake the watch or tap the screen:
  - *Show briefly (auto-hide)* — the digital overlay appears for a few
    seconds, then disappears automatically.
  - *Stick until shaken again* — the overlay stays up until you shake/tap
    again.
  - *Disabled* — shaking/tapping does nothing.

## Building

Requires the [Pebble/Rebble SDK and `pebble` tool](https://help.rebble.io/):

```
pebble build
pebble install --emulator basalt   # or aplite, chalk, diorite, emery, flint, gabbro
```

The resulting `.pbw` in `build/` contains binaries for every target
platform.

## License

MIT — see [LICENSE](LICENSE).

The bundled clock font (`resources/fonts/time.ttf`) is Liberation Sans Bold,
used under the SIL Open Font License 1.1 — see
[resources/fonts/LICENSE.txt](resources/fonts/LICENSE.txt). Only the digits and
the colon are compiled into the app.
