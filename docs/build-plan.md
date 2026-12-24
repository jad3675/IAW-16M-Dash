# Build plan

Cheapest question first. Each step can end the project, or change it, before the next one costs
anything.

## 1. One board, on the desk. About $35.

Buy the plain board. Load the maker's demo. Then:

- **Take it outside at noon.** White numbers on black, full brightness, at arm's length, with and
  without a hand held over it as a hood, and through a visor. If it cannot be read, stop here and
  look at the black-and-white memory display in hardware.md.
- **Leave it in a car in the sun** for an afternoon, running. Does it survive, does it dim itself,
  does the picture ghost?
- **Measure what it draws** at 5 V, bright and dim.
- **Measure the board**: diameter, thickness, where the USB-C port, header, buttons and antenna
  are. The housing is drawn from these.

## 2. It joins the box. No more money.

Write `feed`, `model` and one plain page. Board on USB power on the bench, box on the bench with
the bike or the ECU simulator.

- Does it join every time? How long from power to first reading?
- With the phone's app on Bluetooth and the box's page open as well, do all three keep up?
- Walk away with it. Where does the link drop? The dash is perhaps a metre and a half from the
  tail, with an engine in between.

## 3. On the bike, taped on. About $15.

Power converter, fuse, a Superseal on the lead. Dual Lock on the dash surround. Ride with it.

- Can it be read in the place it would live?
- Does the link hold with the engine running? Ignition noise and the rider's body are both
  between the two radios.
- Is the button usable in gloves?

## 4. The real pages

All five, the warnings, setup mode, updates, burn-in protection. Tests as in firmware.md.

## 5. The housing

Draw it from the measurements, print in PETG to try the fit, then in ASA. Hose test before it goes
on the bike.

## 6. Write it up

Photographs, the measured figures in place of the guesses, and a page on the garage site.

## What would change the plan

| Finding | Then |
|---|---|
| Cannot be read in sun even with a hood | Memory LCD, black and white, and a night light |
| Link drops with the engine running | External antenna on the display (the board has the socket), or move the box's antenna end clear of the frame |
| Board cooks | Light-coloured pod, vent, or a spot out of direct sun |
| Three listeners is too few | A box firmware change, small |
