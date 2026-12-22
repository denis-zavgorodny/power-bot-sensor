#pragma once

// Settings of the bench build (pio env "bench"), used only by the end-to-end
// tests in e2e/. They replace secrets.h and root_ca.h there: the firmware joins
// the bench's Wi-Fi and reports to the bench's fake server, whose certificate
// is signed by the bench's test CA. esp_test_bench.h is written by the bench
// into .esp-test-bench/include before it builds.

#include "esp_test_bench.h"

#define WIFI_SSID ETB_WIFI_SSID
#define WIFI_PASSWORD ETB_WIFI_PASSWORD

// The fake server; e2e/conftest.py puts services.Https there.
#define SENSOR_URL "https://10.0.2.1/sensor"

// Test values: the tests check the firmware sends this key.
#define API_KEY "bench-api-key"
#define OTA_PASSWORD "bench-ota-password"

#define ROOT_CA_CERTS ETB_CA_PEM
