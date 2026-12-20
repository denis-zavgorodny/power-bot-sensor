#pragma once

#include <stdint.h>

// Non-secret settings. Secrets live in secrets.h.

// Name reported to the server as "source" and used as the mDNS/OTA hostname
// (power-sensor.local).
#define DEVICE_NAME "power-sensor"

// Mains detection: a 5 V phone charger plugged into a socket WITHOUT the UPS,
// followed by a 5 V -> 3.3 V converter, gives 3.3 V on this pin while the
// mains is on. GPIO27 is a plain input that does not affect booting
// (unlike 0, 2, 5, 12, 15).
static const uint8_t MAINS_PIN = 27;

// Enables the internal pull-down (~45 kΩ) on MAINS_PIN, so the pin drops to LOW
// quickly after an outage, while the charger's and converter's capacitors are
// still discharging, and never floats if the wire comes off. Keep it on with a
// converter. With a 10k/20k resistor divider instead, set it to false: the
// pull-down in parallel with 20k would pull the level down to ~2.9 V.
static const bool MAINS_PIN_PULLDOWN = true;

// OTA: how long the board waits for the next chunk of an upload before it
// retries (3 times) and gives up. The host side (espota) waits 10 s per chunk.
static const uint16_t OTA_CHUNK_TIMEOUT_MS = 5000;

// On-board LED of the DevKit V1.
static const uint8_t LED_PIN = 2;

// How often the input is sampled.
static const uint32_t SAMPLE_INTERVAL_MS = 100;

// A new input level must hold this long before it counts as a change.
// Filters out short sags and contact bounce.
static const uint32_t DEBOUNCE_MS = 2000;

// The state is sent at once when it changes and repeated this often.
// The server treats a reading older than 120 s as stale.
static const uint32_t HEARTBEAT_INTERVAL_MS = 30000;

// After a failed send the next attempt waits 2 s, then 4, 8, 16, capped here.
static const uint32_t RETRY_MIN_MS = 2000;
static const uint32_t RETRY_MAX_MS = 30000;

// Restart the board when nothing was delivered for this long. Recovers from
// rare stuck Wi-Fi/TLS states; harmless during a long internet outage.
static const uint32_t RESTART_AFTER_NO_SUCCESS_MS = 15UL * 60UL * 1000UL;

// Hardware watchdog: restarts the board if loop() stops running. Must be
// longer than the slowest HTTPS request (see HTTP_TIMEOUT_MS).
static const uint32_t WATCHDOG_TIMEOUT_S = 60;

// Connect and read timeouts of one HTTPS request.
static const uint32_t HTTP_TIMEOUT_MS = 10000;
