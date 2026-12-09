#pragma once

// ---- Pins ----
// Each pin drives (through a base resistor) the transistor/optocoupler wired
// in parallel with the matching button on the coffee maker.
#define PIN_POWER_BUTTON   25   // power button
#define PIN_COFFEE_BUTTON  26   // brew button
#define PIN_STATUS_LED     2    // onboard LED on most ESP32 DevKit boards

// Level that "presses" the button. HIGH for an NPN/optocoupler driven high.
#define BUTTON_ACTIVE_LEVEL HIGH

// ---- Defaults (can be changed from the web page and are persisted) ----
#define DEFAULT_WARMUP_MINUTES   2      // wait between power on and brew
#define DEFAULT_PULSE_MS         300    // how long each button is "pressed"

// Limits accepted by the settings page
#define MAX_WARMUP_MINUTES       30
#define MIN_PULSE_MS             50
#define MAX_PULSE_MS             3000

// Device name as Alexa hears it ("Alexa, turn on coffee maker").
// If your Alexa is set to Portuguese, use "Cafeteira" instead.
#define ALEXA_DEVICE_NAME "Coffee Maker"

// Network hostname (http://coffeemaker.local)
#define HOSTNAME "coffeemaker"
