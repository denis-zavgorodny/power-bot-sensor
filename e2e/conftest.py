"""The bench for the sensor's end-to-end tests: the firmware's bench build,
the mains input, the LED and a fake /sensor server."""

from pathlib import Path

from esp_test_bench import bench, parts, platformio, services

PROJECT = Path(__file__).resolve().parents[1]


@bench
def sensor(b):
    b.board("esp32", firmware=platformio(PROJECT, env="bench"))
    # The optocoupler driven by the charger: high while the mains is on.
    b.part("mains", parts.DigitalSource(pin=27, level=1))
    b.part("led", parts.Led(pin=2))
    b.service("api", services.Https("10.0.2.1", ca=b.test_ca))
    b.network(internet=False)


@bench
def sensor_with_untrusted_server(b):
    """The same sensor, but /sensor answers with a certificate from a CA the firmware does not trust."""
    b.board("esp32", firmware=platformio(PROJECT, env="bench"))
    b.part("mains", parts.DigitalSource(pin=27, level=1))
    b.part("led", parts.Led(pin=2))
    b.service("api", services.Https("10.0.2.1", ca=b.foreign_ca))
    b.network(internet=False)


def pytest_configure(config):
    config.addinivalue_line("markers", "slow: runs many minutes of emulated time (pytest -m 'not slow' skips it)")
