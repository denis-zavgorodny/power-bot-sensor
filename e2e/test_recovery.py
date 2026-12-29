"""How the sensor recovers on its own (README "How it works": the board restarts
when nothing was delivered for 15 minutes)."""

import pytest

POWER_ON = {"mains": True, "source": "power-sensor"}


@pytest.mark.slow
def test_the_board_restarts_when_nothing_is_delivered_for_15_minutes(sensor):
    with sensor.arrange() as given:
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.api.received("POST", "/sensor", json=POWER_ON))

    with sensor.act() as when:
        when.api.fail(500)
        when.run_for("16min")

    with sensor.assert_() as then:
        # The last report got through just before the act; 15 min later the
        # board gives up and restarts, and not a retry earlier.
        restart = then.board.restarted(reason="software", within="905s")
        assert then.t(restart) >= 15 * 60 - 1
        then.serial.contains("Nothing delivered for 900 s, restarting")
