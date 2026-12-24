# Firmware

Not written yet. This is the plan it will be written to.

## What it talks to

The box is a wifi access point. Its name is the box's name and its password is `16m-` followed by
the owner's six-digit code. It answers at `http://192.168.4.1/`.

The display joins as an ordinary client and makes one request that never ends:

```
GET /events
```

The box answers with server-sent events. While it is polling the ECU, each sample is one line:

```
data: 12.345,3450,41,9.2,2.812,24.5,82,21,756,13.81,00,0.912,,2.412,
```

in these columns, already scaled:

| Column | |
|---|---|
| `time_s` | The box's clock |
| `rpm` | |
| `tps_raw`, `tps_deg` | Throttle |
| `inj_ms` | Injector time |
| `advance_deg` | Spark advance |
| `water_c`, `air_c` | |
| `baro_mmhg` | |
| `battery_v` | |
| `fgstat_hex` | The ECU's status byte |
| `lambda_1`, `lambda_2` | Empty when there is no reading, or the voltage is outside the calibration |
| `wb1_v`, `wb2_v` | Volts at the controller's output |

Once a second it also sends what it is doing:

```
event: status
data: waiting for the ECU
```

with one of: `starting`, `waiting for the ECU`, `handshake`, `polling`, `running a test`,
`ECU lost`, `line fault: the box cannot hear its own bytes`.

That is everything the first version needs. It never opens `/link` and never posts to `/command`.

Things worth knowing about the box's side:

- **Three listeners at most**, counting the box's own page and anything on `/link`. A fourth
  pushes out the one that has been there longest, which then reconnects and pushes out another.
  So keep it to three: the display, and two of the box's page or other listeners. The app on
  Bluetooth does not count.
- **Lambda comes from the box's calibration.** Set the wideband controller on the box (the app's
  or the page's Tests tab) and the display gets lambda without knowing what controller it is.
- **Lines come at the box's sample rate**, about 30 a second, and stop while the box is not
  polling. A full queue on the box drops samples, not the connection.
- **The box's wifi can be turned off** with a short press of its BOOT button, and it remembers.
  If the display never finds the network, look there first.

## Parts of the program

Laid out like the box's firmware: everything that can be tested on a computer is kept apart from
everything that needs the board.

| Part | Does | Runs on a computer |
|---|---|---|
| `feed` | Turns the bytes of the event stream into readings and status. Rejects a short or damaged line whole. | yes |
| `model` | Latest readings with their ages, the 30-second lambda trace, which warnings are up and which have been put away | yes |
| `pages` | Draws each page into a 466 x 466 buffer from the model | yes: writes PNGs |
| `settings` | Stored settings, with a version number | yes |
| `net` | Joins the box, holds the request open, reconnects | board only |
| `panel` | Sends the buffer to the AMOLED, sets brightness, shifts the picture against burn-in | board only |
| `input` | The button; touch in setup only | board only |
| `setup` | The access point, setup page and firmware upload | board only |

## Drawing

- Built with PlatformIO for the ESP32-S3, Arduino framework, as the box is.
- The panel's driver chip is a CO5300 on four-line SPI. The maker publishes example code for it.
  Which graphics library to build on gets decided with the board on the bench, not before.
- Pages are drawn with plain shapes and two sizes of one typeface (Barlow Condensed, the one the
  project's site uses, licensed for this). No widget toolkit: five fixed pages do not need one, and
  drawing straight to a buffer is what makes the pages testable as pictures.
- Only what changed is redrawn. The rim arc and the numbers change; the labels do not.
- Ten frames a second is plenty for numbers. The rim arc can follow every sample.

## Tests

- **Feed:** a recording of the box's real `/events` output, plus lines cut short, lines with
  empty lambda columns, and rubbish, as fixtures.
- **Model:** ages, the stale and dead thresholds, each warning going up, being put away, clearing
  and coming back.
- **Pages:** each page drawn from fixed readings and compared with a stored picture. This is also
  how the drawings in screens.md get replaced by the real thing.
- **Against the box:** the box's firmware already builds for the desktop for its own tests. The
  display's `feed` gets run against that, so the two cannot drift apart without a test failing.

## Starting up, in order

1. Panel on, dim, showing the Link page.
2. Button held: setup mode. Otherwise join the stored network.
3. Joined: open `/events`. Not joined after 10 seconds: say so and keep trying.
4. First status line: show the box's words.
5. First sample: go to the page last used.

The aim is readings on the screen within about ten seconds of key on. That is a guess until both
are on a bench together.

## Updates

From the setup page, over wifi, the way the box does it. The board's USB-C port is the fallback
and needs no adapter.
