# Automatic coffee maker (ESP32 + Alexa)

Automates a Mondial Dolce Crema (or any other "non-smart" coffee maker) with an
ESP32 and two transistors (or optocouplers) wired **in parallel** with the
POWER and BREW buttons.

> "Alexa, turn on coffee maker" → presses POWER → waits *N* minutes → presses BREW.

## How it works

| Command | What happens |
|---|---|
| "Alexa, turn on coffee maker" | Pulses POWER, waits the configured time and pulses BREW. When done, Alexa shows the device as "off" again, ready for next time. |
| "Alexa, turn off coffee maker" while waiting | Cancels the sequence and pulses POWER again to turn the machine off. |
| Web page `http://coffeemaker.local` (or the IP) | State, countdown, start/cancel, warm-up and press-length settings, and test buttons for each GPIO. |
| `GET /status` | State as JSON (for other automations). |

Alexa integration uses the [Espalexa](https://github.com/Aircoookie/Espalexa)
library, which emulates a Philips Hue bulb on the local network: no skill and no
cloud needed. After flashing, say "Alexa, discover devices" (or use the Alexa app
→ Add device → Other). The ESP32 and the Echo must be on the same network.

The device is called "Coffee Maker" by default. If your Alexa is set to
Portuguese, change `ALEXA_DEVICE_NAME` in `include/config.h` to `"Cafeteira"`
so it is easy to say.

Settings (warm-up minutes and press length) are stored in flash and survive
reboots. Defaults live in `include/config.h`.

## Flashing

1. Install [PlatformIO](https://platformio.org/) (VS Code or CLI).
2. Copy `include/secrets.example.h` to `include/secrets.h` and fill in your Wi-Fi SSID and password (2.4 GHz network).
3. `pio run -t upload && pio device monitor`
4. The serial monitor prints the IP. Open the page and use **Press POWER / Press BREW** to test the hardware before using Alexa.

Default pins (change them in `include/config.h`): **GPIO 25** = POWER, **GPIO 26** = BREW.
Avoid boot strapping pins (0, 2, 12, 15) and input-only pins (34–39).

## Hardware

### ⚠️ First: safety

The coffee maker runs on mains power. Many appliance boards use a
**transformerless** (capacitive dropper) supply, and in that case the board's
"GND" can sit at mains potential. Therefore:

- Do all measuring and soldering with the coffee maker **unplugged**.
- **Never** connect the ESP32 to your computer over USB while it is wired to a
  powered coffee maker, unless you have confirmed isolation (use an
  optocoupler, see below).
- When in doubt, use an **optocoupler**. It is the recommended option.

### 1. Figure out the buttons

With the board exposed and the machine unplugged, identify the two terminals of
each button. Then, with the machine powered and **carefully** (multimeter only,
don't touch the board), measure:

- The voltage across each button's terminals while released (typically 3.3 V or 5 V from a microcontroller pull-up).
- Which terminal goes to the board's GND (usually one side of every button is common).
- Whether the buttons are **mechanical** (tactile). If they are **capacitive/touch**, a transistor in parallel won't work and the project needs another approach.

Note the polarity: the "+" terminal (pull-up side) and the "−" terminal (GND side).

### 2a. Recommended: optocoupler (PC817 or similar)

Fully isolates the ESP32 from the coffee maker; no common ground needed.

```
ESP32 GPIO25 ──[ 330 Ω ]──► PC817 pin 1 (LED anode)
ESP32 GND    ─────────────► PC817 pin 2 (cathode)
                            PC817 pin 4 (collector) ──► POWER button "+" terminal
                            PC817 pin 3 (emitter)   ──► POWER button "−" terminal
```

Repeat for the BREW button on GPIO26. Things to watch:

- **Polarity matters:** the collector goes to the button's positive side. Reversed, it won't trigger.
- 330 Ω at 3.3 V gives about 6–7 mA through the LED, enough for the PC817 to close the button (which only pulls down a pull-up, µA to a few mA).
- Power the ESP32 from its own supply (USB 5 V), separate from the coffee maker.

### 2b. Alternative: NPN transistor (2N2222, BC547…)

Only use this if you have confirmed the board's GND is safe (transformer or
isolated supply) **and** that one side of the buttons is GND.

```
ESP32 GPIO25 ──[ 1 kΩ to 4.7 kΩ ]──► NPN base
                                     collector ──► POWER button "+" terminal
                                     emitter   ──► POWER button "−" (GND) terminal
ESP32 GND ◄────────── coffee maker board GND (common ground required)
```

- **Base resistor required** (1 kΩ is a good value; it protects the GPIO and the transistor).
- **Common ground required:** without tying the ESP32 GND to the board GND, the transistor has no reference and won't work.
- Check polarity: emitter on the GND side.
- The button voltage should be low (≤ 5 V expected). If you measure much more, stop and use an optocoupler.
- Optional: 10 kΩ between base and emitter to keep the transistor off while the ESP32 boots.

### 3. Fine-tuning

- **Press length:** 300 ms by default. If the machine doesn't register it, increase it on the web page (up to 3 s). If the brew button has a "hold for a long dose" function, keep the pulse short.
- **Warm-up time:** 2 minutes by default. Time how long your machine takes until its "ready" light and adjust it on the page.
- The firmware never presses both buttons at once, and both pins are released at boot before Wi-Fi comes up.

## Limitations

- The firmware doesn't read the machine's real state (whether it's on). If it's already on when you ask for coffee, the POWER pulse will **turn it off**. A future improvement is to read the board's "on" LED (through an optocoupler) to know the state.
- Remember to leave water in the tank and a capsule in place before asking for coffee.

## Layout

```
platformio.ini            build config (ESP32 DevKit, Arduino, Espalexa)
include/config.h          pins, default timings, Alexa name
include/secrets.example.h Wi-Fi credentials template
src/main.cpp              firmware
```
