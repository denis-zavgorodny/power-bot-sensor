#pragma once

// Copy this file to include/secrets.h and fill in the values.
// include/secrets.h is in .gitignore: this repository is public.

// 2.4 GHz Wi-Fi network the sensor joins (the ESP32 has no 5 GHz radio).
#define WIFI_SSID ""
#define WIFI_PASSWORD ""

// Full URL of the server's /sensor endpoint, HTTPS only.
#define SENSOR_URL "https://example.com/sensor"

// Same value as API_KEY in the server's .env (sent as the API-KEY header).
#define API_KEY ""

// Password for flashing over Wi-Fi (ArduinoOTA). Pick a new random one.
#define OTA_PASSWORD ""
