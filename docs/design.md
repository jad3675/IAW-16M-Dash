# Design

## What it is for

A 916 has a tachometer and a temperature gauge. It has no voltmeter and nothing that says what the
mixture is doing. The app shows all of it, but a phone on a sport bike's tank is a poor instrument,
and it has to be connected and awake.

This is one small gauge that is always on when the key is, and shows the three or four things worth
a glance: is it charging, is it too hot, is the mixture where it should be, and has anything gone
wrong.

## What it shows

Five pages. One button steps through them. [screens.md](screens.md) has the drawings.

| Page | For | Shows |
|---|---|---|
| Ride | Normal riding | One big reading in the middle (lambda if a wideband is fitted, battery volts if not), water temperature and volts beneath, engine speed as an arc round the rim |
| Mixture | Tuning runs | Lambda for both inputs, large, and the last 30 seconds as a trace against a target band |
| Engine | A look at everything | Water, air, battery, barometer, throttle angle, injector time, spark advance |
| Link | When something is not working | Whether it can see the box, whether the box can see the ECU, signal strength, versions |
| Warning | Itself | Takes over the screen, in red or amber, when a limit is crossed. A press of the button puts it away until the reading recovers and crosses again. |

## How it behaves

- **Key on:** it starts, joins the box's wifi, and shows the Link page until readings arrive. Then
  it goes to the page it was last on.
- **Box not found:** it keeps trying, forever, and says so. It never shows a stale number as if it
  were live: a reading older than one second is drawn grey, and after three seconds it is replaced
  by dashes.
- **ECU lost:** the box says so once a second; the display shows the box's own words.
- **Key off:** power goes. Nothing needs saving. Settings are written only when they change.
- **Night:** three brightness levels on a long press. An automatic one needs a light sensor the
  board does not have; see open questions.
- **Rain and gloves:** the button does everything. The touch screen is not used at all, because
  water on a capacitive screen reads as fingers.

## Warnings

Defaults, all changeable in setup. The battery figures are the ones the voltage light uses.

| Reading | Amber | Red |
|---|---|---|
| Battery, AGM | under 12.6 V | under 12.0 V, or over 15.2 V |
| Battery, lithium | under 12.8 V | under 12.0 V, or over 14.8 V |
| Water | 105 °C | 115 °C |
| Lambda, above a set throttle angle | leaner than 1.05 | leaner than 1.15 |
| Engine speed | shift point: the rim flashes | |
| Link | ECU lost | |

A low battery counts only with the engine running and five seconds after it started, so cranking
and a key-on check with the engine stopped do not set it off. Over-voltage counts at any time. Each
warning has to last a second or more (three to five for a low battery) before it shows. Lean is
judged on wideband input 1.

The water and lambda figures are placeholders to be set from the workshop manual and from what
the bike actually does. They are not advice.

## What it will never do

- **Send anything to the ECU.** It only listens. It has no code for actuator tests, clearing
  faults or setting calibrations, so no bug in it can start one.
- **Pretend.** No reading is smoothed, held or invented to look steady.
- **Need the phone.** Setup is done from any browser, once.

## First-time setup

The same way the box does it. With no box chosen,
or after holding the button for four seconds on the Link page, the display makes its own wifi network,
"16M Dash", and shows a password that is new each time and a code to scan. Join it, open the page it
serves, choose the box's network from a list and
type the box's code. It stores them and restarts. The limits and units are set on the same page,
and new firmware is loaded from it.

## Later, and only if wanted

The board chosen happens to carry a motion sensor, a clock and a memory card slot, and comes in a
version with a GPS receiver. The dash is where GPS can see the sky. So this could become the ride
logger that was being sketched for a rev C box: position, speed, lean, and the ECU's readings on a
card, with real times. None of that is in the first version. It is written down here because it
changes what a rev C box needs to carry: possibly nothing new at all.

Fault codes are also for later. Reading them means asking the box a question (`READ_VARS` over
`/command`), which is still not a command to the ECU beyond what the box already polls, but it
breaks "only listens" on the wifi side and wants its own care.
