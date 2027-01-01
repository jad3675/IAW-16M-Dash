# The pages

Made by the firmware's own drawing code, run on a computer, at the screen's real size of
466 x 466. They are not photographs, and a real panel
will differ in colour and brightness. The numbers in them are made up.
`python3 run_tests.py --pictures` makes them again.

![The five pages](screens/all.png)

## Rules they all follow

- **Black is off.** On an AMOLED a black pixel is unlit, so a black page draws little, runs
  cooler and has the most contrast in daylight.
- **One thing is big.** Each page has a single reading that can be taken in at a glance. The
  rest is for a second look at a stop.
- **White for readings, grey for their names, red for one thing only:** the needle tip on the rim,
  and trouble.
- **Numbers in Barlow Condensed italic**, names in Barlow. Two sizes of each.
- **Nothing important in the outer 20 pixels** except the rim arc, since a bezel or hood may
  shade the edge.
- **Names are words, in lower case.** "water", not "ECT".

## Ride

![Ride](screens/ride.png)

- The middle reading is lambda when the box has a wideband reading, and battery volts when it
  does not.
- Water and volts beneath. Either turns amber or red by the limits in design.md.
- The rim is engine speed, zero at lower left, with the red tip as the needle. The darker red
  stretch is the shift zone; at the shift point the whole rim flashes.
- The scale's top and the shift point are settings. 11,000 and 10,000 here are placeholders.

## Mixture

![Mixture](screens/mixture.png)

- Both wideband inputs. With one fitted, its number is centred and larger.
- The trace is the last 30 seconds of input 1. The green band is the target; the dotted line is
  lambda 1.00.
- A reading the box could not turn into lambda (controller warming up, voltage out of range)
  shows as dashes, never as a number.

## Engine

![Engine](screens/engine.png)

Everything the box polls, for a look at a standstill. Units follow the settings.

## Link

![Link](screens/link.png)

Shown at start-up and whenever readings stop. It says, in the box's own words where it has them,
which of these is true: looking for the box, joined and waiting for the ECU, ECU lost, line fault.

## Warning

![Warning](screens/warning.png)

- Red ring and the reading that tripped it, with the limit it crossed and one plain line about
  what to look at.
- Amber warnings use the same page with an amber ring.
- One press puts it away. It comes back only if the reading recovers and crosses the limit again.
- A red warning that is put away leaves a red dot near the top of the Ride, Mixture and Engine
  pages until it clears.

![Ride with a warning put away](screens/ride-put-away.png)

## Other states

| | |
|---|---|
| ![](screens/ride-no-wideband.png) | No wideband: battery volts take the middle, and air temperature the lower right. Amber here because 12.4 V with the engine running is under the limit. |
| ![](screens/ride-stale.png) | A reading over a second old: everything goes grey, whatever colour it was. After three seconds the Link page takes over. |
| ![](screens/ride-shift.png) | At the shift point the rim flashes red. |
| ![](screens/warning-amber.png) | An amber warning. |
| ![](screens/warning-ecu-lost.png) | The box has said it lost the ECU. |
| ![](screens/link-waiting.png) | Joined to the box, which is waiting for the ECU. The line under the dots is the box's own words. |
| ![](screens/setup.png) | Setup mode. The password is new each time, and the code joins the network when scanned. |
| ![](screens/link-let-go.png) | The Link page with the button held for four seconds. |
| ![](screens/trial.png) | New firmware, the first time it runs. |
| ![](screens/engine-fahrenheit.png) | °F, if chosen in setup. |

## Against burn-in

- The whole picture moves by two pixels every minute, round a small circuit.
- Names and scale marks are drawn in grey, which ages the panel less than white.
- After the engine has been stopped for a minute, the display dims to its lowest level.
