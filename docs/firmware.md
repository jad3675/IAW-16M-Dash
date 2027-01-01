# Firmware

Version 0.3. What has been tried, and on what:

| Part | State |
|---|---|
| Reading the box's stream | Tested on a computer, including against the box's own source that writes it |
| Readings, ages, link state, warnings, pages, brightness steps, what the button means | Tested on a computer |
| Drawing the pages | Tested on a computer; the pictures in [screens.md](screens.md) are its output |
| Panel, setup page, stored settings, joining the box, its status messages | Work on the real board (0.1, 30 December 2026) |
| Live readings from an ECU | Not yet seen on the board |
| Setup from the Link page, the code to scan (0.2) | Compile, and tested on a computer. Not yet run on a board. |
| Going back to the old firmware (0.3) | The code from `main.cpp` was run in Espressif's emulator with the real loader: kept when told to, and back to the old version after a crash and after a hang. Not yet run on a board. |
| The PWR button, and stopping it turning the board off (0.3) | Compile. From the maker's hardware reference and the power chip's driver. Not yet run on a board. |
| Refusing a file that is not this firmware (0.3) | Tested on a computer on the real files |
| Loading new firmware from the setup page | Not yet tried |

## Building and loading

```
python3 run_tests.py              # tests; needs g++
python3 run_tests.py --pictures   # tests, then redraw docs/screens/*.png; needs Pillow
cd firmware
pio run                           # build; needs PlatformIO
pio run -t upload                 # load over the board's USB-C port
pio device monitor                # what it says while it runs
```

If the upload cannot find the board, unplug it, hold its BOOT button, plug it back in, and try
again. After the first load, new firmware can go in from the setup page.

Without PlatformIO, the whole thing can be loaded from one file with Espressif's `esptool`:

```
pip install esptool
esptool --chip esp32s3 write_flash 0x0 16M-Dash-firmware-0.3-full.bin
```

The `-full` file is the bootloader, partition table and firmware together, for a first load at
address 0; the address must be `0x0`, or the board shows nothing. It clears the stored settings. The plain `.bin` is the firmware alone, for the setup page's "Load new firmware", or over
USB at `0x10000`, which keeps the settings. Use `0x10000` only on a board that has never been updated
over wifi: after that the running copy may be in the other slot, and the one loaded by cable is not
started. The `-full` file always works.

With nothing installed, Espressif's page at https://espressif.github.io/esptool-js/ does the same from
Chrome or Edge. Change its address box, which starts at `0x1000`. Unplug the board and plug it back in
afterwards.

With the box's repo cloned beside this one (or its path in `M16_BOX`), the tests also run the
box's own `m16_text.h` and check that every line it writes is read back as the values the box
meant. Without it that check is skipped and the run says so.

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

That is everything this version uses. It never opens `/link` and never posts to `/command`.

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

## How it treats what it reads

- A line is taken whole or not at all. Fifteen columns, each a plain number in a sane range, the
  status as two hex digits; only the four wideband columns may be empty. Anything else is counted
  and dropped, and the last good reading stands until it ages out.
- A reading is white for one second, grey until three, and then gone: the Link page takes over.
- If the stream says nothing for five seconds it is closed and asked for again. The box speaks at
  least once a second, so silence means the connection is dead.
- The display joins whatever network has the stored name with the box's password, and asks the
  access point itself for `/events`.

## Parts of the program

| Where | Does | Runs on a computer |
|---|---|---|
| `firmware/lib/dash/dash_feed` | Turns the bytes of the event stream into readings and status words | yes |
| `firmware/lib/dash/dash_model` | Latest readings and their ages, link state, the 30-second lambda trace, warnings, the settings and their limits | yes |
| `firmware/lib/dash/dash_canvas` | A 466 x 466 picture in memory: arcs, lines, discs, boxes, text | yes |
| `firmware/lib/dash/dash_fonts` | The two Barlow faces as bitmaps, made by `tools/make_fonts.py` | yes |
| `firmware/lib/dash/dash_pages` | Draws each page from the model | yes |
| `firmware/src/main.cpp` | The panel, the wifi and the stream, the button, stored settings, setup mode and firmware upload | board only |
| `firmware/host/` | The tests, and the program that writes the pages as pictures | |

## Drawing

- PlatformIO, the ESP32-S3 Arduino framework, and the GFX Library for Arduino for the panel, set up
  with the numbers from the maker's own example for this board.
- Each frame is drawn whole into memory and sent whole: 15 times a second while readings arrive,
  4 times a second otherwise. If that proves slow on the real panel, the next step is to send only
  what changed.
- Shapes and text are smoothed at their edges by the drawing code itself. Text is two faces,
  Barlow Condensed SemiBold Italic for numbers and Barlow Medium for names, both under the SIL
  Open Font License (`tools/fonts/OFL.txt`).
- The large number sizes hold only digits, the point and the minus sign, to save space.

## Starting up, in order

1. Panel on at its dimmest.
2. Setup asked for from the Link page, the button held for two seconds, or no box chosen: setup mode. Otherwise look for the stored
   network; the Link page says "Looking for the box".
3. Joined: ask for `/events`. "Found the box".
4. First status line: "Waiting for the ECU", with the box's words beneath.
5. First sample: the page last used.

The aim is readings on the screen within about ten seconds of key on. That is a guess until both
are on a bench together.

## Setup mode and updates

To get there, hold the button for four seconds on the Link page and let go when it says so. The
display restarts into setup. It waits for the button to be let go because the board's BOOT button,
held through a restart, may put the chip in its loading mode. The button on GPIO 16 can also be held for
two seconds from power-up; the BOOT button cannot, for the same reason.

In setup mode the display is an access point called "16M Dash" with a password it makes up each
time and shows on its screen, with a code a phone's camera can scan to join. Its page at `http://192.168.4.1/` lists the wifi networks it can
see, takes the box's code, the battery type, units and the limits, and has a link to load a new
`.bin`. Saving restarts it. Turning the key off leaves setup mode without changing anything.

### New firmware is on trial

With the case closed the USB port is out of reach, so a bad version has to undo itself. The first time
a version that came over wifi runs, the display shows its number, a count down from three minutes, and
asks for a press of a button to keep it. That press shows that the panel, the loop, the wifi and a
button all work. Without it the old version comes back: when the count ends, if it crashes, if it
hangs, or if the key is turned off first. The count runs on its own timer, so a hang does not stop it.

It cannot catch everything. A version that is kept and turns out wrong later stays. If it crashes three
times in a row it starts in setup mode, where another can be loaded. If setup mode itself is broken, the
case has to come open. So try the setup page before relying on a version that changes it.

The setup page refuses the `-full` file, other firmware such as the box's, and anything that is not
firmware.

## The buttons

| | BOOT | PWR |
|---|---|---|
| Short press | next page | page before |
| Long press | dimmer | brighter |
| Four seconds on the Link page, then let go | setup | |
| Any short press with a warning up | puts it away | the same |

PWR goes to the power chip (AXP2101, address 0x34), which turns the board off when it is held. At start
the firmware clears bit 1 of its register 0x22, which stops that, and reads the button through the
TCA9554 expander (0x20, P4, high while pressed). If either chip does not answer, PWR does nothing, BOOT
still works, and it tries again every two seconds.

## Not in this version

- Fault codes (the display would have to ask the box a question).
- The touch screen, GPS, motion sensor, clock, card slot, speaker and microphones on the board.
- Automatic dimming at night.
- Sending only the changed part of the picture.
