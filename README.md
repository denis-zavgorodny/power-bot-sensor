# power-bot-sensor

ESP32 firmware that tells the power-bot server whether the mains voltage is
present at home.

The board runs from the router's UPS, so it keeps reporting during an outage.
That lets the server tell "no power" from "no internet": an explicit
`mains: false` means the power is off, silence means the house is unreachable.

## How it works

- A 5 V phone charger plugged into an ordinary socket (**not** the UPS) feeds
  GPIO27 through a 5 V → 3.3 V converter. Voltage on the pin = mains is on.
- The input is sampled every 100 ms; a new level must hold for 2 s to count.
- The state is sent to `POST /sensor` at once when it changes and every 30 s:

  ```http
  POST /sensor
  API-KEY: <same key as the Raspberry Pi uses for /ping>
  Content-Type: application/json

  {"mains": true, "source": "power-sensor"}
  ```

  The server considers a reading older than 120 s stale.
- Failed sends are retried after 2, 4, 8, 16, then every 30 s.
- HTTPS only. The firmware trusts the Let's Encrypt roots ISRG Root X1 and X2
  ([include/root_ca.h](include/root_ca.h)), so certificate renewals need no update.
- A hardware watchdog restarts the board if the firmware hangs; the board also
  restarts when nothing was delivered for 15 minutes.

## Hardware

- ESP32 DevKit V1 (ESP32-WROOM-32, 30 pins)
- A 5 V → 3.3 V converter module (DC-DC or an AMS1117-3.3 board)
- An old 5 V USB charger and a USB breakout or a cut cable
- Power for the board from the router's UPS (USB 5 V, or 12 V through a 5 V buck converter)

### Wiring

On the DevKit V1 both pins are on the VIN row: counting from the USB end,
GND is the 2nd pin and D27 the 6th.

```
Charger +5V ──── IN+ [5V → 3.3V] OUT+ ──── D27 (GPIO27)
Charger GND ──── IN−              OUT− ──── GND (ESP32)
```

- Measure the converter's output before connecting it: it must be 3.2–3.4 V.
  Adjustable modules (MP1584, LM2596) do not come set to 3.3 V. The ESP32 pins take
  at most 3.6 V; never connect 5 V to a GPIO.
- The converter's ground must be joined to the ESP32's GND.
- The firmware enables the pin's internal pull-down (`MAINS_PIN_PULLDOWN` in
  [include/config.h](include/config.h)), so the pin drops to LOW within the 2 s
  debounce after an outage instead of holding on the capacitors' charge.

A 10k/20k resistor divider (charger +5V → 10k → D27 → 20k → GND) works too;
then set `MAINS_PIN_PULLDOWN` to `false`.

### LED (GPIO2)

| LED | Meaning |
|---|---|
| on | mains on, server reached |
| short blink every 2 s | mains off, server reached |
| slow blink (1 s) | sending to the server fails |
| fast blink | no Wi-Fi |

## Setup

1. Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html):

   ```bash
   brew install platformio
   ```

2. Create the secrets file and fill it in:

   ```bash
   cp include/secrets.example.h include/secrets.h
   ```

   `include/secrets.h` is ignored by git; this repository is public.
   The build stops with an error if the file is missing or a value is empty.

3. Flash over USB and watch the log:

   ```bash
   pio run -e esp32dev -t upload
   pio device monitor
   ```

   If the board does not show up as `/dev/cu.usbserial-*` or `/dev/cu.wchusbserial*`,
   use a USB cable that carries data, not a charge-only one.

### Updates over Wi-Fi (OTA)

Once the board runs this firmware and is on the same network:

```bash
POWER_SENSOR_OTA_PASSWORD='<OTA_PASSWORD from secrets.h>' pio run -e ota -t upload
```

The board is found as `power-sensor.local`.

## Tests

The debounce and send-scheduling logic lives in `lib/` without Arduino
dependencies and is tested on the computer:

```bash
pio test -e native
```

On macOS, if linking fails with `tapi error: malformed file ... unknown architecture`,
the Command Line Tools SDK does not match the compiler; point it at Xcode's SDK:

```bash
SDKROOT=$(xcrun --sdk macosx --show-sdk-path) pio test -e native
```

### End-to-end tests on a virtual bench

`e2e/` tests the whole firmware with [esp-test-bench](https://github.com/denis-zavgorodny/esp-test-bench):
the bench build (`pio` env `bench`) runs in an ESP32 emulator, the test drives
GPIO27 as the mains input, watches the LED and plays the `/sensor` server, all
on emulated time. They check that the state is reported with the API key after
start, that an outage is reported once it has lasted 2 s and a shorter dip is
not, that power coming back is reported, the 30 s heartbeat, the 2-4-8 s
retries, the LED (on, a short blink every 2 s with the mains off, a slow
blink while reports fail), and that a server whose certificate the firmware
does not trust is refused and never gets the API key.

The bench build never contains `include/secrets.h` or the real server's
address: [include/bench_config.h](include/bench_config.h) gives it the bench's
Wi-Fi, a test CA and a fake server at `10.0.2.1`.

Needs Python 3.10+, Node.js 22.18+ and PlatformIO:

```bash
python3 -m venv .venv
.venv/bin/pip install -r e2e/requirements.txt
.venv/bin/pytest e2e
```

The first run builds the firmware and downloads the emulator; the ten tests
take about two minutes. A failing test prints a timeline of what the
firmware did and leaves its recording in `.esp-test-bench/reports/`.

## Checking it end to end

1. Unplug the charger: within ~2 s the log shows `Mains off` and `POST /sensor ... -> 200`;
   the server's `/status` returns `"state": "off"`.
2. Plug it back: `"state": "on"`.
3. Disconnect the router from the internet for over 2 minutes: `/status` returns
   `"state": "unknown"` and the bot does not announce an outage.
