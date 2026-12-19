# power-bot-sensor

ESP32 firmware that tells the power-bot server whether the mains voltage is
present at home.

The board runs from the router's UPS, so it keeps reporting during an outage.
That lets the server tell "no power" from "no internet": an explicit
`mains: false` means the power is off, silence means the house is unreachable.

## How it works

- A 5 V phone charger plugged into an ordinary socket (**not** the UPS) feeds
  GPIO27 through a 10k/20k voltage divider. Voltage on the pin = mains is on.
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
- Resistors 10 kΩ and 20 kΩ (or 3 × 10 kΩ: two in series make 20 kΩ)
- An old 5 V USB charger and a USB breakout or a cut cable
- Power for the board from the router's UPS (USB 5 V, or 12 V through a 5 V buck converter)

### Wiring

```
Charger +5V ──── 10k ────┬──── GPIO27
                         │
                        20k
                         │
Charger GND ─────────────┴──── GND (ESP32)
```

5 V × 20k / (10k + 20k) ≈ 3.3 V on the pin. Never connect 5 V to a GPIO directly:
the ESP32 pins take at most 3.6 V.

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

## Checking it end to end

1. Unplug the charger: within ~2 s the log shows `Mains off` and `POST /sensor ... -> 200`;
   the server's `/status` returns `"state": "off"`.
2. Plug it back: `"state": "on"`.
3. Disconnect the router from the internet for over 2 minutes: `/status` returns
   `"state": "unknown"` and the bot does not announce an outage.
