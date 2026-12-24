# Open questions

In the order they matter.

| Question | How it gets answered |
|---|---|
| Can a 700 cd/m² AMOLED be read on a 916's dash at noon? | Build plan step 1. The whole design rests on it. |
| What temperature does the board stand? | The maker does not say. Step 1, and ask them. |
| Does the wifi link hold from tail to dash with the engine running? | Steps 2 and 3. |
| How long from key on to a reading? | Step 2. The aim is ten seconds. |
| What does it draw? | Step 1. |
| The board's real dimensions | Step 1. The maker's page has only a drawing. |
| Does the firmware's panel code work as written? | Step 1. It uses the maker's own settings for this panel, and has only been compiled. |
| How long does a full redraw take? | The whole picture is sent 15 times a second. If that is too slow or tears, only the changed part gets sent. |
| How fast does a static gauge burn into this panel, and does shifting the picture prevent it? | Only time on the bike will say. |
| Where on the bike does it go? | The owner, with the bike in front of him. |
| Automatic night dimming | Not in 0.1; the button steps three levels. The board has no light sensor. Options: by the clock (needs the time set), a photodiode on a spare pin, or leave it to the button. |
| °C or °F | A setting. The drawings use °C because the 916's own gauge does. |
| The warning limits for water and lambda | From the workshop manual and from logs. The defaults are placeholders. |
| Fault codes on the display | Needs the display to ask the box a question. Left for later on purpose. |
| Does the display become the logger (GPS, motion, card)? | Decide after it has been ridden with. It would mean the -G board and a fixed mount. |
