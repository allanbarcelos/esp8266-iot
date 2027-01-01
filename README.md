# 📘 ESP8266 IoT — Cloudflare DDNS, OTA and local IoT

[![Installs](https://img.shields.io/endpoint?url=https://esp8266-installs.allan-d68.workers.dev/badge)](https://allanbarcelos.github.io/esp8266-iot/)

**One firmware, every supported module included: connect it, pick it from a list and use it. No recompiling.**

> The original repository was made private for security reasons.

## 📑 Contents

- [About](#-about)
- [Compared with typical smart devices](#-compared-with-typical-smart-devices)
- [Features](#-features)
- [Screenshots](#-screenshots)
- [Supported modules](#-supported-modules)
- [Architecture](#-architecture)
- [First use](#-first-use)
  - [Panel language](#panel-language)
  - [Cloudflare token](#cloudflare-token)
- [IoT](#-iot)
  - [What the device does](#what-the-device-does)
  - [Sensors](#sensors)
  - [Actuators, by capability](#actuators-by-capability)
  - [Rule (sensor and actuator)](#rule-sensor-and-actuator)
  - [The IoT card on Home](#the-iot-card-on-home)
  - [Reconfiguring](#reconfiguring)
- [Local API](#-local-api)
- [ntfy](#-ntfy)
  - [Server](#server)
  - [Data topic (outgoing)](#data-topic-outgoing)
  - [Command topic (incoming)](#command-topic-incoming)
- [Power and battery](#-power-and-battery)
- [MQTT](#-mqtt)
  - [Home Assistant (discovery)](#home-assistant-discovery)
- [Compatibility and adding modules](#-compatibility-and-adding-modules)
- [Public IP and DNS updates](#-public-ip-and-dns-updates)
- [Signed OTA](#-signed-ota)
  - [Signing key](#signing-key)
- [Flash budget](#-flash-budget)
- [Resilience](#️-resilience)
- [Tests](#-tests)
- [CI/CD](#-cicd)
- [Log](#-log)
- [Local build](#-local-build)
- [Status and next steps](#️-status-and-next-steps)
- [Device](#-device)
- [License](#-license)

---

## 💡 About

A general-purpose firmware for the **ESP8266**, written for the smallest board that carries it: the **ESP-01**, with **1 MB of flash, about 80 KB of RAM and four usable pins**. One device is at once a **network appliance** (it keeps a Cloudflare DNS record pointing at your home's public IP, tells you when it changes, and opens its panel to you from anywhere with no open port) and an **IoT node** (one sensor and one actuator, chosen from a catalog, driven from a web panel, a local API, MQTT/Home Assistant, ntfy or an automatic rule). It updates itself from GitHub with signed images and looks after itself with watchdogs, a scheduled restart and a persistent log.

It was designed inside the ESP8266's limits rather than ported to them. Every feature is measured in bytes of flash and of RAM before it goes in, and the firmware is held under a fixed budget (500,000 bytes, checked by CI). In practice that means:

- **Own lean pieces instead of general libraries** where it pays: the HTTP server, the JSON reader and writer, the HTTPS client, the WebSocket client, the MQTT client and the sensor drivers, each with only what the device uses.
- **Compression everywhere it is free at run time:** the panel's HTML is packed into byte pairs by the compiler, the text in four languages is one table compressed by context mixing and decoded by the browser, the log lines are packed before they reach the flash, the CSS and scripts are gzipped.
- **The browser does the work it can:** it draws the panel, translates it, writes the dates; the device sends markers and numbers.
- **One TLS session at a time**, given in turns by priority, because there is heap for one; TLS trimmed to ECDHE + AES-GCM.
- **Text in flash, not RAM**, and a non-blocking loop: every service runs a slice of work per tick.
- **Tested off the device:** 100 % line, function and branch coverage on native tests, sanitizers, static analysis and fuzzing on every change, and each release runs on a real ESP-01 before the next.

It works without internet (setup access point, local panel and API, the sensor and the rule keep running) and with it (DDNS, remote access, notifications, updates).

## 🔓 Compared with typical smart devices

| | Typical cloud smart devices | ESP8266 IoT |
| --- | --- | --- |
| **Account** | Required, with the vendor | None |
| **Works without internet** | Often not; commands go through the vendor's cloud | Yes: panel, API, sensor and rules run on the device |
| **If the vendor shuts down or changes plans** | The device may stop working | Nothing changes: you own the firmware |
| **Your data** | On the vendor's servers | On the device and on services you choose |
| **Remote access** | Through the vendor's app and cloud | Your own HTTPS address, no open ports (optional) |
| **Panel security** | Usually a password on the vendor's account | Password + mandatory 2FA on the device itself |
| **Updates** | Pushed by the vendor, closed | Signed, open source, at a time you pick |
| **Integration** | Limited to the vendor's ecosystem | Home Assistant (MQTT), local API, ntfy |
| **Open source** | No | Yes (MIT): audit it, change it, build it |
| **Cost** | Device price, sometimes a subscription | A ~$2 board and a module |
| **Setup** | Install the app, create an account | Flash from the browser, pick the sensor from a list |
| **Hardware** | Ready to use, in a finished case | DIY: an ESP-01 and a module (ready-made boards exist) |
| **Safety certification** | Usually certified for mains | Depends on the parts you choose |
| **Support** | The vendor's | The community's |

## ✨ Features

| Feature | What it does |
| --- | --- |
| **Cloudflare DDNS** | Keeps an A record at the public IP; from the API token alone it finds the domains and creates the record by name |
| **Public IP** | Checks it every 5 min over HTTPS (or learns it from the relay), with its reverse name; posts each change to ntfy |
| **Remote access** | The panel and the API at your own HTTPS address, through a Cloudflare Worker the device deploys itself; no open port ([details](docs/REMOTE-ACCESS.md)) |
| **Web panel** | Self-contained (works offline and in setup mode), in English, Portuguese, Spanish and French, phone-friendly |
| **Panel security** | PBKDF2 password, authenticator codes (TOTP), CSRF tokens, Content-Security-Policy, growing waits after wrong attempts |
| **Local API** | JSON state and commands with a Bearer token, without internet |
| **ntfy** | Notifications with action buttons, and commands delivered in about a second; your own server too |
| **MQTT + Home Assistant** | State, commands and availability; discovery of the device's entities, battery and diagnostics |
| **IoT** | One sensor and one actuator from a catalog, a card on Home drawn for each type |
| **Automatic rule** | The sensor drives the actuator: follow, toggle, limits with hysteresis, proportional level, time window |
| **Actuator schedule** | On, off, a level or back to automatic on the days and at the times you list |
| **Actuator safety** | Timed pulse, "off by itself after N minutes", state restored (or not) after a power loss |
| **Battery** | MAX17048 gauge: on supply, on battery or charging, charge and rate; in the panel, the API and MQTT |
| **Signed OTA** | Daily check at a time you pick, signed images bound to the version, recovery mode when memory is short |
| **Scheduled restart** | On the days of the week and at the time set in Settings |
| **Watchdogs** | Wi-Fi and memory watchdogs; the part of the loop and the address of a crash are kept across the reset |
| **Persistent log** | Dated lines in LittleFS (3 rotating files, packed), a day of history, downloadable |
| **Status** | Memory, network turn, slowest loop, stack, flash, Wi-Fi, last crash |
| **Setup mode** | An access point with a per-device password for the first configuration |
| **Web installer** | Flashes an ESP-01 from Chrome or Edge, no tools to install ([installer](https://allanbarcelos.github.io/esp8266-iot/)); finished installs are counted on the badge above |

## 📸 Screenshots

The panel as the device serves it (sample data): Home with the sensor's gauges and the actuator's controls, on a computer and on a phone.

<p align="center"><img src="docs/screenshots/home-desktop.png" alt="Home on a computer: temperature and humidity gauges, the fan in automatic mode" width="820"></p>

<p align="center">
  <img src="docs/screenshots/home-phone.png" alt="Home on a phone" width="260">
  <img src="docs/screenshots/tank-phone.png" alt="A water tank's level and its pump, on a phone" width="260">
  <img src="docs/screenshots/settings-phone.png" alt="Settings on a phone: time zone, language, scheduled restart" width="260">
</p>

<p align="center">
  <img src="docs/screenshots/status-desktop.png" alt="Status: system, memory and flash" width="405">
  <img src="docs/screenshots/log-desktop.png" alt="The log, dated, with its download" width="405">
</p>

## 🧱 Supported modules

The ESP-01 has four usable pins and no analog input: one sensor and one actuator at a time, plus the battery gauge on the two pins left. Details and wiring hints: [IoT](#-iot).

| Module | Kind | Identifier | Interface |
| --- | --- | --- | --- |
| DHT22 / DHT11 | Temperature and humidity | `dht22`, `dht11` | 1 pin |
| DS18B20 | Temperature | `ds18b20` | 1-Wire |
| SHT30 / SHT31 | Temperature and humidity | `sht3x` | I2C (0x44) |
| AHT20 / AHT21 | Temperature and humidity | `aht20` | I2C (0x38) |
| BH1750 | Light | `bh1750` | I2C (0x23) |
| HC-SR04 / JSN-SR04T | Distance, tank level or volume | `distance` | 1 pin (trig and echo) |
| YF-S201 | Flow or pulses | `pulses` | 1 pin |
| PIR | Presence | `pir` | digital |
| LD2410 / RCWL-0516 | Presence radar | `radar` | digital |
| Reed switch | Door or window | `contact` | digital |
| Button or switch | Press / release | `button` | digital |
| Leak probe | Water leak | `leak` | digital |
| MQ-2, MQ-5… (D0) | Gas or smoke | `gas` | digital |
| Float switch | Water level | `float` | digital |
| Rain module (D0) | Rain | `rain` | digital |
| Any digital output | Flame, soil, sound… (names you choose) | `digital` | digital |
| Relay, pump, valve, lock, buzzer, gate | On/off actuator | `relay`, `pump`, `valve`, `lock`, `buzzer`, `gate` | 1 pin |
| LED, fan, motor | Level actuator (PWM) | `led`, `fan`, `motor` | 1 pin |
| Servo | Position actuator (0–180°) | `servo` | 1 pin |
| WS2812 strip (up to 60 LEDs) | Colour actuator | `strip` | 1 pin |
| MAX17048 | Battery gauge | Settings | I2C (0x36) |

---

## 🧩 Architecture

Each service is a header with dependencies injected by reference, composed in layers by `App.h`. The `.ino` only calls `app.begin()` and `app.tick()`. Every `tick(now)` is non-blocking.

| File                 | Responsibility                                                                   |
| -------------------- | -------------------------------------------------------------------------------- |
| `App.h`              | Service composition, `setup()`/`loop()`                                          |
| `NetArbiter.h`       | One TLS session at a time: the network turn by priority, waiting for the heap; slowest loop; where a crash happened |
| `Config.h`           | Configuration and runtime state; AP credentials; `IoTConfig`                    |
| `ConfigStore.h`      | `/config.json` (LittleFS) with **atomic writes**, a version number and migrations |
| `Json.h`             | Small JSON reader and writer (config, state, ntfy answers)                       |
| `Password.h`         | Panel password as PBKDF2-HMAC-SHA1 with a random salt                            |
| `Logger.h`           | Log: Serial at once, LittleFS in batches (3 rotating files of a block, lines packed) |
| `LogPairs.h`         | The byte pairs of the log lines; frozen, so old files still read (`tools/log_pairs.py`) |
| `Clock.h`            | SNTP wall clock (required to validate TLS certificates)                          |
| `Schedule.h`         | Once a day at a local time, on chosen days of the week (update check, restart)   |
| `Totp.h`             | Authenticator codes (RFC 6238): HMAC-SHA1 from BearSSL, 30 s, 6 digits           |
| `TlsTrim.h`          | Leaves unused BearSSL and C runtime code out of the firmware (sketch only)       |
| `TlsClient.h`        | TLS client (small buffers, ECDHE + AES-GCM) and one-shot HTTPS requests, body in parts |
| `WiFiService.h`      | Connection, configuration mode (AP), reconnection and watchdogs                  |
| `PublicIPResolver.h` | Public IPv4 over HTTPS every 5 min (trust anchors in `CloudflareCA.h`)           |
| `ReverseDNS.h`       | Reverse name (PTR) of the public IP, asked to the network's DNS over UDP        |
| `CloudflareApi.h`    | One Cloudflare API call; the answer read as it streams in (`JsonStream.h`)       |
| `JsonStream.h`       | JSON read one byte at a time, for answers too big to keep (zone lists)           |
| `CloudflareDNS.h`    | PATCHes the DDNS record through the Cloudflare API                               |
| `CloudflareSetup.h`  | From the token alone: domains, the DDNS record by name, and the relay Worker's deploy |
| `RelayService.h`     | Remote access: keeps a WebSocket to the relay Worker and serves its requests     |
| `WsClient.h`         | WebSocket client (RFC 6455), only what the relay uses                            |
| `RelayScript.h`      | The relay Worker (`relay/worker.mjs`), minified and byte-pair encoded by `tools/embed_relay.py` |
| `NtfyNotifier.h`     | ntfy both ways: publishes IP and IoT events; subscribes to the command topic    |
| `MqttService.h`      | MQTT on the local network: state, commands and availability                     |
| `OTAService.h`       | Version check and signed firmware download (signature bound to the tag)          |
| `IoTCatalog.h`       | Sensor and actuator catalog, by stable identifier and capability                |
| `IoTCommand.h`       | Text command parser shared by panel, API and ntfy                               |
| `IoTService.h`       | Sensor reading, actuator output, rule, pulse, safety off, JSON state            |
| `IoTState.h`         | Last manual command (`/iot.state`), for "restore after power loss"              |
| `I2cBus.h`           | Software I2C, master only (SHT3x and the battery gauge)                          |
| `PowerService.h`     | MAX17048 battery gauge: on supply, on battery (%) or charging                    |
| `Ws2812.h`           | Single-colour WS2812 driver, no library                                          |
| `HttpServer.h`       | Own HTTP server with only what the panel uses (replaces `ESP8266WebServer`)      |
| `WebService.h`       | HTTP panel (sign-in, session, authenticator, CSRF, escaping) and the local API (Bearer token) |
| `Assets.h`           | The pin drawing embedded in the firmware (generated by `tools/embed_assets.py`) |
| `WebAssets.h`        | Panel CSS and JavaScript, gzip (generated from `web/` by `tools/embed_web.py`)  |
| `I18n.h`             | Panel text markers (`L_...`), generated from `web/i18n.tsv` by `tools/embed_web.py` |
| `HtmlPack.h`         | Panel HTML packed at compile time (`H("...")`, byte pairs), expanded as the page goes out |
| `HtmlPairs.h`        | The byte pairs, generated from the `H()` texts by `tools/html_pairs.py` |
| `CloudflareCA.h`     | TLS roots in DER (generated from `ca/roots.pem` by `tools/embed_ca.py`)          |
| `Version.h`          | `firmware_version` (injected by CI; `"dev"` for local builds)                    |

---

## 🚀 First use

1. Flash from the browser with the **[web installer](https://allanbarcelos.github.io/esp8266-iot/)** (Chrome or Edge on a computer, nothing to install) or over serial (see [Local build](#-local-build)). Either way, the ESP-01 needs **GPIO0 tied to GND** when the adapter is plugged in; release it after flashing and plug it in again.
2. With no Wi-Fi configured, the ESP creates the **`ESP_Config`** network. The password is **drawn per device** on first boot (12 characters) and printed on the serial port every 30 s (`AP ESP_Config, password: ...`); the web installer reads it with the **Read the device password** button. Afterwards it shows on the panel, under **Status**. For a fixed password, build with `-DAP_PASSWORD=\"...\"`.
3. Open `http://192.168.4.1`, enter the Wi-Fi credentials and **set the panel user and password** (at least 8 characters).
4. After the reboot, open the ESP's local IP and **sign in** with the user and password. The panel shows an authenticator key once, as text and as a QR code. Scan it or type it into an authenticator app and enter the 6-digit code. The code is checked against the device clock; until SNTP has set it (for example on the setup access point), the browser sends its own time with the form. Until that code is accepted, the other pages stay closed. The side menu (a button at the top on a phone) leads to every page; **Home** sums up the network, the sensor and actuator in use and, once there is a Cloudflare token, the remote address and the DDNS record. Then configure **Cloudflare**, **ntfy** and **IoT** as needed; each part is optional. The **Settings** page holds what applies to the whole device: the Cloudflare API token (with **Unregister**, which removes the token and every Cloudflare setting from the device), the panel password and the authenticator, and a **name** (shown at the top of the panel and in Home Assistant), a **hostname** (what the router shows in its DHCP list; it applies on the next Wi-Fi connection), the **time zone** (for the rule's time window) and the panel **language**.

> The panel requires a password and an authenticator (6 digits, a new code every 30 s). Until a password is set, every page redirects to `/password`. A device updated from an older firmware has no authenticator yet: sign in with the password and the panel shows a new key. Each code works once. After 5 wrong passwords, codes or API tokens in a row, each new mistake doubles a wait from 2 s up to 5 min. The sign-in lasts 12 hours, is forgotten on reboot, and a new sign-in replaces the previous browser. Changing the password or the authenticator asks for the current password and a code; changing the password signs out. HTTP Basic authentication is gone: scripts use the local API with its Bearer token.
> To use it away from home, turn on **Remote access** ([docs/REMOTE-ACCESS.md](docs/REMOTE-ACCESS.md)): never forward a router port to the device.
> If the configured Wi-Fi fails at boot, the ESP brings up the AP **and** keeps trying the network in the background. Once it connects, the AP is turned off.

### Panel language

The panel speaks **English, Portuguese, Spanish and French**. It opens in the browser's language (English when that is none of the four); **Settings → Language** fixes one for every browser. The text of the four languages sits in the firmware as one compressed table (`/i18n.js`), so it works in setup mode and without internet. The device sends short markers instead of the text and the browser writes the page, and redraws the pin drawing with its labels translated (the drawing itself stays in English, for opening it directly); it caches the table and downloads it again only after an update that changes the text. The panel needs JavaScript. Logs, the API, MQTT and ntfy stay in English.

Reserve the device's IP in your router (DHCP reservation): the panel and the local API are reached by IP. Name discovery over mDNS (`.local`) was measured and does not fit (see [Flash budget](#-flash-budget)).

### Cloudflare token

The **Cloudflare** page asks only for an API token. **Save and check** lists the domains it reaches; the DDNS record is then picked by domain and name (`home` or `home.example.com`) and created if it does not exist. No zone or record IDs to copy. The work runs in the background and the page refreshes until it is done; a failure shows Cloudflare's own message.

Create a custom token with **Zone → Zone → Read** and **Zone → DNS → Edit** for the DDNS, plus **Account → Workers Scripts → Edit**, **Account → Account Settings → Read** and **Zone → Workers Routes → Edit** for [remote access](docs/REMOTE-ACCESS.md). Restrict the zones to the ones in use. A device set up before keeps its IDs and shows its zone as selected.

---

## 🔌 IoT

The ESP-01 exposes four usable pins (GPIO0, GPIO2, TX/GPIO1, RX/GPIO3) and no analog input, so the device drives **one sensor and one actuator**, both digital. The pin drawing is on the IoT page (`docs/esp01-pinout.svg`, embedded).

### What the device does

The IoT page starts with a single choice:

| Role | Behaviour |
| --- | --- |
| **Sensor only** | Reads and publishes to ntfy (`[sensor] …`). |
| **Actuator only** | Obeys commands from the panel, the local API and ntfy. |
| **Sensor and actuator** | Both; with the **rule** on, the sensor drives the actuator in automatic mode. A manual command wins until `auto`. |
| **Nothing** | IoT off; the pins are left alone. |

The form is written by the browser (`web/iot.js`) from the saved setup the page carries; the device keeps every check on save. Each choice shows only the fields it needs. Every sensor and actuator type shows a one-line wiring hint (pull-up, supply, GPIO0/GPIO2 at boot). With a sensor or an actuator on TX (GPIO1) the firmware leaves the serial port off, but the chip's boot ROM still sends its own message on TX for a fraction of a second at every power-up and restart: do not put an actuator that must never pulse (a gate, a lock) on TX.

### Sensors

| Identifier | Sensor | Reading |
| --- | --- | --- |
| `dht22`, `dht11` | Temperature and humidity | °C or °F and % (the rule uses the one you pick) |
| `ds18b20` | Temperature (1-Wire) | °C or °F |
| `sht3x` | Temperature and humidity (SHT30/SHT31, I2C at address 0x44): SDA on the chosen pin and SCL on its pair (GPIO0 with GPIO2, RX with TX), with 4.7 kΩ pull-ups on both | °C or °F and % (like the DHT) |
| `aht20` | Temperature and humidity (AHT20/AHT21, I2C at 0x38, wired like the SHT3x); one not calibrated yet gets its init command | °C or °F and % |
| `bh1750` | Light (BH1750, I2C at 0x23, wired like the SHT3x) | lx (1 to 54,612) |
| `pir` | Presence | presence / free |
| `radar` | Presence radar (LD2410 or RCWL-0516, OUT pin): sees someone sitting still, where a PIR does not | presence / free |
| `contact` | Door or window (reed) | open / closed |
| `button` | Button or switch | pressed / released |
| `leak` | Water leak (probe module, D0) | wet / dry |
| `gas` | Gas or smoke (MQ-2, MQ-5…, D0 output) | gas / free |
| `float` | Float switch (water level) | high / low |
| `rain` | Rain (module with D0) | rain / dry |
| `digital` | Generic digital output (flame, soil, sound) | state names you choose |
| `distance` | HC-SR04 / JSN-SR04T (trig and echo on one pin) | cm, or a tank's level (%) or volume (L) |
| `pulses` | Flow or pulses (YF-S201) | pulses per 10 s, or the flow in L/min or mL/min |

**Unit** (on the IoT page, by sensor): °C or °F for a temperature. For a distance, **Tank level (%)** or **Tank volume (L)** take the distance to the water with the tank empty and full (and the volume when full): the level goes from one to the other, and never past them. For pulses, **Flow (L/min)** or **Flow (mL/min)** take the meter's pulses per litre (YF-S201: about 450); Home also shows the volume since boot. The rule's limits, the text on Home and in ntfy and MQTT's state text use the unit set; the API JSON keeps °C, cm and pulses (with `total`, the pulses since boot), so scripts and Home Assistant do not change with it.

### Actuators, by capability

The capability decides the control shown in the panel and the commands accepted.

| Capability | Identifiers | Control in the panel | Commands |
| --- | --- | --- | --- |
| **On/off** | `relay`, `pump`, `valve`, `lock`, `buzzer`, `gate` | switch + pulse (a gate: the pulse only, 1 s by default, like a gate opener's button) | `on`, `off`, `toggle`, `pulse 5` |
| **Level (PWM)** | `led`, `fan`, `motor` | switch + 0–100 % slider + pulse | the above + `50%`, `level 50` |
| **Position** | `servo` | open/close + 0–180° slider + pulse | `open`, `close`, `angle 90`, `pulse 3` |
| **Colour** | `strip` (WS2812, up to 60 LEDs) | switch + colour picker + brightness | the above + `color #ff8800`, `brightness 40` |

Every actuator also accepts `auto` (back to the rule) and `status` (no change; returns the state). Commands are case-insensitive. `open`/`close` are on/off: the servo goes to its open or closed angle.

Per actuator:

- **Pulse**: on for N seconds (1–3600), then off. The **Pulse** button on Home uses the seconds set on the IoT page (0 = the type's: relay 1, pump and valve 10, lock 3, fan 30…). A pulse is never saved as the state to restore, so a lock cannot reopen after a power loss. With the rule, the end of a pulse returns to automatic.
- **Safety off**: "turn off by itself after N minutes" (0 = never), for pumps, valves and heaters. With the rule, the actuator stays in manual afterwards, or the rule would turn it right back on.
- **After a power loss**: off, or the last manual command (`/iot.state`). A restart that is not a power loss (the scheduled restart, a watchdog, an update) leaves the actuator as it was, kept in RTC memory: on or off, the mode, the level, and the minutes counted for safety off; a running pulse comes back off.
- **Schedule**: **IoT → Actuator schedule** (in the menu while an actuator is set up) keeps a list of entries, as many as fit in 1 KB: days of the week, a time and an action (turn on or off, pulse, level, angle, colour, or back to automatic with a rule). Each one runs once, in its minute, as a command from the panel would, and holds until the next command; delete one with its ×. It needs the clock (local time, the time zone of **Settings**); after a restart without internet it goes on from the time before the restart, at most a minute ahead, until the clock is set (after a power cut it waits for the clock); an entry missed for up to 15 minutes (the device restarting) runs late, in order; one missed for longer is not run. A clock moved back does not run a minute twice. The list is kept in `/schedule` and goes with **Reconfigure**.

### Rule (sensor and actuator)

- **Digital sensor**: follow (on while active) or toggle (each activation flips the actuator).
- **Numeric sensor**: on above or below a limit, with a margin to turn off (hysteresis), so a relay does not chatter.
- **Proportional level**: a PWM actuator follows the reading linearly between the limit and a high limit.
- **Time window** (optional): the rule only turns the actuator on between a start and an end, in local time (22:00 to 06:00 wraps past midnight). Outside it, and while the time is not known (a power cut without internet), automatic mode keeps the actuator off. A manual command still holds until `auto`. The time zone is set on the **Settings** page, from a list of the official zones (UTC−12 to UTC+14, each with an example place; no automatic daylight saving); the local time shows under **Status**.

The form writes the rule back as a sentence ("Turns the fan on when the value goes above 28 °C and off when it drops below 26 °C") before you save.

### The IoT card on Home

**Home** shows the **IoT** card while a sensor or an actuator is set up and in use: the reading and the controls, with nothing to set there. The IoT page only sets the modules up.

The sensor is drawn by what it measures, in the unit set: a gauge per value on the scale of its datasheet (DHT11 0–50 °C and 20–90 %, DHT22 −40–80 °C, DS18B20 −55–125 °C, SHT3x −40–125 °C, humidity 0–100 %, HC-SR04 0–400 cm), with the saved rule's limit marked on the value it watches; a tank filled to its level, with the volume or the percentage inside and the limit as a line; the flow in large print with the volume so far; a lamp with the state's name for a digital sensor; the count for pulses.

The actuator gets the control for what it does: a switch for on/off (relay, pump, valve, lock, buzzer); a switch, a 0–100 % slider and steps of 10 % for a level (LED, fan, motor); open, close and the angle on a dial for a servo; a switch, brightness, a colour and five ready ones for a strip. All have the **Pulse** button and, with a rule, the mode and **Back to automatic**.

Commands go out without reloading the page and the values refresh every 5 s (`/iot/now`), not from a tab out of sight; a slider being moved is not overwritten. Values are announced to screen readers (`aria-live`); state is always written, never colour only. The card is drawn by the browser (`web/iot.js`), from what the page says is set up, so it costs only the script in the flash.

On/off settings across the panel are switches.

### Reconfiguring

**Reconfigure**, at the top of the IoT page once a sensor or an actuator is set up, asks twice: a confirmation page of its own, then the browser. With a panel password set, the page also asks for the current password and an authenticator code, as for a new password: the session cookie alone (readable on plain HTTP) does not clear the device. Once confirmed it deletes the sensor, the actuator, the rule, the saved state (`/iot.state`) and the API token: the actuator turns off and the local API stops answering until a new setup, which creates a new token. The form is then empty, for a new setup.

---

## 🖧 Local API

The same reading and the same commands, for scripts and home automation on the local network, **without internet**. The routes exist only while a sensor or actuator is configured (404 otherwise).

```bash
curl -H 'Authorization: Bearer <token>' http://192.168.1.50/api/state
curl -H 'Authorization: Bearer <token>' -d on http://192.168.1.50/api/cmd
curl -H 'Authorization: Bearer <token>' -d 'cmd=pulse 5' http://192.168.1.50/api/cmd
```

```json
{"api":1,
 "sensor":{"type":"dht22","status":"ok","text":"24.5 C, 61.0%","temperature":24.5,"humidity":61.0},
 "actuator":{"type":"fan","capability":"level","on":true,"mode":"auto","text":"on 60%","level":60},
 "battery":{"percent":76,"state":"on battery"}}
```

- The token (32 hex characters from the hardware RNG) is separate from the panel password. It is created when IoT is first configured and shown on the IoT page with these examples; **Generate new token** invalidates the old one. It is compared in constant time.
- `sensor`, `actuator` or `battery` is `null` when not in use. `battery` (with the [gauge](#-power-and-battery)) is the charge and `on supply`, `on battery`, `charging` or `gauge not answering`. `status` is `ok`, `waiting` or `error`. Extra fields per type: `active`, `temperature`, `humidity`, `distance`, `pulses`, `level`, `angle`, `color`, `pulse` (seconds left).
- A command that does not parse or does not fit the actuator returns **400** with `{"error":"..."}`; nothing changes.
- In Home Assistant, prefer [MQTT](#-mqtt): the device shows up on its own. Without a broker, HA reads it with the `rest` sensor and sends commands with `rest_command`.

> The panel and the API are plain HTTP (the ESP-01 has no memory for a TLS server). Use them on a trusted network and do not forward port 80 to the device. From outside, the same API answers at the [remote access](docs/REMOTE-ACCESS.md) address over HTTPS, with the same token; with the device offline, `/api/state` answers there from the last state, with `"online": false`.

---

## 📣 ntfy

### Server

[ntfy.sh](https://ntfy.sh) by default, or **your own ntfy server**: put its name in **ntfy server** on the ntfy page (`ntfy.example.com`, no `https://`, port or path; capitals are turned into lower case). Everything goes there: publishing, the action buttons, the command stream and, with remote access on, the Worker's checks of the command topic. The server must answer HTTPS on port 443 with a certificate the device trusts: Let's Encrypt (ISRG Root X1/X2) or Google Trust Services (GTS Root R1/R4), the roots already in the firmware. That covers the usual reverse proxies (Caddy, Traefik, nginx with certbot). A self-signed certificate or plain HTTP is refused, because a forged command would switch real equipment.

### Data topic (outgoing)

- `[ip] 1.2.3.4` at boot and whenever the public IP changes. It does not depend on Cloudflare.
- `[sensor] …` and `[actuator] …` when **Send readings and changes to ntfy** is on. Changes and command replies go out within seconds; periodic numeric readings at most once a minute (the ntfy.sh rate limit). With nothing to post, the device does not touch the network for ntfy: each post closes the relay and the command stream, which then reconnect.
- When a command topic is set, each IoT notification carries up to **three action buttons** that publish a command back: On/Off/Pulse, Off/50 %/100 %, or Open/Close/Pulse, depending on the actuator. With the rule on, the third button is **Auto**. You operate the device from the phone notification without typing.

### Command topic (incoming)

Set a **command topic** on the ntfy page (the button generates a random name). The device subscribes to it with a long-lived connection (`GET /<topic>/json`) and every message becomes a command, delivered in about a second. Replies to invalid commands go to the data topic as `[error] …`.

- **One TLS session at a time.** The ESP-01 has memory for a single TLS session. Before publishing, or when Cloudflare or the OTA is about to use the network, the stream closes. On reopening it asks for `since=<last id>`, and ntfy (which keeps messages for 12 hours) delivers whatever arrived in between. Nothing is lost; at worst a command waits a few seconds. Saving another server or command topic closes the stream at once and reopens it there, from that moment on (an ID from the old topic means nothing on the new one); the relay Worker does the same.
- **With remote access on**, the relay holds that session, so its Worker checks the command topic for the device (every 2, 5, 10 or 30 s, chosen on the ntfy page; 5 s by default) and sends each command down the relay. The page shows `relay` as the command state. If the relay stays down for more than a minute, the device's own stream takes over again, from the last message. The posts to the data topic go up the relay too and the Worker sends them (one try: a server that refuses it loses that message), so the relay is not closed for them.
- **The server's certificate is validated** (the roots above, already embedded), on the command stream and when publishing: a command forged on the path would switch real equipment, and a publish carries the token and, in the action buttons, the command topic. Until the clock syncs nothing is published; the message waits for the next attempt.
- Commands older than 10 minutes are ignored. Failed connections retry from 5 s up to 5 min. A stream silent for 2 minutes is reopened (ntfy sends a keepalive every 45 s).
- ntfy.sh topics are public by name (on your own server, unless it requires a login): whoever knows the command topic can send commands. Use a long random name (without a token, the panel refuses names shorter than 20 characters), different from the data topic, or an **ntfy access token** (used for both publishing and subscribing). The action buttons carry the command topic (and the token, if any), so keep the data topic private too.

---

## 🔋 Power and battery

With a battery and a solar panel (see [Battery and solar panel](docs/BATTERY-AND-SOLAR.md)), a **MAX17048** gauge (I2C, address 0x36) reports the charge. Pick its SDA pin on the **Settings** page; SCL goes on the pair (GPIO0 with GPIO2, RX with TX). The gauge shares the bus with the SHT3x when both sit on the same pair; with any other sensor or actuator the pins must differ, and the panel refuses a configuration that mixes them.

The top-right corner of the panel shows:

| Indicator | When |
| --- | --- |
| ⚡ Power | no gauge configured, or the battery full and idle (the supply holds it) |
| 🔋 Battery 76% | the charge is falling, or below 98% and not charging; turns yellow below 20% |
| ☀ Charging 76% | the charge is rising (solar panel or supply) |
| 🔋 Battery ? | the gauge did not answer |

The gauge is read every 10 s. The state, charge, voltage and rate (%/h) show under **Status**, and each change of state goes to the log. The charge and state also go in the state of the API and MQTT (`battery`); Home Assistant shows the charge as a battery sensor of the device.

## 📡 MQTT

For Home Assistant, Node-RED or scripts on the local network. Set it on the **MQTT** page: the broker (`host` or `host:port`, default 1883), user and password. Blank disables it.

| Topic (`<id>` = chip ID in hex) | Direction | Content |
| --- | --- | --- |
| `esp8266iot/<id>/state` | device → broker, retained | The same JSON as `/api/state`. Sent on connect, when it changes (at most once per second) and every 5 minutes even without a change, so a lost message does not leave Home Assistant without a state. |
| `esp8266iot/<id>/diag` | device → broker, retained | `{"heap":…,"block":…,"rssi":…,"up":…}`: free heap and largest block (bytes), Wi-Fi signal (dBm) and uptime (s). Sent on connect and every 5 minutes; Home Assistant shows them as diagnostic sensors of the device. |
| `esp8266iot/<id>/cmd` | broker → device | The same command text as the panel and the API (`on`, `pulse 5`, `50%`…). |
| `esp8266iot/<id>/avail` | device → broker, retained | `online`; `offline` comes from the last will when the connection drops. |

- **No TLS.** The device's only TLS session is already shared by DNS, ntfy and OTA. Use a broker on the local network, with a user and password: whoever can publish to the broker controls the actuator.
- Use the broker's IP: `.local` names (mDNS) do not resolve.
- A command that arrives retained (from before the connection) is ignored: it would repeat on every reconnect.
- Own minimal client (MQTT 3.1.1, QoS 0, no library). The connection only closes during the OTA download. Failures retry from 5 s up to 5 min.

### Home Assistant (discovery)

With the broker set, the device shows up in Home Assistant on its own (MQTT integration), as a device with the device name (**ESP8266 IoT** when unnamed) and the entities of the configured module:

| Module | Entity |
| --- | --- |
| DHT11, DHT22 | temperature and humidity `sensor` |
| DS18B20 | temperature `sensor` |
| SHT3x, AHT20 | temperature and humidity `sensor` |
| BH1750 | illuminance `sensor` (lx) |
| Distance, pulses | `sensor` |
| PIR, radar, contact, leak, gas, rain, float, button, digital | `binary_sensor` (motion for PIR, occupancy for the radar, door for contact, moisture for leak and rain, gas for gas) |
| Relay, pump, valve, lock, buzzer, gate | `switch` |
| LED, fan, motor | `light` with brightness |
| LED strip | `light` with color and brightness |
| Servo | `number` (0 to 180°) |

- A single retained message per device, at `homeassistant/device/esp8266iot_<id>/config`. Changing the module on the panel republishes it and removes from HA the entities that no longer exist.
- Commands from HA become the same text as the panel (`on`, `level 50`, `color #ff0000`, `angle 120`). A sensor with no reading yet is *unknown*.
- To remove the device from HA, delete it in the MQTT integration and clear the broker on the MQTT page.

---

## 🔁 Compatibility and adding modules

Installed devices update themselves, so the firmware never breaks an existing configuration:

- **Stable identifiers.** The configuration stores a sensor or actuator by its identifier (`"actuator":"relay"`), never its position in a table. Identifiers are not renamed or reused; display names and order can change freely. The one exception was the move to English: a configuration saved with the earlier Portuguese identifiers (`rele`, `ventilador`, `contato`…) falls under *unknown type* below, and the module has to be chosen again on the IoT page.
- **Versioned configuration.** `/config.json` carries `"v"`. On load, an older version goes through the migrations in order. Version 1 (types stored by table position) becomes version 2 on the first boot, and the original is kept as `/config.v1.json`. A missing field gets its default; an unknown field is ignored. In v1 a module only ran with a sensor; after the migration a module without a sensor stays off too, so no pin starts switching after the update. The v1 "command" (forced on/off) becomes the saved manual state. Since version 3 each key is a three-letter code (`sid` for the Wi-Fi name, `cft` for the Cloudflare token, and so on); a version 2 file, with the names in full, is still read whole (the firmware recognizes the old names by a 16-bit hash, and a compile-time check guarantees no two keys share one) and is written as version 3 on the next save. A firmware from before version 3, flashed by hand over a version 3 file, does not understand it and starts in setup mode.
- **Unknown type, safe stop.** If an OTA rollback leaves an older firmware reading a newer configuration, an unknown type keeps that part off (actuator released), shows a warning on the IoT page, and **the file is not rewritten**. Updating again brings everything back.
- **API contract.** Fields and commands are only ever added; existing ones keep their name and meaning. `"api":1` marks the version.

A new module that uses an existing capability is **one line** in `IoTCatalog.h`; panel, commands, API, ntfy and the action buttons follow without other code:

```cpp
{"heater", _A_HEATER, C_ONOFF, 60},   // identifier, label, capability, suggested pulse (s)
```

Only a new capability (for example a stepper motor) needs code: an output in `IoTService` and a control in `WebService`. CI tests the migrations with real configuration files from each version.

---

## 🌐 Public IP and DNS updates

The device checks its public IP **every 5 minutes** (while Wi-Fi is up and the clock is synchronized), whether or not Cloudflare or ntfy are configured:

1. Fetch the public IP over HTTPS. The body must be a single IPv4 and the certificate must chain to the roots in `CloudflareCA.h`. The lookup tries `api4.ipify.org`, then `icanhazip.com`, then `ifconfig.co`; all three present the WE1 → GTS Root R4 chain, the same one `api.cloudflare.com` already validates on devices in the field.
2. The log only records changes: the first IP, a new IP (`Public IP changed: old -> new`), or the lookup starting to fail. A failed lookup retries every minute and keeps the last known IP.
3. When the IP changes, the device asks the network's DNS server for the reverse name (PTR) over UDP.

The **Status** page shows the public IP, its reverse name, when it last changed and when it was last checked; the home page shows it next to the local IP.

With the DDNS record picked on the Cloudflare page (its **DDNS** card), a public IP different from the **last synchronized IP** (kept in memory) sends a `PATCH` to that record; a failure retries in a minute, then waits twice as long each time, up to 16 minutes, so a deleted record or a token without DNS Edit does not take the TLS session (and close the relay) every minute. The firmware does not rely on local DNS resolution: it is cached by TTL and returns Cloudflare IPs for *proxied* records. Each boot performs one initial `PATCH`, which is idempotent. The connection to `api.cloudflare.com` validates the certificate against the roots in `CloudflareCA.h` (GTS Root R1/R4, ISRG Root X1/X2). Older configurations with several record IDs keep the first one.

---

## 🔄 Signed OTA

```text
GitHub Releases ──(vN)──► ESP8266
  firmware.tagged.bin = gzip(firmware) + RSA-2048/SHA-256 signature
                        over SHA-256(SHA-256(gzip) || tag)
```

- Once a day, at the time set on the **Update** page (09:00 local by default; every 24 h of uptime until the clock is set), it queries `releases/latest`, through the relay's Worker when the relay is up. **Check now** asks at any time. It only installs `vN` tags **greater** than the current one, and the signature names the tag: the device checks it against the version it asked for, so an older release cannot be served under a newer tag (the GitHub connection itself is not validated).
- A build that embeds `public.key` makes the core `Updater` **verify the signature** in `Update.end()` and store only the gzip. Manual install downloads the same file as the daily check: `firmware.tagged.bin` when the key is in the build, `firmware.bin` when it is not. Releases still carry `firmware.signed.bin` (signed over the image alone) for devices from before the tagged signature. The bootloader reads the uncompressed size from the last 4 bytes; on the signed file those bytes are the signature length, and storing that trailer corrupts the sketch.
- The gzip is padded (FNAME field) to a multiple of 4 bytes: the core `Updater` hashes in 4-byte reads and silently fails on a tail of another size.
- PlatformIO embeds `public.key` before compilation (`pre:tools/embed_pubkey.py`), the same way arduino-cli does in CI. The link fails if the ELF lacks the verifier and that key.
- The linker script `ld/eagle.flash.1m64.ota.ld` shortens IROM by **400 KB**. That hole sits against the filesystem and the sketch can never occupy it; a firmware that grows past the cap fails at link time. `package_ota.py` also rejects a gzip/signature larger than the reserve.
- The download is aborted if Wi-Fi drops, a flash write fails, or no data arrives for 60 s. GitHub TLS uses a 16 KB buffer. DNS, ntfy, the ntfy command stream, the remote access relay and MQTT pause while OTA checks or downloads; the sensor, the rule, the schedule, a pulse and safety off go on, except for the seconds a TLS handshake holds the loop. If the heap cannot fit the session, the panel says so (with the free heap and the largest block), the device writes `/ota.pending` and reboots into recovery (panel and IoT off) to finish OTA; recovery gives up after 3 boots, each one ending when its retries run out (under a minute) or after 5 minutes without Wi-Fi, and the device restarts whole; what that check found is shown on the panel after the next boot (`/ota.result`). With the remote access relay up, **Check now** asks the relay's Worker, which reads the latest release on GitHub, so it needs no TLS session on the device (relay protocol 7); with no answer in 15 s the device checks on its own. A version rejected by `Update.end()` is remembered in `/ota.rejected` and only a manual install downloads it again.

### Signing key

- `public.key` is committed to the repository.
- The private key is **never** committed (it is in `.gitignore`). CI reads it from the **`OTA_SIGNING_KEY`** secret (PEM contents).
- **Back up the private key.** Without it, devices on the new firmware reject every OTA update and can only be reflashed over serial.
- **Guard who can use it.** Devices install a signed release on their own, so whoever can run the release job ships firmware to all of them. The `release` job runs in the `release` environment: in the repository's **Settings → Environments → release**, add required reviewers, allow only `main`, and keep `OTA_SIGNING_KEY` there as an environment secret instead of a repository one (`gh secret set OTA_SIGNING_KEY --env release < private.key`).

```bash
openssl genrsa -out private.key 2048
openssl rsa -in private.key -outform PEM -pubout -out public.key
gh secret set OTA_SIGNING_KEY < private.key
```

---

## 📏 Flash budget

The 1 MB flash holds the firmware, a **400 KB OTA reserve** (the next firmware, compressed) and a **64 KB LittleFS** for configuration. Every feature has to fit both the program area and, compressed, the OTA reserve. No feature or fix may take the firmware past **500,000 bytes**: `tools/firmware_limit.py` fails the PlatformIO build and CI above that.

| Item | Size |
| --- | --- |
| Firmware | 499,552 of 500,000 bytes (448 to spare) in CI's build; 499,936 (64 to spare) in PlatformIO's |
| Panel text, 4 languages | 337 texts (the pin drawing included), 45 KB as text, 16 KB in flash |
| Relay Worker | 9.2 KB of script, 5.3 KB in flash (byte-pair encoded) |
| Signed OTA package | ~363 KB of 400 KB (about 37 KB free) |
| Embedded images | 1.1 KB pinout (gzipped SVG); the ESP-01 photo is only in this README |
| Configuration filesystem | 64 KB, unchanged |

Kept small on purpose: page text in flash (`PSTR`) as 3-byte markers, with the text of the four languages in one table that the browser decodes (one column per language, rows ordered so similar texts sit together, an empty cell for text equal to English and one byte for text equal to the language before it), compressed by context mixing: each language is predicted from the same row in the language before it (pt from en, es from pt, fr from es), so a sentence repeated across languages costs almost nothing and a cognate pays only for what differs; 19 % smaller than zopfli on the table, about 0.8 KB less in the firmware once the decoder (`web/cm.js`, integers only, so every browser gets the same bytes) is counted. The browser decodes it once per firmware version (a fraction of a second) and keeps the result, the page HTML packed by the compiler (`H("...")` in `HtmlPack.h`: the 128 most frequent byte pairs, such as `='` and `</`, each become one byte from 0x80 up, pairs of pairs included; 4.6 KB of distinct texts take 2.4 KB plus a 256-byte table, about 1.7 KB less in the firmware; `_p` expands them as the page goes out, with no buffer, and the browser gets the same HTML), no `scanf` (one `sscanf` pulled about 3 KB of the C library), TLS roots as trust anchors (name and key only, 1.6 KB, no X.509 decoder), an own JSON reader and writer (`Json.h`, about 6 KB less than ArduinoJson; config.json is a table of fields), the log formats packed by the compiler with the log's own frozen pairs (`LOGP("...")`, about 1.2 KB), one-shot HTTPS requests without `HTTPClient` (about 6 KB), no libgcc unwinder or stdio `FILE` layer (`TlsTrim.h`, about 10 KB; printf output goes through `vsnprintf`), no float `printf`, LittleFS without its debug asserts (`LFS_NO_ASSERT`, 3.4 KB; errors are still return codes), flash strings packed byte by byte instead of each starting on a 4-byte boundary (`PSTR_ALIGN=1`, 0.75 KB; the core's `_P` functions read any address), loop constants left where they are instead of hoisted into registers (`-fno-move-loop-invariants`, 0.6 KB; the drivers that time bits, WS2812, DHT, 1-Wire and HC-SR04, count CPU cycles or `micros()`, so a slower loop body does not change a pulse), one TLS session at a time, TLS limited to ECDHE + AES-GCM (CBC, CCM, 3DES, ChaCha20, X25519, MD5, the TLS 1.0 PRF and client certificates are left out of the link by `TlsTrim.h`, about 29 KB; the fast P-256 stays, so the handshake is as fast as before; every server the device uses negotiates ECDHE + AES-128-GCM), lwIP without extras (`ip=lm2n`, about 10 KB: no NAT, IP fragmentation or AutoIP; SNTP keeps one server, so `Clock` alternates between `pool.ntp.org` and `time.google.com` until it syncs), an own HTTP server instead of `ESP8266WebServer` (about 12 KB: one client at a time, routes in a table in flash instead of `std::function`, no upload, Digest, keep-alive or chunked encoding; the page ends when the connection closes), a WS2812 driver without a library, the command word table in flash. **mDNS** was measured at about 21 KB and does not fit; use a DHCP reservation instead.

---

## 🛡️ Resilience

| Mechanism           | Behaviour                                                                  |
| ------------------- | -------------------------------------------------------------------------- |
| Wi-Fi lost          | Checked every 15 s and reconnected; 5 consecutive failures → reboot        |
| No internet         | Lookups fail, are logged and retry; panel, API, sensor, actuator and rule keep working. Reboot is reserved for lost Wi-Fi association and the automatic restart. |
| Critical memory     | Heap < 15 KB or fragmentation > 50 % on 3 consecutive checks (10 s) → reboot |
| Automatic restart   | On the days and at the time set in **Settings** (every day at 00:00 local by default; no day, never); every 24 h of uptime until the clock is set; after the update check when both are due, and skipped during OTA |
| Configuration mode  | No watchdog takes the AP down while it is active                           |

The panel's own defences: sign-in with a salted PBKDF2 password and an authenticator code, attempts that wait longer each time (the address of the last sign-in counts apart), a session cookie that is HttpOnly and SameSite=Strict and, at home (plain HTTP), counts only from the address that signed in, a form token per session, the Host check against DNS rebinding, and on every page `Content-Security-Policy: default-src 'self' 'unsafe-inline'; img-src 'self' blob:` (nothing loads or goes anywhere but the device) with `X-Frame-Options: DENY`. Remote access adds HTTPS only, HSTS and a per-address limit at the Worker ([REMOTE-ACCESS.md](docs/REMOTE-ACCESS.md)).

---

## 🧪 Tests

Native tests (Unity + PlatformIO) use Arduino core stubs in `test/stubs`. CI requires **100 % line, function and branch coverage** of the firmware headers, builds with no warnings (`-Wall -Wextra -Werror`) and runs everything again under **AddressSanitizer and UndefinedBehaviorSanitizer** (buffer overflow, use after free, leaks, undefined behavior). Whatever comes from outside the device (MQTT packets, commands, the Cloudflare answers, the ntfy stream, the relay's frames, `config.json`) is also **fuzzed** (libFuzzer, `test/fuzz/`). The relay Worker (`relay/worker.mjs`) has its own tests on Node, with the Workers runtime pieces imitated, also at 100 % coverage, and they run again on the minified script the firmware carries. So does the panel's IoT script (`web/iot.js`: the card on Home for each kind of sensor and actuator, and the setup form), with the browser imitated, and the panel text's decoder (`web/cm.js`): the table the firmware carries must decode to `web/i18n.tsv` exactly, in every language.

```bash
python -m venv venv && . venv/bin/activate
pip install -r requirements.txt

pio test -e native        # any host compiler
pio test -e sanitize      # ASan + UBSan (gcc or clang)
tools/static_check.sh     # cppcheck, as in CI
test/fuzz/run.sh 30       # fuzzing, 30 s per target (requires clang)
node --test relay/worker.test.mjs   # the relay Worker (Node 22)
node --test web/iot.test.mjs        # the panel's IoT script
node --test web/cm.test.mjs         # the panel text's decoder
./test/coverage.sh        # requires gcc (Linux) — same command as CI
```

Tests run on the computer, with the core simulated; every release also runs on a real ESP-01 before the next change ([on-device checklist](docs/HARDWARE-TEST.md)).

---

## 🤖 CI/CD

| Job (`ci.yml`) | When | What it does |
| --- | --- | --- |
| `plan` | always, first | Decides: is there new firmware (since the last `vN` tag)? only test changes? which version? publish? |
| `check` | always | Repository rules: every source file carries the SPDX license header; static analysis (cppcheck) with no findings; the relay Worker's tests at 100 % coverage, on the source and on the embedded script |
| `build` | new firmware | Embedded CSS/JS, TLS roots and relay Worker up to date, compiles with arduino-cli, firmware within **500,000 bytes**, signature verifier, OTA package size |
| `test` | after `build`, or alone when only tests changed | Tests + 100 % coverage, no warnings; again under ASan and UBSan |
| `release` | push to `main` with new firmware | Compresses, signs, **verifies the signature** and publishes the release |

The pipeline runs `plan → check → build → test → release`; if one job fails, the next ones do not run. Without new firmware (docs, workflow, tools), `build`, `test` and `release` are skipped. To force a release, use *Run workflow* with `release: true`.

The **web installer** has a workflow of its own (`.github/workflows/pages.yml`): a change to `install/` or `tools/web_installer.py` on `main`, or *Run workflow*, publishes it to [GitHub Pages](https://allanbarcelos.github.io/esp8266-iot/) in seconds, with no firmware build. It always flashes the latest published release: after each CI run on `main` it checks the site's `manifest.json` and deploys again when a newer release is out, so nothing has to be run by hand.

The **install counter** has a workflow of its own (`.github/workflows/counter.yml`): on a change to `counter/` (or the installer page) it runs the Worker's tests (100 % coverage) and deploys `counter/worker.mjs` to workers.dev through the Cloudflare API, creating its KV namespace on the first run. It needs the `CLOUDFLARE_API_TOKEN` (Account → Workers Scripts → Edit, Account → Workers KV Storage → Edit) and `CLOUDFLARE_ACCOUNT_ID` secrets. The installer page sends one beacon when a flash finishes; the Worker counts it at most once per address per day and keeps neither the address nor anything about the device (only a salted hash, for a day). The badge at the top reads the total.

---

## 📋 Log

Each line goes to Serial at once and waits in RAM (512 bytes); the device writes the waiting lines to LittleFS in one go every 10 minutes, when half the RAM is taken, and before a restart. Half full writes early a few times in a row (the boot), then at most once every 5 minutes: a sensor that chatters loses its oldest lines from RAM (they were on Serial) instead of wearing the flash out, so the flash is written a dozen times an hour at most. A line is never written from the Wi-Fi events. A line is stored as its time (4 bytes: Unix time once the clock is set, before that the seconds since boot, turned into Unix time on the way to the file when the clock arrives) and its text packed with a frozen table of 128 byte pairs (`LogPairs.h`, about half the size; a name in UTF-8 is kept as `?`). The current file, `/log.0`, takes about one LittleFS block (4 KB); full, it becomes `/log.1` and that one `/log.2`, whose lines go: the log never takes more than 3 blocks of the 64 KB, and survives restarts and updates. A kept file whose newest line is more than a day old goes too, even before the current one fills (checked every 10 minutes once the clock is set). Lines that wait in RAM are lost when the device crashes; the next boot logs where the loop was and the address (`Crashed in: …`), and **Status** shows the last crash (kept in `/crash`) until another one replaces it.

Every action on the panel or the API (a POST: sign-in, sign-out, a save, a command, an update, Reconfigure) is logged with its answer and the address it came from, such as `Web: POST /login 302 from 192.168.1.10`; from outside, through remote access, the address is the one the Worker saw, IPv6 included, marked `(relay)`. Reading pages and `/api/state` is not logged: Home Assistant polls it all the time.

**Log** on the panel shows the current file and the lines in RAM, each with its date and time in the time zone of **Settings** (written by the browser; `boot+N s` for lines from before the clock was set). **Download the log (24 h)** saves every file as `log.txt`, dated the same way (`/log.txt` alone gives the raw times).

A copy through ntfy (the data topic, prefixed `[log]`) is future work.

---

## 🔧 Local build

The ESP-01 has no auto-reset: to flash, tie **GPIO0 to GND** and power-cycle the adapter. After flashing, release GPIO0 and power-cycle again to run the firmware.

**PlatformIO** (`platformio.ini` already embeds `public.key`, the OTA linker script and drops float `printf`):

```bash
pio run -e esp8266                                   # build
pio run -e esp8266 -t erase  --upload-port COM4      # optional: wipe flash (config included)
pio run -e esp8266 -t upload --upload-port COM4      # re-enter flash mode after an erase
pio device monitor -b 115200 -p COM4
```

**arduino-cli** (same flags as CI):

```bash
arduino-cli config init   # skip if you already have an arduino-cli config
arduino-cli config add board_manager.additional_urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core update-index
arduino-cli core install esp8266:esp8266@3.1.2
python3 tools/ota_flash_ld.py
arduino-cli compile --fqbn esp8266:esp8266:generic:eesz=1M64 \
  --build-property build.flash_ld=eagle.flash.1m64.ota.ld \
  --build-property "build.float=" \
  --build-property "build.extra_flags=-DARDUINO_SIGNING=1 -DLFS_NO_ASSERT -DPSTR_ALIGN=1 -fno-move-loop-invariants" \
  --output-dir build
arduino-cli upload  --fqbn esp8266:esp8266:generic:eesz=1M64 -p /dev/ttyUSB0 --input-dir build
arduino-cli monitor -p /dev/ttyUSB0 --config 115200
```

Local builds report version `dev` and update to the latest release on the first OTA check (unless automatic update is off). After adding or changing panel HTML (`H("...")` in `WebService.h`), run `python3 tools/html_pairs.py` and commit `HtmlPairs.h`; CI runs it with `--check`. A stale table still works (the compiler packs with whatever pairs it has), only less. The panel's text must be ASCII (write `&ccedil;`, not `ç`): the tool refuses anything else. After changing `docs/esp01-pinout.svg`, run `python3 tools/embed_assets.py` and commit `Assets.h`.

The panel style and the IoT page script live in `web/panel.css` and `web/iot.js`. The device serves them gzipped (`/s.css`, `/iot.js`): the browser decompresses them and keeps them in its cache, and the URL carries a hash of the content, so a new version never uses a stale copy. After editing, run `python3 tools/embed_web.py` and commit `WebAssets.h`; CI runs `python3 tools/embed_web.py --check`.

Panel text lives in `web/i18n.tsv`: one row per text, with a key and the English, Portuguese, Spanish and French columns (empty = same as English). The C++ uses the key (`L_SAVE` in `I18n.h`) and `web/iot.js` the English text (`L('Save')`), which the build swaps for the row number. After editing the table, run `python3 tools/embed_web.py` and commit `WebAssets.h`, `I18n.h` and `test/i18n_en.h`. The table is compressed by `tools/i18n_cm.py` (context mixing, a few seconds) and decoded in the browser by `web/cm.js`; the two must stay the same model, number for number, and `web/cm.test.mjs` checks it on the table in `WebAssets.h`. With `pip install zopfli` the gzip of the rest comes out about 3 % smaller; without it the tool uses zlib, and the check compares the decompressed content either way.

The relay Worker lives in `relay/worker.mjs`; the device uploads it to the user's account itself. After editing it, run `python3 tools/embed_relay.py` and commit `RelayScript.h`; CI runs `python3 tools/embed_relay.py --check`. Its `VERSION` must match `RelayService::PROTOCOL`; raising both makes devices upload the new Worker after the update.

The TLS roots are kept readable in `ca/roots.pem` (name, expiry and SHA-256 of each). The firmware carries them in DER, which takes less flash and needs no decoding on each connection. After changing a root, run `python3 tools/embed_ca.py` and commit `CloudflareCA.h`; CI runs `python3 tools/embed_ca.py --check`.

---

## 🗺️ Status and next steps

What changed in the last round, how it was verified and what comes next: [docs/STATUS-AND-NEXT-STEPS.md](docs/STATUS-AND-NEXT-STEPS.md). What is worth porting from Tasmota: [docs/PORTING-FROM-TASMOTA.md](docs/PORTING-FROM-TASMOTA.md). Battery and solar panel: [docs/BATTERY-AND-SOLAR.md](docs/BATTERY-AND-SOLAR.md). Which of those items are implemented, and in which commit: [docs/IMPLEMENTATION.md](docs/IMPLEMENTATION.md).

---

## 📟 Device

The **ESP-01**: an ESP8266 with 1 MB of flash, about 80 KB of RAM, Wi-Fi and four usable pins (GPIO0, GPIO2, TX/GPIO1, RX/GPIO3) on an 8-pin header, powered at 3.3 V. The pin drawing, with what each pin can take, is on the IoT page.

<p align="center"><img src="docs/esp-01.jpg" alt="ESP-01 module" width="300"><br><sub>Photo: SparkFun, CC BY 2.0</sub></p>

---

## 📄 License

[MIT](LICENSE) © 2026 Allan Barcelos. Every source file carries an SPDX header (`SPDX-License-Identifier: MIT` and the copyright line); `python3 tools/license_headers.py` adds it to new files and the CI `check` job refuses a change without it. Third-party components and the courtesy requests are listed in [NOTICE](NOTICE). To report a vulnerability, see [SECURITY.md](SECURITY.md).
