// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Allan Barcelos. ESP8266 IoT: https://github.com/allanbarcelos/esp8266-iot

#include <unity.h>
#include "../test_support.h"
#include "App.h"
#include "../web_browser.h"
#include "../ws_frames.h"

void setUp()    { resetMocks(); }
void tearDown() {}

void test_begin_starts_services() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass"})");
    App app;
    app.begin();

    TEST_ASSERT_EQUAL(115200, Serial.baud);
    TEST_ASSERT_EQUAL_STRING("Home", app.config.ssid.c_str());
    TEST_ASSERT_EQUAL_STRING("Home", WiFi.beginSSID.c_str());
    TEST_ASSERT_NOT_NULL(WiFi.gotIP);
    TEST_ASSERT_EQUAL(1, mock::configTimeCalls);
    TEST_ASSERT_TRUE(MockServer::begun);
    TEST_ASSERT_TRUE(logHas(app.logger, "System started dev"));
    TEST_ASSERT_TRUE(logHas(app.logger, "Reset: Power On"));
    TEST_ASSERT_TRUE(logHas(app.logger, "OTA: reserve 400 KB"));
    TEST_ASSERT_TRUE(app.ota.automatic());
    TEST_ASSERT_FALSE(logHas(app.logger, "Crashed in: "));
}

// A module on TX (GPIO1) keeps the serial port shut: each line would switch it
void test_begin_leaves_tx_to_the_module() {
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "actuator":"relay","actuator_pin":1})");
    {
        App app;
        app.begin();
        TEST_ASSERT_EQUAL(0, Serial.baud);
        TEST_ASSERT_TRUE(app.iot.hasActuator());
    }
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "sensor":"pir","sensor_pin":1})");
    App app;
    app.begin();
    TEST_ASSERT_EQUAL(0, Serial.baud);
    TEST_ASSERT_TRUE(app.iot.hasSensor());
}

// The software watchdog fired during a tick: the next boot says where
void test_begin_logs_where_the_last_boot_crashed() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass"})");
    {
        App app;
        app.begin();
        app.tick();
        app.net.at(NetArbiter::WEB);                        // stuck in a request
    }
    ESP._rst.reason = REASON_SOFT_WDT_RST;
    ESP._rst.epc1 = 0x40201000u;
    App app;
    app.begin();
    TEST_ASSERT_TRUE(logHas(app.logger, "Crashed in: web near 0x40201000"));
    TEST_ASSERT_EQUAL_STRING("web near 0x40201000", MockFS::files["/crash"].c_str());   // for Status
    App again;                                              // this boot is recorded as booting
    again.begin();
    TEST_ASSERT_TRUE(logHas(again.logger, "Crashed in: - near 0x40201000"));
    // Without the file system it is only logged
    MockFS::failWriteOpen = true;
    App third;
    third.begin();
    TEST_ASSERT_EQUAL_STRING("- near 0x40201000", MockFS::files["/crash"].c_str());
}

// Battery gauge set up and not answering: tick reads and reports it
void test_tick_reads_battery_gauge() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass","bat_sda":3})");
    App app;
    app.begin();
    TEST_ASSERT_TRUE(app.power.configured());
    app.tick();
    TEST_ASSERT_TRUE(logHas(app.logger, "Power: gauge not answering"));
}

void test_begin_turns_automatic_ota_off() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass","ota_auto":false})");
    App app;
    app.begin();
    TEST_ASSERT_FALSE(app.config.ota_auto);
    TEST_ASSERT_FALSE(app.ota.automatic());
}

void test_begin_without_config_enters_ap_mode() {
    App app;
    app.begin();
    TEST_ASSERT_TRUE(app.wifi.inConfigMode());
    TEST_ASSERT_EQUAL(WIFI_AP, WiFi._mode);
}

void test_tick_runs_every_service() {
    App app;
    app.begin();
    setMillis(1000);
    MockBrowser b{[&]() { app.tick(); }};
    b.request(HTTP_GET, "/status");
    TEST_ASSERT_EQUAL(200, b.code);
    TEST_ASSERT_FALSE(app.wifi.restartPending());
}

// The automatic restart on the days and at the time set (the host's clock
// is set: the time is now), not right after boot; no day, never
void test_tick_restarts_at_the_time_set() {
    App app;
    app.begin();
    app.config.ota_auto = false;
    app.ota.setAutomatic(false);
    app.config.rst_time = (uint16_t)(time(nullptr) % 86400 / 60);
    app.config.rst_days = 0;
    setMillis(3600000UL);
    app.tick();
    TEST_ASSERT_FALSE(app.wifi.restartPending());
    app.config.rst_days = Daily::EVERY_DAY;
    setMillis(3600001UL);
    app.tick();
    TEST_ASSERT_TRUE(app.wifi.restartPending());
    TEST_ASSERT_TRUE(logHas(app.logger, "Daily restart scheduled"));
}

void test_begin_ota_recovery() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass"})");
    MockFS::put("/ota.pending", "v129 1");
    App app;
    app.begin();
    TEST_ASSERT_TRUE(app.ota.slim());
    TEST_ASSERT_TRUE(app.ota.busy());
    TEST_ASSERT_TRUE(logHas(app.logger, "OTA: recovery mode"));
    TEST_ASSERT_EQUAL_STRING("none", app.iot.sensorText());
}

// Recovery: only Wi-Fi and OTA run; panel, DNS, IoT and ntfy stay idle
void test_tick_in_recovery_runs_only_ota() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass"})");
    MockFS::put("/ota.pending", "v129 1");
    App app;
    app.begin();
    MockHTTP::push(200, std::string(512, 'X'), 4096);
    MockBrowser b{[&]() { app.tick(); }};
    b.request(HTTP_GET, "/status");
    TEST_ASSERT_TRUE(app.ota.inProgress());
    TEST_ASSERT_EQUAL(0, b.code);   // panel idle: nobody answers
    TEST_ASSERT_FALSE(MockServer::begun);
    TEST_ASSERT_EQUAL(1, (int)MockHTTP::calledURLs.size());
    TEST_ASSERT_TRUE(contains(MockHTTP::calledURLs[0], "/download/v129/"));
}

void test_tick_pauses_dns_during_ota() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass"})");
    App app;
    app.begin();
    MockHTTP::push(200, R"({"tag_name":"v999"})");
    MockHTTP::push(200, std::string(512, 'X'), 4096);
    app.ota.requestCheck();
    app.tick();
    app.ota.requestInstall();
    app.tick();
    TEST_ASSERT_TRUE(app.ota.inProgress());
    size_t before = MockHTTP::calledURLs.size();
    setMillis(120000);
    app.tick();
    TEST_ASSERT_EQUAL((int)before, (int)MockHTTP::calledURLs.size());
}

// The IP check and DNS use TLS: the ntfy command stream releases its session first
void test_tick_releases_ntfy_before_ip_and_dns() {
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678",
        "webpss":"strong-pass","ota_auto":false,"cf_token":"T","cf_zone":"Z",
        "cf_records":["R"],"ntfy_cmd":"cmd-x","actuator":"relay","actuator_pin":0})");
    App app;
    app.begin();
    TEST_ASSERT_FALSE(app.ota.wantsNet(1000));
    setMillis(1000);
    app.tick();                                    // public IP first
    TEST_ASSERT_EQUAL_STRING("paused", app.ntfy.commandStatus());
    TEST_ASSERT_TRUE(contains(MockHTTP::calledURLs[0], "ipify"));

    setMillis(2000);                               // failed: tries in 1 min
    app.tick();
    TEST_ASSERT_EQUAL_STRING("connecting", app.ntfy.commandStatus());

    strlcpy(app.config.publicIP, "1.2.3.4", sizeof(app.config.publicIP));
    setMillis(3000);                               // IP known: DNS
    app.tick();
    TEST_ASSERT_EQUAL_STRING("paused", app.ntfy.commandStatus());
    TEST_ASSERT_TRUE(contains(MockHTTP::calledURLs.back(), "/dns_records/R"));
}

// The relay holds the TLS session: the command stream waits, the relay lets
// go while the IP check runs, and a request it brings reaches the panel
void test_tick_runs_the_relay() {
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678",
        "webpss":"strong-pass","ota_auto":false,"ntfy_cmd":"cmd-x","ntfy_topic":"data-x",
        "actuator":"relay","actuator_pin":0,"notify":true,
        "relay_host":"esp-pump.example.com","relay_ver":11,
        "relay_key":"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"})");
    App app;
    app.begin();
    MockHTTP::keepOpen = true;
    MockHTTP::push(200, "1.2.3.4");
    setMillis(1000);
    app.tick();                                    // public IP first: the relay waits
    TEST_ASSERT_EQUAL_STRING("paused", app.relay.status());
    TEST_ASSERT_EQUAL_STRING("relay", app.ntfy.commandStatus());   // its Worker brings the commands
    MockHTTP::push(200);
    setMillis(1500);
    app.tick();                                    // then the new IP goes to ntfy: it waits again
    TEST_ASSERT_EQUAL_STRING("paused", app.relay.status());
    TEST_ASSERT_TRUE(contains(MockHTTP::requests.back().payload, "[ip] 1.2.3.4"));

    MockHTTP::rawHttp = "HTTP/1.1 101 Switching Protocols\r\n\r\n";
    setMillis(2000);
    app.tick();
    TEST_ASSERT_EQUAL_STRING("connected", app.relay.status());
    TEST_ASSERT_EQUAL_STRING("relay", app.ntfy.commandStatus());

    std::string r = std::string("R\x00\x01\x00\x00\x00\x00\x00", 8) +
                    "GET /login HTTP/1.1\r\nHost: esp-pump.example.com\r\n\r\n";
    MockTLS::live->inject(serverFrame(WsClient::BINARY, r));
    setMillis(2100);
    app.tick();
    std::string answer;
    size_t at = 0;
    for (ClientFrame f = takeClientFrame(MockTLS::wire, at); f.ok; f = takeClientFrame(MockTLS::wire, at))
        if (f.payload[0] == 'D') answer += f.payload.substr(3);
    TEST_ASSERT_TRUE(answer.rfind("HTTP/1.1 200 ", 0) == 0);

    // An action from outside: the log has the address the Worker saw
    r = std::string("R\x00\x02\x01\x02\x03\x04\x0b", 8) + "2001:db8::7" +
        "POST /logout HTTP/1.1\r\nHost: esp-pump.example.com\r\n\r\n";
    MockTLS::live->inject(serverFrame(WsClient::BINARY, r));
    app.tick();
    TEST_ASSERT_TRUE(logHas(app.logger, "Web: POST /logout "));
    TEST_ASSERT_TRUE(logHas(app.logger, " from 2001:db8::7 (relay)"));

    // An ntfy post goes up the relay: its Worker sends it, the relay stays
    app.iot.command("on", 2100);
    size_t before = MockHTTP::requests.size();
    setMillis(2100 + NtfyNotifier::POST_GAP);
    app.tick();
    TEST_ASSERT_EQUAL_STRING("connected", app.relay.status());
    TEST_ASSERT_EQUAL((int)before, (int)MockHTTP::requests.size());
    bool posted = false;
    for (ClientFrame f = takeClientFrame(MockTLS::wire, at); f.ok; f = takeClientFrame(MockTLS::wire, at))
        posted = posted || f.payload.rfind(std::string("Pntfy.sh\0data-x\0", 16), 0) == 0;
    TEST_ASSERT_TRUE(posted);

    // The Worker tells the address and the latest release: no check of their own
    MockTLS::live->inject(serverFrame(WsClient::BINARY, "I1.2.3.5"));
    MockTLS::live->inject(serverFrame(WsClient::BINARY, "Vv1"));
    setMillis(2200 + NtfyNotifier::POST_GAP);
    app.tick();
    app.tick();
    TEST_ASSERT_EQUAL_STRING("1.2.3.5", app.config.publicIP);
    // Five minutes on (the Worker's pings keep it alive): no IP check, no
    // ntfy turn, the relay stays up
    size_t sent = MockHTTP::requests.size();
    for (unsigned long k = 1; k <= 5; k++) {
        MockTLS::live->inject(serverFrame(WsClient::PING, ""));
        setMillis(2200 + NtfyNotifier::POST_GAP + k * 60000UL);
        app.tick();
    }
    TEST_ASSERT_EQUAL_STRING("connected", app.relay.status());
    TEST_ASSERT_EQUAL((int)sent, (int)MockHTTP::requests.size());

    // The panel's update check: 'V' up, the answer down, the relay stays
    unsigned long t = 2200 + NtfyNotifier::POST_GAP + 6 * 60000UL;
    setMillis(t);
    app.ota.requestCheck(true, t);
    app.tick();
    bool asked = false;
    for (ClientFrame f = takeClientFrame(MockTLS::wire, at); f.ok; f = takeClientFrame(MockTLS::wire, at))
        asked = asked || f.payload == "V";
    TEST_ASSERT_TRUE(asked);
    MockTLS::live->inject(serverFrame(WsClient::BINARY, "Vv999"));
    setMillis(t + 100);
    app.tick();
    app.tick();
    TEST_ASSERT_EQUAL_STRING("v999", app.ota.availableVersion());
    TEST_ASSERT_EQUAL_STRING("connected", app.relay.status());
    TEST_ASSERT_EQUAL((int)sent, (int)MockHTTP::requests.size());

    // The relay down when the check comes: the device checks on its own
    app.relay.reconnect();
    app.ota.requestCheck(true, t + 200);
    setMillis(t + 200);
    app.tick();
    TEST_ASSERT_FALSE(app.ota.relayCheckWanted());
}

// A Cloudflare job takes the TLS session for its tick, like DNS
void test_tick_runs_the_cloudflare_setup() {
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "ota_auto":false,"cf_token":"TOKEN"})");
    App app;
    app.begin();
    setMillis(1000);
    app.tick();                                    // public IP first
    app.cfsetup.scan();
    MockHTTP::push(200, R"({"result":[],"success":true})");
    MockHTTP::push(200, R"({"result":[{"id":"01a7362d577a6c3019a474fd6f485823"}],"success":true})");
    setMillis(2000);
    app.tick();
    TEST_ASSERT_EQUAL(CloudflareSetup::DONE, app.cfsetup.state());
    TEST_ASSERT_EQUAL_STRING("01a7362d577a6c3019a474fd6f485823", app.config.cf_account);
}

// After an update with another relay protocol, the Worker goes up again and
// the relay reconnects with the new secret
void test_tick_redeploys_an_outdated_relay() {
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "ota_auto":false,"cf_token":"TOKEN","relay_host":"esp-pump.example.com","relay_ver":0,
        "relay_name":"esp-pump","relay_zone":"023e105f4ecef8ad9ca31a8372d0c353",
        "relay_key":"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"})");
    MockFS::put(CloudflareSetup::ZONES_PATH,
                "023e105f4ecef8ad9ca31a8372d0c353 01a7362d577a6c3019a474fd6f485823 example.com\n");
    App app;
    app.begin();
    TEST_ASSERT_EQUAL_STRING("off", app.relay.status());
    MockHTTP::push(200, "1.2.3.4");                              // the public IP check
    MockHTTP::push(200, R"({"success":true,"result":{"bindings":[{"class_name":"Device"}]}})");
    MockHTTP::push(200, R"({"success":true,"result":{}})");     // upload
    MockHTTP::push(200, R"({"success":true,"result":{}})");     // address
    setMillis(1000);
    app.tick();                                    // the public IP first, the deploy next
    setMillis(1500);
    app.tick();
    TEST_ASSERT_EQUAL_STRING("", app.cfsetup.message());
    TEST_ASSERT_EQUAL(CloudflareSetup::DONE, app.cfsetup.state());
    TEST_ASSERT_EQUAL(RelayService::PROTOCOL, app.config.relay_ver);
    TEST_ASSERT_EQUAL_STRING("paused", app.relay.status());    // the deploy held the session

    MockHTTP::keepOpen = true;
    MockHTTP::rawHttp = "HTTP/1.1 101 Switching Protocols\r\n\r\n";
    setMillis(2000);
    app.tick();
    TEST_ASSERT_EQUAL_STRING("connected", app.relay.status());
    TEST_ASSERT_TRUE(contains(MockHTTP::lastRaw, app.config.relay_secret));
}

// The relay cannot connect: after GRACE_MS the ntfy stream takes over the
// commands, and lets go again whenever the relay tries once more
void test_tick_falls_back_to_the_ntfy_stream() {
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "ota_auto":false,"ntfy_cmd":"cmd-x","actuator":"relay","actuator_pin":0,
        "relay_host":"esp-pump.example.com","relay_ver":11,"relay_key":"00"})");
    App app;
    app.begin();
    MockTLS::failConnect = true;
    setMillis(1000);
    app.tick();                                    // public IP first
    setMillis(2000);
    app.tick();                                    // the relay tries, and fails
    TEST_ASSERT_EQUAL_STRING("relay", app.ntfy.commandStatus());

    // Past the grace: while the relay is about to try again the stream
    // waits; between tries it runs
    bool waited = false;
    for (unsigned long t = RelayService::GRACE_MS + 1000; t < RelayService::GRACE_MS + 1004; t++) {
        setMillis(t);
        app.tick();
        waited = waited || strcmp(app.ntfy.commandStatus(), "paused") == 0;
    }
    TEST_ASSERT_TRUE(waited);
    TEST_ASSERT_EQUAL_STRING("connecting", app.ntfy.commandStatus());
    TEST_ASSERT_TRUE(MockTLS::connectCalls >= 3);
}

// A version check needs the heap MQTT's buffers take: MQTT lets go before it
void test_tick_pauses_mqtt_for_the_version_check() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "ota_auto":false,"mqtt_host":"192.168.1.10"})");
    App app;
    app.begin();
    setMillis(1000);
    app.tick();
    TEST_ASSERT_EQUAL_STRING("connecting", app.mqtt.status());
    app.ota.requestCheck();
    MockHTTP::push(200, R"({"tag_name":"v1"})");
    setMillis(2000);
    app.tick();
    TEST_ASSERT_EQUAL_STRING("paused", app.mqtt.status());
}

// The update check runs once a day at the time set (the host's clock is
// set: the time is now), not right after boot
void test_tick_runs_the_daily_update_check() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass"})");
    App app;
    app.begin();
    app.config.ota_time = (uint16_t)(time(nullptr) % 86400 / 60);
    app.config.rst_days = 0;   // no restart in the way, whatever the hour
    setMillis(1000);
    app.tick();
    TEST_ASSERT_FALSE(app.ota.pending());
    MockHTTP::push(200, R"({"tag_name":"dev"})");
    setMillis(3600000UL);
    app.tick();
    auto github = [] {
        int n = 0;
        for (const std::string& u : MockHTTP::calledURLs) n += contains(u, "api.github.com");
        return n;
    };
    TEST_ASSERT_EQUAL(1, github());
    setMillis(3700000UL);
    app.tick();
    TEST_ASSERT_EQUAL(1, github());   // once a day
}

// Short of heap, a turn waits instead of failing, with MQTT paused
void test_tick_waits_for_memory_before_a_check() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "ota_auto":false,"mqtt_host":"192.168.1.10"})");
    App app;
    app.begin();
    app.ota.requestCheck();
    ESP._heap = OTAService::GITHUB_HEAP - 1;
    setMillis(1000);
    app.tick();
    TEST_ASSERT_TRUE(app.net.starved());
    TEST_ASSERT_EQUAL_STRING("paused", app.mqtt.status());
    TEST_ASSERT_EQUAL(0, (int)MockHTTP::calledURLs.size());   // the check waits
    char q[NetArbiter::QUEUE_LEN];
    TEST_ASSERT_EQUAL_STRING("ota (memory), waiting: ip", app.net.queue(q));

    ESP._heap = 40000;                                      // the heap came back
    MockHTTP::push(200, R"({"tag_name":"v1"})");
    setMillis(2000);
    app.tick();
    TEST_ASSERT_FALSE(app.net.starved());
    TEST_ASSERT_TRUE(contains(MockHTTP::calledURLs[0], "api.github.com"));

    // Nobody wants the network: no turn
    WiFi._status = WL_DISCONNECTED;
    setMillis(3000);
    app.tick();
    TEST_ASSERT_EQUAL(NetArbiter::NONE, app.net.owner());
}

// The relay waits for the heap too; a handshake that hangs shows as the
// slowest loop
void test_tick_relay_waits_and_slow_loops_are_logged() {
    MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "ota_auto":false,"relay_host":"esp-pump.example.com","relay_ver":11,"relay_key":"00"})");
    App app;
    app.begin();
    ESP._heap = PublicIPResolver::MIN_TLS_HEAP - 1;
    setMillis(1000);
    app.tick();                                             // the IP check waits
    setMillis(1000 + NetArbiter::WAIT_MS);
    app.tick();                                             // then runs anyway, and fails
    TEST_ASSERT_EQUAL(1, app.net.late());
    setMillis(2000 + NetArbiter::WAIT_MS);
    app.tick();                                             // the relay's turn: it waits
    TEST_ASSERT_EQUAL(NetArbiter::RELAY, app.net.owner());
    TEST_ASSERT_TRUE(app.net.starved());
    TEST_ASSERT_EQUAL(0, MockTLS::connectCalls);

    ESP._heap = 40000;                                      // the Worker never answers the upgrade
    MockHTTP::keepOpen = true;
    MockHTTP::push(-1);
    setMillis(3000 + NetArbiter::WAIT_MS);
    app.tick();
    TEST_ASSERT_EQUAL(1, MockTLS::connectCalls);
    TEST_ASSERT_TRUE(app.net.worst() >= WsClient::BYTE_MS);
    TEST_ASSERT_EQUAL(NetArbiter::RELAY, app.net.worstWho());
    TEST_ASSERT_TRUE(logHas(app.logger, "Slowest loop so far: "));
    TEST_ASSERT_TRUE(logHas(app.logger, " ms (relay)"));
}

// An open command stream keeps its turn when the heap runs short: it holds it already
void test_tick_open_stream_goes_on() {
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "ota_auto":false,"ntfy_cmd":"cmd-x","actuator":"relay","actuator_pin":0})");
    App app;
    app.begin();
    MockHTTP::keepOpen = true;
    setMillis(1000);
    app.tick();                                             // the public IP first
    MockHTTP::rawHttp = "HTTP/1.1 200 OK\r\n\r\n";
    setMillis(2000);
    app.tick();
    setMillis(2001);
    app.tick();
    TEST_ASSERT_EQUAL_STRING("connected", app.ntfy.commandStatus());
    ESP._heap = 9000;
    setMillis(2002);
    app.tick();
    TEST_ASSERT_FALSE(app.net.starved());
    TEST_ASSERT_EQUAL_STRING("connected", app.ntfy.commandStatus());
}

// A pulse and "safety off" end on time while an update downloads
void test_tick_runs_the_iot_during_a_download() {
    MockFS::put("/config.json", R"({"v":2,"ssid":"Home","pass":"12345678","webpss":"strong-pass",
        "ota_auto":false,"actuator":"pump","actuator_pin":0})");
    App app;
    app.begin();
    MockHTTP::push(200, R"({"tag_name":"v999"})");
    MockHTTP::push(200, std::string(512, 'X'), 4096);
    app.ota.requestCheck();
    app.tick();
    app.ota.requestInstall();
    app.tick();
    TEST_ASSERT_TRUE(app.ota.inProgress());
    app.iot.command("pulse 5", millis());
    advanceMillis(5000);
    app.tick();
    TEST_ASSERT_TRUE(app.ota.inProgress());                 // still downloading
    TEST_ASSERT_FALSE(app.iot.actuatorOn());
}

// The update check and the restart at the same time: the check first, then
// the restart. Without Wi-Fi the check cannot run and does not hold it.
void test_tick_checks_before_the_restart() {
    for (bool online : {true, false}) {
        resetMocks();
        MockFS::put("/config.json", R"({"ssid":"Home","pass":"12345678","webpss":"strong-pass"})");
        App app;
        app.begin();
        app.config.ota_time = app.config.rst_time = (uint16_t)(time(nullptr) % 86400 / 60);
        app.config.rst_days = Daily::EVERY_DAY;
        MockHTTP::keepOpen = true;                          // GitHub takes its time
        MockHTTP::rawAny = true;
        if (!online) WiFi._status = WL_DISCONNECTED;
        setMillis(3600000UL);
        app.tick();
        TEST_ASSERT_TRUE(app.ota.busy());
        TEST_ASSERT_EQUAL(!online, app.wifi.restartPending());
        if (!online) continue;
        MockHTTP::reset();
        MockHTTP::push(200, R"({"tag_name":"dev"})");
        for (int i = 1; i <= 8 && !app.wifi.restartPending(); i++) {
            setMillis(3600000UL + i * 20000UL);
            app.tick();
        }
        TEST_ASSERT_FALSE(app.ota.busy());
        TEST_ASSERT_TRUE(app.wifi.restartPending());
        TEST_ASSERT_TRUE(logHas(app.logger, "Daily restart scheduled"));
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_begin_starts_services);
    RUN_TEST(test_begin_leaves_tx_to_the_module);
    RUN_TEST(test_begin_logs_where_the_last_boot_crashed);
    RUN_TEST(test_tick_reads_battery_gauge);
    RUN_TEST(test_begin_turns_automatic_ota_off);
    RUN_TEST(test_begin_without_config_enters_ap_mode);
    RUN_TEST(test_tick_runs_every_service);
    RUN_TEST(test_begin_ota_recovery);
    RUN_TEST(test_tick_in_recovery_runs_only_ota);
    RUN_TEST(test_tick_pauses_dns_during_ota);
    RUN_TEST(test_tick_releases_ntfy_before_ip_and_dns);
    RUN_TEST(test_tick_runs_the_relay);
    RUN_TEST(test_tick_runs_the_cloudflare_setup);
    RUN_TEST(test_tick_redeploys_an_outdated_relay);
    RUN_TEST(test_tick_falls_back_to_the_ntfy_stream);
    RUN_TEST(test_tick_pauses_mqtt_for_the_version_check);
    RUN_TEST(test_tick_waits_for_memory_before_a_check);
    RUN_TEST(test_tick_runs_the_daily_update_check);
    RUN_TEST(test_tick_restarts_at_the_time_set);
    RUN_TEST(test_tick_relay_waits_and_slow_loops_are_logged);
    RUN_TEST(test_tick_open_stream_goes_on);
    RUN_TEST(test_tick_runs_the_iot_during_a_download);
    RUN_TEST(test_tick_checks_before_the_restart);
    return UNITY_END();
}
