// Power sensor: reports whether the mains voltage is present.
//
// The board runs from the router's UPS, so it keeps working during an outage.
// A 5 V charger in an ordinary (non-UPS) socket lights a PC817 optocoupler,
// which connects MAINS_PIN to the board's own 3V3: HIGH means the mains is on.
//
// The state goes to POST /sensor as {"mains": true|false, "source": "..."}
// at once when it changes and every HEARTBEAT_INTERVAL_MS. The server treats
// silence as "no connection with the house", not as "no power".

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>

#include <cstdarg>

#include "Debouncer.h"
#include "ReportScheduler.h"
#include "config.h"

#ifdef BENCH_BUILD
// The virtual test bench (pio env "bench", tests in e2e/): its Wi-Fi, its test
// CA and a fake server. The real secrets are never part of this build.
#include "bench_config.h"
#else
#include "root_ca.h"
#if !__has_include("secrets.h")
#error "include/secrets.h is missing: copy include/secrets.example.h to include/secrets.h and fill it in"
#endif
#include "secrets.h"
#endif

namespace {

constexpr bool startsWith(const char* text, const char* prefix) {
    return *prefix == '\0' || (*text == *prefix && startsWith(text + 1, prefix + 1));
}

static_assert(sizeof(WIFI_SSID) > 1, "WIFI_SSID is empty in include/secrets.h");
static_assert(sizeof(API_KEY) > 1, "API_KEY is empty in include/secrets.h");
static_assert(sizeof(OTA_PASSWORD) > 1, "OTA_PASSWORD is empty in include/secrets.h");
static_assert(startsWith(SENSOR_URL, "https://"), "SENSOR_URL in include/secrets.h must start with https://");

// How long to wait for Wi-Fi before starting the connection again.
const uint32_t WIFI_RECONNECT_MS = 60000;

Debouncer mains(false, DEBOUNCE_MS);
ReportScheduler scheduler(HEARTBEAT_INTERVAL_MS, RETRY_MIN_MS, RETRY_MAX_MS);

uint32_t lastSampleMs = 0;
uint32_t wifiLostSinceMs = 0;
bool wifiWasConnected = false;
bool otaStarted = false;

bool readMains() {
    return digitalRead(MAINS_PIN) == HIGH;
}

void logLine(const char* format, ...) {
    char message[160];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    Serial.printf("[%10lu] %s\n", static_cast<unsigned long>(millis()), message);
}

void startOta() {
    ArduinoOTA.setHostname(DEVICE_NAME);
    ArduinoOTA.setPassword(OTA_PASSWORD);
    // The device gives up when no data arrives for this long (3 retries each).
    // The default 1 s is too short for a Wi-Fi link with power save on.
    ArduinoOTA.setTimeout(OTA_CHUNK_TIMEOUT_MS);
    ArduinoOTA.onStart([]() {
        // Modem sleep delays incoming packets by up to a beacon interval and
        // breaks uploads part-way. Turn it off for the upload only.
        WiFi.setSleep(false);
        logLine("OTA update started");
    });
    // Writing the new firmware takes a while; keep the watchdog quiet.
    ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
        esp_task_wdt_reset();
        static unsigned lastTenth = 0;
        const unsigned tenth = total ? done * 10u / total : 0;
        if (tenth != lastTenth) {
            lastTenth = tenth;
            logLine("OTA %u%%", tenth * 10u);
        }
    });
    ArduinoOTA.onEnd([]() { logLine("OTA update finished, restarting"); });
    ArduinoOTA.onError([](ota_error_t error) {
        WiFi.setSleep(true);
        logLine("OTA error %u (0 auth, 1 begin, 2 connect, 3 receive, 4 end)",
                static_cast<unsigned>(error));
    });
    ArduinoOTA.begin();
    otaStarted = true;
    logLine("OTA ready at %s.local", DEVICE_NAME);
}

void maintainWifi(uint32_t now) {
    if (WiFi.status() == WL_CONNECTED) {
        if (!wifiWasConnected) {
            wifiWasConnected = true;
            logLine("Wi-Fi connected, IP %s, RSSI %d dBm",
                WiFi.localIP().toString().c_str(), WiFi.RSSI());
            if (!otaStarted) {
                startOta();
            }
        }
        return;
    }

    if (wifiWasConnected) {
        wifiWasConnected = false;
        wifiLostSinceMs = now;
        logLine("Wi-Fi lost");
    }

    // The core reconnects by itself; this is a fallback when it gets stuck.
    if (now - wifiLostSinceMs >= WIFI_RECONNECT_MS) {
        wifiLostSinceMs = now;
        logLine("Wi-Fi still down, reconnecting");
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
}

bool sendState(bool mainsOn) {
    WiFiClientSecure client;
    client.setCACert(ROOT_CA_CERTS);
    client.setHandshakeTimeout(HTTP_TIMEOUT_MS / 1000);

    HTTPClient http;
    http.setConnectTimeout(HTTP_TIMEOUT_MS);
    http.setTimeout(HTTP_TIMEOUT_MS);

    if (!http.begin(client, SENSOR_URL)) {
        logLine("POST /sensor: bad URL");
        return false;
    }

    http.addHeader("Content-Type", "application/json");
    http.addHeader("API-KEY", API_KEY);

    const char* body = mainsOn
        ? "{\"mains\":true,\"source\":\"" DEVICE_NAME "\"}"
        : "{\"mains\":false,\"source\":\"" DEVICE_NAME "\"}";

    const int code = http.POST(body);
    if (code > 0) {
        logLine("POST /sensor mains=%s -> %d %s", mainsOn ? "on" : "off", code, http.getString().c_str());
    } else {
        logLine("POST /sensor mains=%s failed: %s", mainsOn ? "on" : "off", HTTPClient::errorToString(code).c_str());
    }
    http.end();

    return code == 200;
}

// Solid: mains on. Short blink every 2 s: mains off.
// Slow blink: sending fails. Fast blink: no Wi-Fi.
void updateLed(uint32_t now) {
    bool on;
    if (WiFi.status() != WL_CONNECTED) {
        on = (now / 200) % 2 == 0;
    } else if (scheduler.isFailing()) {
        on = (now / 1000) % 2 == 0;
    } else if (mains.state()) {
        on = true;
    } else {
        on = now % 2000 < 100;
    }
    digitalWrite(LED_PIN, on ? HIGH : LOW);
}

}  // namespace

void setup() {
    Serial.begin(115200);
    pinMode(LED_PIN, OUTPUT);
    pinMode(MAINS_PIN, MAINS_PIN_PULLDOWN ? INPUT_PULLDOWN : INPUT);

    esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true);
    esp_task_wdt_add(nullptr);

    const uint32_t now = millis();
    mains = Debouncer(readMains(), DEBOUNCE_MS);
    scheduler.begin(now);
    lastSampleMs = now;
    wifiLostSinceMs = now;
    // The build time and the app partition show which firmware is running:
    // each successful OTA update switches between app0 and app1.
    const esp_partition_t *running = esp_ota_get_running_partition();
    logLine("Started, built %s %s, partition %s, mains %s", __DATE__, __TIME__,
            running ? running->label : "?", mains.state() ? "on" : "off");

    // Core 2.0.x applies the hostname only if it is set before WiFi.mode().
    WiFi.setHostname(DEVICE_NAME);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void loop() {
    esp_task_wdt_reset();
    uint32_t now = millis();

    maintainWifi(now);
    if (otaStarted) {
        ArduinoOTA.handle();
    }

    if (now - lastSampleMs >= SAMPLE_INTERVAL_MS) {
        lastSampleMs = now;
        if (mains.update(readMains(), now)) {
            logLine("Mains %s", mains.state() ? "on" : "off");
            scheduler.requestNow();
        }
    }

    if (WiFi.status() == WL_CONNECTED && scheduler.isDue(now)) {
        const bool ok = sendState(mains.state());
        now = millis();
        if (ok) {
            scheduler.onSuccess(now);
        } else {
            scheduler.onFailure(now);
        }
    }

    updateLed(now);

    if (scheduler.msSinceLastSuccess(now) >= RESTART_AFTER_NO_SUCCESS_MS) {
        logLine("Nothing delivered for %lu s, restarting",
            static_cast<unsigned long>(RESTART_AFTER_NO_SUCCESS_MS / 1000));
        delay(100);
        ESP.restart();
    }

    delay(10);
}
