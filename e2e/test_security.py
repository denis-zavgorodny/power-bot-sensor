"""The sensor talks only to a server it trusts (README: HTTPS only, pinned roots)."""


def test_a_server_with_an_untrusted_certificate_never_gets_the_api_key(sensor_with_untrusted_server):
    with sensor_with_untrusted_server.arrange() as given:
        given.api.respond("POST", "/sensor", status=200)
        given.boot(until=given.serial.line("Wi-Fi connected"))

    with sensor_with_untrusted_server.act() as when:
        when.run_for("10s")

    with sensor_with_untrusted_server.assert_() as then:
        then.api.tls_refused()
        then.api.never("POST", "/sensor")
        then.serial.line_matching(r"POST /sensor mains=on failed")
