# power-bot-sensor

ESP32 firmware that tells the power-bot server whether the mains voltage is
present at home.

The board runs from the router's UPS, so it keeps reporting during an outage.
That lets the server tell "no power" from "no internet": an explicit
`mains: false` means the power is off, silence means the house is unreachable.

## How it works

- A 5 V phone charger plugged into an ordinary socket (**not** the UPS) lights
  an optocoupler, which connects GPIO27 to the board's 3V3. Voltage on the pin =
  mains is on.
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
- A PC817 optocoupler (PC817C, EL817 or LTV-817), DIP-4
- A resistor for the optocoupler's LED, 1–2.2 kΩ (for example two 2.1–2.2 kΩ in parallel)
- Optional: a 2.2–10 kΩ pull-down for D27 and a 10 µF capacitor for EN
- An old 5 V USB charger and a USB breakout or a cut cable
- Power for the board from the router's UPS (USB 5 V, or 12 V through a 5 V buck converter)

### Wiring

On the DevKit V1, D27 is on the VIN row: counting from the USB end, GND is
the 2nd pin and D27 the 6th. 3V3 is the 1st pin of the other row.

PC817 pins, seen from the top: 1 (anode, marked with a dot) and 2 (cathode)
on one side, 3 (emitter) and 4 (collector) on the other, 4 opposite 1.

```
Charger +5V ──[1–2.2 kΩ]── 1 anode       4 collector ──── 3V3 (ESP32)
Charger GND ────────────── 2 cathode     3 emitter   ──── D27 (GPIO27)

Optional:  D27 ──[2.2–10 kΩ]── GND (ESP32)      EN (+) ──[10 µF]── GND (ESP32)
```

- **Never join the charger's GND to the ESP32's GND.** The whole point is that
  the charger has no electrical connection to the board.
- Why not a plain 5 V → 3.3 V converter into D27: when the mains comes back
  before the UPS output, the converter back-powers the unpowered chip through
  the pin's protection diode (~2.7 V on the chip's supply), and the chip then
  misses its power-on reset and hangs until EN is pressed.
- The firmware enables the pin's internal pull-down (`MAINS_PIN_PULLDOWN` in
  [include/config.h](include/config.h)): when the optocoupler is dark, it pulls
  the pin to LOW. The optional external pull-down only helps on long wires.
- The 10 µF capacitor on EN (plus to EN, the striped minus to GND) delays the
  chip's start by ~0.1 s after power-up, so a slowly rising UPS output still
  gives a clean reset.
- Check before connecting the board: with 5 V on the input, a multimeter in
  diode mode (red on 4, black on 3) shows ~0.1 V; without it, OL.

A 5 V relay module works the same way: charger on VCC/GND with IN tied to the
charger's GND (low-level trigger), COM to 3V3, NO to D27, and a 2.2 kΩ
pull-down on D27 so the contacts carry ~1.5 mA. A drawing of both is in
[docs/mains-relay-wiring.html](docs/mains-relay-wiring.html).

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
blink while reports fail), that a server whose certificate the firmware
does not trust is refused and never gets the API key, and that the board
restarts when nothing was delivered for 15 minutes.

The bench build never contains `include/secrets.h` or the real server's
address: [include/bench_config.h](include/bench_config.h) gives it the bench's
Wi-Fi, a test CA and a fake server at `10.0.2.1`.

Needs Python 3.10+, Node.js 22.18+ and PlatformIO:

```bash
python3 -m venv .venv
.venv/bin/pip install -r e2e/requirements.txt
.venv/bin/pytest e2e
```

The first run builds the firmware and downloads the emulator; the ten quick
tests take about a minute. The restart test runs 16 minutes of emulated time,
about three minutes on a laptop, and is marked `slow`: `pytest e2e -m "not
slow"` leaves it out. A failing test prints a timeline of what the firmware
did and leaves its recording in `.esp-test-bench/reports/`.

## Checking it end to end

1. Unplug the charger: within ~2 s the log shows `Mains off` and `POST /sensor ... -> 200`;
   the server's `/status` returns `"state": "off"`.
2. Plug it back: `"state": "on"`.
3. Disconnect the router from the internet for over 2 minutes: `/status` returns
   `"state": "unknown"` and the bot does not announce an outage.
