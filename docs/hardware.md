# Hardware

## The board

**Waveshare ESP32-S3-Touch-AMOLED-1.75.** From the maker's page, 24 December 2026:

| | |
|---|---|
| Screen | 1.75 in round AMOLED, 466 x 466, 700 cd/m², CO5300 driver over QSPI |
| Touch | Capacitive, CST9217 |
| Processor | ESP32-S3R8, wifi and Bluetooth, 8 MB PSRAM, 16 MB flash |
| Also on it | QMI8658 six-axis motion sensor, PCF85063 clock, memory card slot, AXP2101 power chip, speaker header |
| Power | USB-C, or a 3.7 V lithium cell on a header |
| Pins out | An 8-pin 2.54 mm header with three GPIO and a serial port; pads for I2C and three more |
| Antenna | On the board; a socket for an external one if a resistor is moved |
| Versions | Plain; -B with a plastic case; -G with a GPS receiver and antenna. A separate part, 1.75C, has an aluminium case. |
| Price | $29.99 to $39.99 across the versions |

The **-G** version is the one in use. Its GPS receiver, like the motion sensor, clock and card
slot on every version, is left switched off by this firmware; they are there for the logger idea
in design.md.

Pins the firmware uses, from the maker's hardware reference and `pin_config.h`:

| Signal | GPIO |
|---|---|
| Panel chip select, clock | 12, 38 |
| Panel data 0 to 3 | 4, 5, 6, 7 |
| Panel reset | 39 |
| A button of your own, optional | 16 (the header pin marked IO16) |
| The board's BOOT button, which does the same | 0 |
| The board's PWR button | none: through the TCA9554 expander, P4 |
| I2C: expander, power chip | SDA 15, SCL 14 |

Brightness is a command to the panel, not a pin. On the -G version GPIO 17 and 18, the other two
header pins, may be wired to the GPS receiver, which is why the button is on 16.

### Why this one

- **AMOLED on black.** Lit pixels on a black field keep their contrast in daylight far better than
  a backlit screen of the same brightness, and a mostly black gauge draws little.
- **700 cd/m².** Twice the smaller 1.43 in board from the same maker (350). Whether it is enough
  in direct sun on a 916's dash is the first thing to test; see the build plan.
- **Round, and about the size of a small gauge.** It will look like it belongs.
- **Everything on one board.** Nothing to design, order or solder for the electronics.
- **Somebody has already put this family of board on a motorcycle**: a published handlebar
  navigator uses the 1.75C.

### What is not good about it

- The maker gives **no operating temperature**. A black housing in summer sun gets hot.
- **AMOLED burns in.** A gauge draws the same shapes for hours. The firmware has to shift the
  picture a few pixels now and then and keep static parts dim.
- **Touch is no use on the move.** Hence the button.
- It is a development board. It is not sealed, not potted and not rated for vibration. The housing
  has to do all of that.

### Others looked at

| Board | Why not |
|---|---|
| Waveshare 1.43 in AMOLED | 350 cd/m², half the brightness |
| Waveshare 1.28 in round LCD (the $15 one) | Backlit, small, washes out in sun |
| Sharp memory LCD on a breakout, with any ESP32 | The best thing there is in sunlight and draws almost nothing, but it is black and white, needs a light at night, and means wiring two boards together. The fallback if the AMOLED cannot be read. |
| A transflective colour panel | Sold as bare panels to manufacturers, not as boards |

## Power

Switched 12 V, through a fuse, into a sealed 12 V to 5 V converter that ends in a USB-C plug. The
plug goes into the board inside the housing.

- These converters are a stock motorcycle part: potted, short-circuit protected, built for a
  vehicle's supply. Buying one is better than designing one.
- **Fuse:** 2 A inline, at the 12 V end.
- **Draw:** a guess of 150 to 300 mA at 5 V with wifi on and a mostly black screen. To be measured.
- **Take power from a circuit that is live only with the key on.** The box should be on the same
  switched supply, so both start together.
- **No battery.** The board will run from a lithium cell. A lithium cell in a sealed black pod on
  a dash in July is a bad idea, and nothing here needs one.

## The button

The board's own BOOT and PWR are enough, pressed through the case. A separate sealed momentary button
can be wired between the header pins marked IO16 and G. Go by the marking: the maker's hardware table
numbers IO16 as pin 8, but its schematic and its drawing both put it sixth from the 5V end.
The processor's own pull-up is enough. On the bench the board's own BOOT button does the same.

- Short press: next page, or put a warning away.
- Held for 0.7 seconds: brightness, full to middle to dim and round again.
- Held for four seconds on the Link page, then let go: setup mode.
- Held for two seconds from power-up: setup mode. Not with the BOOT button, which held from power-up
  puts the chip in its loading mode and leaves the screen black.

Where it goes is a housing question: on the pod itself is simplest. A remote button by the left
grip is nicer and is one more wire.

## Wiring, all of it

```
switched 12 V --- 2 A fuse --- [12 V to 5 V converter] === USB-C === [display board]
ground ----------------------- [12 V to 5 V converter]

[display board] header pin IO16 --- button (optional) --- header pin G
```

Two wires to the bike. Use the same connector family as the box's leads: a 2-way Superseal.

## Parts list

[bom.csv](../bom.csv). Only the board's price is from a maker's page; the rest are estimates.

## If it were ever made in numbers

Not now. But the path, so it is written down: the same AMOLED panel is sold bare, and a board of
your own would carry an ESP32-S3 module, the panel's connector and supply, a proper 12 V input
(fuse, reverse and surge protection, a buck regulator), and the button, in the shape of the
housing. That is a rev B-sized job with a fine-pitch connector on it, and only worth it for more
than a handful.
