# Firmware status and next steps

Status on 2026-12-31, after a second review round (below); before it, the review round of 2026-11-03 (`3448696` to `0839938`) and the remote access round (`0786c91` to `084cdb7`). What went in, and in which commit, is in [IMPLEMENTATION.md](IMPLEMENTATION.md).

## Where we are

A 1 MB ESP-01 that keeps the Cloudflare DNS pointing at home, reads a sensor and drives an actuator. It can be controlled from the web panel (in four languages, behind a password and an authenticator), a local API, ntfy and MQTT, and Home Assistant finds the device on its own. The panel and the API also open from anywhere, at the user's own HTTPS address, through a Cloudflare Worker the device sets up itself. It updates itself through signed OTA and installs from the browser.

| | |
| --- | --- |
| Firmware | 499,936 of 500,000 bytes (64 to spare) in PlatformIO's build; 499,552 (448 to spare) in CI's |
| Signed OTA package | ~363 KB of 400 KB |
| Static RAM | 39,784 bytes |
| Native tests | 655, with 100 % of lines, functions and branches |
| Panel IoT script tests | 28 on Node, 100 % of lines, functions and branches, on the source and minified |
| Relay Worker tests | 33 on Node, 100 % of lines, functions and branches, on the source and on the embedded script |
| In CI | no compiler warnings, ASan and UBSan, cppcheck, fuzzing of 9 inputs |

## New repository (2027-01-01)

The project moved to a new repository of the same name. The version check, in the firmware and in the relay Worker, asks by the new number (`1520591471`), and the relay protocol goes to 11, so devices upload the new Worker by themselves. A device on v169 or older asks by the old number: it finds no update and needs one installation over serial (the web installer or `esptool`).

## Second review round (2026-12-31)

A review of the whole project, repeated by independent reviewers, then one commit per fix, each with tests that fail without it. Not tried on a real ESP-01 yet: before the release, see to recovery with GitHub blocked, a Wi-Fi outage with a schedule, and a pulse during an update.

- **Recovery always ends.** A check out of retries, or no Wi-Fi, left the device in recovery, without panel and IoT, for hours or until a power cycle. Each counts as one of the 3 boots now.
- **The schedule goes on without internet.** A Wi-Fi outage restarts the device, which lost the time and could skip the "off" of a pump. The schedule and the time window go on from the time before the restart, kept in RTC memory.
- **The IoT runs during a download.** A pulse or safety off could end up to 10 minutes late.
- **A "toggle" rule survives a restart:** the first reading after the 00:00 restart turned the output off.
- **The update check goes before a restart at the same time;** it never ran on those days.
- **Relay Worker (protocol 10).** A request over 8 KB gets 431 instead of making the device drop its connection, which anyone with the address could do; only the panel's cookie goes down (Cloudflare Access adds a long one); a replaced connection fails only its own requests, at once.
- **CI.** The runner image is pinned: Ubuntu 26.04's cppcheck stopped every release.
- **Room.** The embedded Worker is minified further, which paid for all of it: 499,968 to 499,936 bytes.

Left for later: with the device gone but its connection not closed yet, `/api/state` answers 504 after 20 s instead of the last state; the waits for an offline device add up for requests in the queue; an ntfy command on its way during a power cut can be lost.

## Review round (2026-11-03)

A review of the whole firmware, the relay Worker and CI, then one commit per fix, each with its tests (100 % coverage kept). Sizes are PlatformIO's build (`pio run -e esp8266`), which came out 112 bytes above the README's arduino-cli figure before the round.

- **Actuator safety.** Three failed readings in a row turn automatic mode off (a loose sensor cable left a heater on). A DS18B20 with its line shorted read a valid 0.0 C, and one that lost power 85.0 C: both are failed readings now. A restart that is not a power cut (the 00:00 restart, a watchdog, an update) keeps the actuator as it was, from RTC memory, with the minutes counted for safety off. An actuator on TX was switched by the boot's log lines: the serial port stays off then. The AHT20's CRC is checked.
- **Schedule.** Minutes missed while the loop was held (an update, a restart) run late, in order, up to 15; a clock moved back does not run a minute twice. Nothing after a NUL reaches `/schedule`.
- **Flash and storage.** The log writes early at most once per 5 minutes after a burst, so a chattering sensor cannot wear the flash out. A config write cut short (file system full) no longer replaces the good one.
- **Panel.** The Host check takes the hostname only in a home network's domain (`garage.evil.com` passed as `garage.local`). An answer has a deadline as the request did (a slow reader held the loop for minutes). Waits and sessions survive `millis()` wrapping. The API's attempt count is split like the panel's, so wrong tokens from elsewhere do not hold the owner's scripts out. A new authenticator's first code is not refused.
- **Network.** The OTA download has a 10-minute deadline (a byte every 59 s from someone on the path held the IoT loop for good), and gives the network back between tries. DNS update failures back off up to 16 minutes instead of closing the relay every minute. MQTT pings every half keepalive, so a broker that only receives QoS 0 publishes is not dropped as stalled. The reverse DNS takes only the server's answer to a random id. A failed route after a relay upload keeps the Worker's new secret.
- **Relay Worker (protocol 8).** An IPv6 client counts as its /64, and one address holds at most 4 of the 16 places in the queue.
- **CI.** The release job runs in a `release` environment, ready for required reviewers.
- **Room.** Shorter help texts in the four languages paid for part of it; the firmware ends at 499,968 bytes of 500,000 (32 to spare), from 499,088.

Left on purpose: the GitHub certificate on OTA (~1.5 KB, no room; until then someone on the path can still block updates, or make the device reboot into recovery after failed downloads); batching the Worker's state writes (no room for the script); the install counter's count in KV, which is a read-modify-write and only an estimate (a Durable Object would make it exact).

## Remote access round (2026-10-15)

- **Remote access without a port or a computer at home.** The device keeps a WebSocket over TLS to a Cloudflare Worker in the user's account; requests to the user's address go down it and through the same panel, sign-in and API as at home. The device deploys the Worker itself with the API token (own domain or workers.dev), with a new secret per upload, and again after an update that changes the relay protocol. With the device offline, `/api/state` answers from the last state to the token holder. The Worker limits sign-in and API requests per address.
- **ntfy commands through the relay.** Only one TLS session fits, so the Worker polls the command topic for the device (2, 5, 10 or 30 s) and sends the commands down the relay; if the relay stays down a minute, the device's own stream takes over.
- **Cloudflare from the token alone.** The page lists the token's domains and picks the DDNS record by name, created if missing. No IDs to copy.
- **Cost:** +20 KB of firmware, of which 4.2 KB is the Worker itself (byte-pair encoded) and 1.9 KB the new panel text in four languages. About 1.2 KB more static RAM.

- **One arbiter for the network** (`NetArbiter.h`): the services that need the single TLS session queue by priority (OTA, public IP, DNS, Cloudflare setup, ntfy post, relay, ntfy stream), everyone else closes before the turn runs, and a new session waits up to 30 s for the heap it needs (MQTT paused meanwhile) instead of failing. Status shows who has the network and who waits, the slowest loop and how many passed 200 ms.
- **Where a crash happened:** each part of the loop (a service of the network turn, or web, wifi, iot, mqtt) writes its name to RTC memory as it starts. After an exception or a watchdog reset the next boot logs it with the address the chip recorded: `Crashed in: ip near 0x4021...`. The address points into the ELF of that release. (A first version wrote from the core's crash callback, which did not run on a real software watchdog reset.)
- **The relay deploy overflowed the loop's stack** (found with the address above, `epc1` in `WiFiClientSecureCtx::_run_until`, on v154). The loop runs on a 4 KB stack; the deploy's frames (`_deploy` 1,568 bytes, `_upload` 656, `cfapi::call` 480, `https::exchange` 176) plus the TLS write path and the interrupts on top went past it. Below the stack sit the core's own fields: once overwritten, the core can no longer yield, and the software watchdog fires while TLS waits for data. One Answer serves every call of the deploy now, and the request bodies live in helpers that return before the upload: `_deploy` 896 bytes, `_upload` 304. Status shows the lowest free stack since boot.
- **The panel's CSS and JS came through the relay as binary:** the device sends them gzipped, and a Worker gzips again a body whose `Content-Encoding` says gzip unless the Response is built with `encodeBody: 'manual'`. Fixed in the Worker; the relay protocol went to 2, so a device on the new firmware uploads the new Worker by itself.

Every release of this round ran on a real ESP-01 before the next one, Cloudflare API calls, Worker upload and relay included.

## Size and security round (2026-10-14)

From 499,248 to 475,136 bytes (−24 KB, a measured analysis first, every step with the native tests, the sanitizers and the fuzzers green), plus the fixes from a security review. Commits in [IMPLEMENTATION.md](IMPLEMENTATION.md).

### Space

- **C runtime:** the libgcc unwinder (nothing unwinds with `-fno-exceptions`) and newlib's stdio `FILE` layer (printf now goes through `vsnprintf`) out of the link: −10.3 KB.
- **TLS roots as trust anchors** (name and key only): −3.2 KB of flash, about 4 KB less heap during each TLS session, no certificate parsing before the handshake.
- **One-shot HTTPS without `HTTPClient`** (`TlsClient.h`): −5.8 KB.
- **Own JSON reader and writer** (`Json.h`), with config.json as a table of fields: −6.4 KB. ArduinoJson stays only in the tests, as an independent check.
- **Web panel code:** routes in a table, escaping as the text goes out, status rows without `String` temporaries, shared strings: −1.9 KB, same pages.

### Security

- **OTA signature bound to the version tag.** Over the unvalidated GitHub connection, an older release, genuinely signed, could be served as a newer one; the signature now covers the tag the device asked for (`firmware.tagged.bin`).
- **HTTP request deadline** (3 s) and a header cap: a slow client could hold the loop, and with it the actuator's safety timer.
- **Three sign-in counts** (API, the owner's address, everyone else): one wrong request every 5 min could keep the owner and the API out for good.
- **Panel password as a salted hash** (PBKDF2-HMAC-SHA1), converted on the first boot.
- **Host check** against DNS rebinding, with Settings, Other addresses for a tunnel's name. A Cloudflare tunnel under its own name needs that name once (see [REMOTE-ACCESS.md](REMOTE-ACCESS.md)).
- **Cloudflare IDs and token** checked before they are saved.
- **Authenticator steps from the browser's clock kept apart**, so a browser clock running ahead cannot lock the authenticator.
- **CI actions pinned by commit**, with Dependabot.

Every release of this round ran on a real ESP-01, HTTP/1.0 to the Cloudflare API and the tagged OTA signature included.

## Before that (2026-10-13 to 2026-10-14)

### Space

- **Lean web server** instead of `ESP8266WebServer`: −12.3 KB (`bdf2a7e`). That room went to the time window, the SHT3x, the battery gauge, the device name and the panel in four languages.
- **No `sscanf`:** a hand parser for the OTA recovery file, −3.2 KB (`c5c8470`).
- **MD5 and the TLS 1.0 PRF out of the link** (`TlsTrim.h`): −1.8 KB. Every suite the device offers is AES-GCM, which exists only in TLS 1.2, and there BearSSL uses neither. The fast P-256 stays: the generic one would free about 10 KB more, but every handshake would get slower.
- **HMAC-SHA1 from BearSSL** in `Totp.h` instead of its own SHA-1: −736 bytes. The TLS stack keeps both anyway (SHA-1 for certificate chains, HMAC for the TLS 1.2 PRF). The native tests run the old SHA-1 as a stub (`test/stubs/bearssl/bearssl.h`), checked by the RFC vectors.
- **LittleFS without its debug asserts** (`LFS_NO_ASSERT`, in PlatformIO and CI): −3.4 KB (`0d66b4b`). Errors still come back as return codes; only the checks for misuse of its API go.

### Security

- **Panel sign-in with a mandatory authenticator** (`365a27e`). HTTP Basic is gone. The panel uses a form, a session cookie (12 h, RAM only) and an RFC 6238 code. Each code works only once, also after a reboot or with the clock pushed back. Without SNTP (setup access point) the browser's time is used. Changing the password or the authenticator asks again for the current password and a code. Signed-in forms carry a CSRF token per session. Details in [SECURITY.md](../SECURITY.md).

### Features

- **Panel in English, Portuguese, Spanish and French**, from one compressed table that the browser decodes (`c5c8470`).
- **Settings page**, time zone and time window, SHT3x, MAX17048 battery gauge, device name and hostname, MQTT TelePeriod: see [IMPLEMENTATION.md](IMPLEMENTATION.md).
- **ESP-01 photo back** on the panel (`93361fd`): AVIF, 3.2 KB, on its white background (first transparent; on the dark page the board looked loose). An own codec decoded by the browser was tried first (`0d66b4b`). It beat WebP below 2 KB, but AVIF needs no decoder in the firmware. In the same room it gives a much better picture (SSIM 0.963 against 0.886), so the own codec was removed.

### Name

- The project is **esp8266-iot**. The repository was renamed from `esp8266-dns` (see "Repository rename" below).

## How it was verified

- Native tests, sanitizers, cppcheck and fuzzing on every change, as in CI.
- MQTT ran against a real Mosquitto, and discovery against a real Home Assistant. That test was done by hand, in an environment set up for it; it is not in CI.
- The web installer was tested in Chrome and Edge, with the serial port simulated.
- **On a real ESP-01, every release:** each update is installed and used on the device before the next change; the [on-device checklist](HARDWARE-TEST.md) lists what to look at. What only hardware shows (timings, heap, Wi-Fi, the sensors and actuators, Cloudflare and the relay) is confirmed there.

## Decisions worth remembering

- **500,000-byte limit.** A project rule, checked in CI. Every change fits inside it, in both builds (PlatformIO's comes out about 400 bytes larger than CI's).
- **The fast P-256 stays.** Dropping it frees about 10 KB, but ECDHE and ECDSA on P-256 (every handshake) would use the slower generic code. Not a trade worth making while other room exists.
- **The ESP-01 photo is in the README, not in the firmware** (since 2026-10-17): on a dashboard it was decoration, and its kilobyte went back to the budget. The panel keeps the pin drawing, which the setup needs.
- **Images in formats the browser decodes.** A decoder of our own costs flash; AVIF and SVG cost none.
- **Never open a port to the device.** The ESP-01 does not serve HTTPS; access from outside goes through a tunnel with its own login.
- **Three sign-in counts, not one per address.** The API token, the address of the last sign-in and everyone else each have their own. A full table per address does not fit in memory.
- **HTTP/1.0 for the device's own requests.** No chunked encoding to decode, as the OTA and the ntfy stream already did.
- **MQTT without TLS.** The only TLS session that fits is already shared by DNS, ntfy and OTA.

## Repository rename (esp8266-dns → esp8266-iot)

Done in two phases, so no device stopped updating. GitHub answers the old
name with a 301, and the version check takes only HTTP 200.

1. The version check (firmware and relay Worker) asks by the repository's
   number, `/repositories/1520591471/releases/latest`, which survives any
   rename; released, and every device took it.
2. The old name went from the download path, the User-Agent, the MQTT
   discovery (`mf`, `o.name`), the sketch (`esp8266-iot.ino`), the panel's
   default name and footer link, the installer and README links and the
   tests. The compile action builds through a link named after the sketch,
   so the checkout's folder name does not matter to arduino-cli.

The web installer moved to `allanbarcelos.github.io/esp8266-iot/`; the old
address does not redirect (GitHub Pages). Never create a repository named
`esp8266-dns` again: it would end GitHub's redirects from the old name.

## Next steps

In order, with an effort estimate. Items that change the firmware need room first: after the review fixes of 2026-12-31 only a few dozen bytes are left (see below). The PZEM-004T energy meter (about 1 KB with its Home Assistant entities) waits for room.

1. **Make room.** The long help texts of the Cloudflare, remote access and ntfy pages (four languages each) and the Worker's own size are the first candidates. Half a day.
2. **Act on the loop measurements.** Status now shows the slowest loop and how many passed 200 ms, and the log names the service of each new worst. With field numbers, decide what to shorten (the TLS handshakes are the expected culprits). Half a day.
3. **Stable release channel.** Automatic OTA installs only versions marked as stable; the others stay as beta, for whoever wants them. About 1 day; ~0.2 KB.
4. **End-to-end test in CI.** Bring the Mosquitto and Home Assistant test, manual today, into CI. About 1 day; does not change the firmware.
5. ~~**Field diagnostics.**~~ Done: Status keeps the last crash, and MQTT publishes heap, Wi-Fi signal and uptime (`116ddc3`).
6. **The INA219** ([BATTERY-AND-SOLAR.md](BATTERY-AND-SOLAR.md)). Small. The battery already goes in the API and MQTT state (`c0dceb7`).
7. **Validate GitHub's certificate on OTA.** Today the signature protects the image, but someone in the middle of the connection can block updates. Half a day; ~1.5 KB.
8. **Smaller pieces:** a physical button, a backup second Wi-Fi, a remote log through ntfy ([PORTING-FROM-TASMOTA.md](PORTING-FROM-TASMOTA.md)).

Battery and solar panel, with or without a charge reading: [BATTERY-AND-SOLAR.md](BATTERY-AND-SOLAR.md). Powering it does not change the firmware. The charge reading competes with the button for the two free pins.
