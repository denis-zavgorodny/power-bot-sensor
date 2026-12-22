"""What the sensor reports to the server, and when (README "How it works")."""

POWER_ON = {"mains": True, "source": "power-sensor"}
POWER_OFF = {"mains": False, "source": "power-sensor"}


def test_the_state_is_reported_with_the_api_key_after_start(sensor):
    with sensor.arrange() as given:
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.serial.line("Wi-Fi connected"))

    with sensor.act() as when:
        when.run_for("5s")

    with sensor.assert_() as then:
        then.api.received("POST", "/sensor", json=POWER_ON,
                          headers={"API-KEY": "bench-api-key", "Content-Type": "application/json"})


def test_an_outage_is_reported_once_it_has_lasted_2s(sensor):
    with sensor.arrange() as given:
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.api.received("POST", "/sensor", json=POWER_ON))

    with sensor.act() as when:
        when.mains.set(0)
        when.run_for("6s")

    with sensor.assert_() as then:
        report = then.api.received("POST", "/sensor", json=POWER_OFF, within="4s")
        (cut_at, _), = then.mains.changes()
        # The debounce: a new level counts only after it has held for 2 s.
        assert then.t(report) - cut_at >= 2.0
        then.serial.contains("Mains off")


def test_a_dip_shorter_than_2s_is_not_reported(sensor):
    with sensor.arrange() as given:
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.api.received("POST", "/sensor", json=POWER_ON))

    with sensor.act() as when:
        when.mains.set(0)
        when.run_for("1.5s")
        when.mains.set(1)
        when.run_for("5s")

    with sensor.assert_() as then:
        then.api.never("POST", "/sensor", json=POWER_OFF)
        then.serial.never("Mains off")


def test_power_coming_back_is_reported(sensor):
    with sensor.arrange() as given:
        given.mains.set(0)
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.api.received("POST", "/sensor", json=POWER_OFF))

    with sensor.act() as when:
        when.mains.set(1)
        when.run_for("6s")

    with sensor.assert_() as then:
        then.api.received("POST", "/sensor", json=POWER_ON, within="4s")
        then.serial.contains("Mains on")


def test_the_state_is_repeated_every_30s(sensor):
    with sensor.arrange() as given:
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.api.received("POST", "/sensor", json=POWER_ON))

    with sensor.act() as when:
        when.run_for("95s")

    with sensor.assert_() as then:
        # The next report is planned when the last one has finished, so each
        # gap is 30 s plus one request (a new TLS connection, about 1 s).
        then.api.gaps("/sensor").approx(["31s", "31s"], tolerance="1s")


def test_a_failed_report_is_retried_after_2_4_and_8s(sensor):
    with sensor.arrange() as given:
        given.api.respond("POST", "/sensor", status=500, times=3)
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.serial.line("Wi-Fi connected"))

    with sensor.act() as when:
        when.run_for("25s")

    with sensor.assert_() as then:
        # Back-off plus one request each (about 1 s, see above).
        then.api.gaps("/sensor", first=3).approx(["3s", "5s", "9s"], tolerance="1s")
        then.serial.contains("mains=on -> 200")


def test_the_led_is_on_while_the_mains_is_on_and_reports_get_through(sensor):
    with sensor.arrange() as given:
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.api.received("POST", "/sensor", json=POWER_ON))

    with sensor.act() as when:
        when.run_for("3s")

    with sensor.assert_() as then:
        then.led.is_on()


def test_the_led_blinks_briefly_every_2s_while_the_mains_is_off(sensor):
    with sensor.arrange() as given:
        given.mains.set(0)
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.api.received("POST", "/sensor", json=POWER_OFF))

    with sensor.act() as when:
        when.run_for("6s")

    with sensor.assert_() as then:
        then.led.pattern(over="4s").is_blink(on="100ms", period="2s", tolerance="15ms")


def test_the_led_blinks_slowly_while_reports_fail(sensor):
    with sensor.arrange() as given:
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.api.received("POST", "/sensor", json=POWER_ON))

    with sensor.act() as when:
        when.api.fail(500)
        when.run_for("60s")

    with sensor.assert_() as then:
        # The heartbeat at about 31 s fails; its retries back off 2, 4, 8, then
        # 16 s, so the last 8 s of the act have none to hold the loop up.
        then.led.pattern(over="8s").is_blink(on="1s", period="2s", tolerance="15ms")
