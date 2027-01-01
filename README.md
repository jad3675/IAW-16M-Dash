# 16M Dash

A small round display for the dash of a bike that has a [16M Box](https://github.com/jad3675/IAW-16M-Box)
on it. It joins the box's wifi and shows what the ECU is reporting: mixture, water temperature,
battery voltage, engine speed, and a warning when one of them is somewhere it should not be.

No wire runs between the box and the display. The display needs switched 12 V at the dash and
nothing else.

**Status: it runs.** On 30 December 2026 firmware 0.1 ran on the real board (the -G version): the
panel, setup mode, the wifi and the box's status messages all work. It has not yet shown live
readings from an ECU, been on the bike, or been looked at in the sun. Firmware 0.2 and 0.3
change how setup is reached, add a code to scan, make the PWR button useful and let a bad update
undo itself; none of that has run on a board yet. Every figure that
comes from a maker's page says so, and every guess is marked as a guess.
[docs/open-questions.md](docs/open-questions.md) lists what is still to be found out.

![The five pages](docs/screens/all.png)

## What it is made of

| Piece | What | About |
|---|---|---|
| Screen and processor | Waveshare ESP32-S3-Touch-AMOLED-1.75: 1.75 in round AMOLED, 466 x 466, with the processor, wifi, flash and a USB-C port on one board | $30 to $40 |
| Power | A sealed 12 V to 5 V USB-C converter, the kind sold for motorcycles | $10 |
| Buttons | The board's own BOOT and PWR, through the case | |
| Housing | Printed in ASA: bezel, cup, gasket, bracket | filament |
| Firmware | [firmware/](firmware), version 0.3 | |

No circuit board has to be designed or ordered for the first version. That is on purpose.

## Where to read

| File | What is in it |
|---|---|
| [docs/design.md](docs/design.md) | What it is for, what it shows, how it behaves, what it will never do |
| [docs/screens.md](docs/screens.md) | Each page, drawn at the screen's real size, and the rules behind them |
| [docs/hardware.md](docs/hardware.md) | The board and why, power, the button, wiring, parts list |
| [docs/firmware.md](docs/firmware.md) | How to build and load it, how it joins the box, what it reads, how the code is laid out and tested |
| [docs/enclosure.md](docs/enclosure.md) | The housing: what it has to do, and how |
| [docs/build-plan.md](docs/build-plan.md) | The order to do things in, cheapest test first |
| [docs/open-questions.md](docs/open-questions.md) | What is not known yet |
| [bom.csv](bom.csv) | Parts list |

## Building it

```
python3 run_tests.py            # the tests that need no board; g++ and Python
cd firmware && pio run          # the firmware; PlatformIO
pio run -t upload               # load it over the board's USB-C port
```

The pictures above are made by the firmware's own drawing code, run on a computer
(`python3 run_tests.py --pictures`). They are not photographs of a screen.

## What it needs from the box

Nothing new. The box already serves its readings as lines of text at `/events` for up to three
listeners, with lambda worked out from the calibration it holds. The display is one of the three.
It works with the rev B box as it is, on the firmware it runs now (0.8).

## Licence

MIT, the same as the app and the box.
