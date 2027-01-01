# p5plug — PlayStation Hub (MVP)

**Standalone PlayStation recovery controls and smart plugs in one dashboard.** The primary feature is local PlayStation control, with optional extended functionality through the independent Rust engine [PS Reactor Core](https://gitlab.com/psreactor/core) (GNU AGPLv3). p5plug adds local smart plug control, a REST API and a shared web interface for Raspberry Pi, Docker, ESP32 and Pico W / Pico 2 W.

## Standalone hardware profile

p5plug targets compact, **independently powered Wi-Fi + native USB device/HID** hardware connected directly to the PS5 USB data port (with a suitable data cable or connector). It must keep its own network service and configured smart plugs online when the console USB port is unpowered. Bluetooth, Remote Play, Android and another gateway are not required for supported direct LAN plugs or local keyboard actions.

- **ESP32-S3/S2:** native USB HID and local Wi-Fi plug control with the shared C++ firmware. Suitable for mini USB-C boards with an appropriate independent power path.
- **Raspberry Pi Pico W / Pico 2 W:** the same C++ application now has an Arduino-Pico / TinyUSB device backend with LittleFS persistence. Pico 2 W is preferable for memory headroom; the new port still requires compilation and hardware validation.
- **Raspberry Pi Zero 2 W and other suitable Linux boards:** [USB gadget keyboard setup](docs/hardware.md), optional original Reactor and native Matter.
- **Other MCU / Linux boards:** use a true programmable USB device controller, Wi-Fi, an adequate independent supply, and a supported platform adapter. Fixed USB Serial/JTAG or USB-to-UART is not HID.

See [hardware, independent power, and USB keyboard setup](docs/hardware.md). Never power the hub through the PS5 alone or connect two USB power outputs together. Use a board-approved power path, reverse-current protection, and USB VBUS monitoring. When the PS5 supplies no USB power, the hub can still control its plugs, but it cannot send input to an unpowered or nonresponsive console.

Original Reactor plugins, automatic kernel-crash classification, and an Android companion are still roadmap work on the MCU ([engine portability](docs/engine-port.md)). Bluetooth support is retained as an unrelated optional extension.

For keyboard-first Docker on an independently powered Linux device, use `compose.local.yaml` plus `compose.hid.yaml`.

## Dashboard and login

The Linux hub opens a login form for admin and PANDA_PASSWORD. The session expires after 12 hours or on logout or server restart. Basic and Bearer authentication remain available for API clients. MCU firmware uses browser authentication. The dashboard links to Remote Play, payloads, PlayStation controls, plugs and hub details. The two PS5 tabs require the Linux hub.

## PlayStation

- Reactor status, Remote Play wake, rest mode, restart, automatic pass and plugin overview.
- [PS5 settings, pairing, wake, controller buttons and payload delivery](docs/remoteplay.md) in the Linux hub. The optional Chiaki helper runs locally.
- Optional experimental native Linux Bluetooth Classic power-on, or the upstream separate classic ESP32 waker.
- Local smart plugs as an independent feature; no automatic hard power cycling of the console.
- Raspberry Pi and Docker can run the optional full upstream Reactor; ESP32-S2/S3 and Pico W/Pico 2 W have a local keyboard runtime and can optionally access Reactor through a Linux p5plug gateway.

**[Set up PS Reactor, the combined Docker stack, ESP32 and Bluetooth wake](docs/reactor.md).**

## Smart home integrations

Plugs also work without Reactor. The native Matter integration uses a standalone Matter.js controller running on the Linux host; it does not require Home Assistant, Homey or a cloud account. Compatible Matter devices already connected to Google Home can be added to the p5plug controller using Matter Multi-Admin.

**[Set up Matter and learn about Google Home integration](docs/matter.md).** Google Home account-wide device access is not implemented. Google's official Home APIs target Android and iOS, not a headless Linux/ESP32 REST client. For non-Matter Google Home devices, use a supported local provider or an optional Home Assistant/Homey connector.

## Deployment options

- **ESP32-S2 / ESP32-S3 / Pico W / Pico 2 W:** shared Arduino C++ firmware with native USB keyboard, embedded web server and shared UI. Configuration uses NVS (ESP) or LittleFS (Pico). Maximum 12 saved devices.
- **ESP32 / ESP32-C3 / ESP32-C6:** legacy Wi-Fi plug-only firmware remains available; these chips cannot provide native programmable USB keyboard HID with their integrated USB hardware.
- **Raspberry Pi Zero 2 W / Raspberry Pi 3, 4, 5 / Linux PC:** Lightweight Python HTTP server without a heavy framework. Configuration is stored in JSON. Maximum 100 saved devices.
- **Docker:** The same Linux application and REST API. Use a 64-bit Raspberry Pi OS Lite or DietPi installation with ARM64 Docker on Raspberry Pi, or AMD64 on a PC.
- **Bridge:** Either an MCU or Linux can control an individual plug already configured in another p5plug hub. Automatic import is not implemented.

This is not a native Android or iOS application. Its responsive shared web frontend works on phones, tablets and PCs. The existing user interface is localized in Slovak; project documentation and source comments are in English.

## Compatibility

| Connector | ESP32 | Pico W / Pico 2 W | Raspberry Pi / Docker | Requirements |
|---|---|---|---|---|
| Shelly Gen1 | Direct | Direct | Direct | Local HTTP / Basic authentication |
| Shelly Gen2+ | Direct | Direct | Direct | RPC; Digest authentication is implemented only on Linux |
| Tasmota | Direct | Direct | Direct | HTTP, optional credentials |
| Tuya / Smart Life LAN 3.1–3.5 | Optional 3.4/3.5, experimental | Via bridge only | Direct (TinyTuya) | Local Wi-Fi device, local key, IP, ID and DPS; not every model |
| Matter | Through p5plug Bridge | Through p5plug Bridge | Native standalone Matter.js controller | Commissioned Matter plug; IPv6/mDNS; optional BLE and Thread border router |
| Google Home | Through shared Matter devices via Linux Bridge | Through shared Matter devices via Linux Bridge | Matter Multi-Admin for compatible devices; no Google account import | See [Google Home limitations](docs/matter.md#google-home) |
| Home Assistant | Existing HA | Existing HA | Existing HA | switch.* entity and long-lived access token, HTTP |
| Homey Pro | Existing Homey | Existing Homey | Existing Homey | Local API key with control permissions and device ID |
| Bridge | Direct | Direct | Direct | Another p5plug hub on the LAN |
| Demo | Yes | Yes | Yes | Virtual plug, no hardware required |
| Zigbee / MQTT | Not directly | Not directly | Not directly | Through optional HA/Homey if the underlying plugs are supported |

Capabilities: turn plugs on/off, verify state, list/filter/add/remove records, and show power in watts when supplied by Shelly Gen2+ or Homey. The hub reads the device response rather than pretending a command succeeded. Matter supports commissioning and listing available plug endpoints; other connectors use manual configuration. Scheduling, energy history, OTA and cloud access are not implemented.

## 1. Run on Raspberry Pi without Docker

Clone the repository:

```bash
git clone https://github.com/quatrixone/p5plug.git
cd p5plug
```

On Raspberry Pi OS Lite / DietPi / Debian / Ubuntu:

```bash
sudo apt update
sudo apt install -y python3 python3-venv
bash install-linux.sh
read -rsp 'Hub password (at least 12 ASCII characters): ' PANDA_PASSWORD
echo
export PANDA_PASSWORD
.venv/bin/python -m app.hub
```

Open `http://RASPBERRY_PI_IP:8080` in your browser. Sign in as **admin** with the configured PANDA_PASSWORD. Run `hostname -I` to find the IP address.

On RHEL / Rocky / AlmaLinux use `sudo dnf install python3 python3-pip`.
On Windows, the application can also run with Python 3.10+ (`python -m venv .venv`, `.venv\Scripts\python.exe -m pip install -r requirements.txt`; set `$env:PANDA_PASSWORD` in PowerShell, then run `.venv\Scripts\python.exe -m app.hub`). Linux is the target test platform.

Environment variables:

- PANDA_BIND — default: 0.0.0.0.
- PANDA_PORT — default: 8080.
- PANDA_DATA — default: the data/ directory next to app/.
- PANDA_PASSWORD — required; set a unique password with 12+ printable ASCII characters and no spaces.
- P5_REACTOR_* and P5_WAKER_* — optional PlayStation engine and Bluetooth wake configuration, see [Reactor](docs/reactor.md).
- P5_MATTER_URL — optional local Matter controller WebSocket URL, e.g. `ws://127.0.0.1:5580/ws`; see [Matter](docs/matter.md).

Plugs and keys are stored in `data/devices.json`. On Linux, the file is created with mode 0600. Protect backups as well. Stop the hub before copying the file to another machine.

## 2. Docker Compose on Raspberry Pi or PC

Prerequisite: working Docker Engine and Docker Compose v2 for your host architecture.

For the optional original PlayStation engine, use [the Reactor stack](docs/reactor.md). To add Matter, use the [Matter overlay](docs/matter.md).

For the standalone plug hub without Reactor or Matter:

```bash
cp .env.example .env
chmod 600 .env
nano .env
# Set a unique, long PANDA_PASSWORD.
docker compose up -d --build
docker compose logs -f
```

Application: `http://SERVER_IP:8080` (or your port from .env). Sign in as admin with your password. Settings persist in the `hub-data` Docker volume. Running down without `-v` keeps the volume. Do not run two instances against the same volume at once. Restrict HTTP access to a trusted LAN or VPN through the host firewall.

For Portainer Standalone, first build the image on the host:

```bash
docker build -t p5plug:local .
```

Use `compose.portainer.yaml` as a stack and set PANDA_PASSWORD in Portainer. The image must be available on the target host. Swarm requires an accessible registry and suitable persistent storage; this example is not a Swarm cluster configuration.

## 3. MCU firmware — ESP32-S2/S3, Pico W / Pico 2 W

Install [Arduino CLI](https://arduino.github.io/arduino-cli/) and the board core you need. See [the hardware guide](docs/hardware.md) for power and USB port requirements.

ESP32:

```bash
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.12 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install ArduinoJson@7.4.2
```

Pico W and Pico 2 W (Earle Philhower Arduino-Pico core, not Arduino Mbed):

```bash
arduino-cli core update-index --additional-urls https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli core install rp2040:rp2040@6.5.0 --additional-urls https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli lib install ArduinoJson@7.4.2
```

Configure private Wi-Fi and hub credentials:

```bash
cd firmware
cp PlugHub/secrets.example.h PlugHub/secrets.h
nano PlugHub/secrets.h
```

Set WIFI_SSID, WIFI_PASSWORD, PANDA_PASSWORD and your actual board-specific safe VBUS sense GPIO. Follow the [independent power](docs/hardware.md#independent-power-required) requirements. Leave PANDA_RECOVERY_KEY empty until you have validated the correct recovery key. USB HID is enabled by default on the four primary target boards. For existing secrets.h files with PANDA_ENABLE_USB_HID set to 0, change it to 1 on HID-capable boards.

Pico only: reserve LittleFS space via the build profile. For a known blank filesystem, temporarily set PANDA_INIT_LITTLEFS to 1, boot once to initialize, then set it to 0 and rebuild with the same partition layout. Never enable formatting on an existing device with data you need to preserve.

Build the target:

```bash
bash build.sh esp32s3
bash build.sh esp32s2
bash build.sh picow
bash build.sh pico2w
```

Run only the command for your actual board. The script selects native USB device/TinyUSB settings, no Bluetooth stack on Pico, and 256 KB LittleFS for the Pico targets. Use a different full `arduino-cli` FQBN for a vendor-specific board after checking its USB settings.

For ESP32 upload, supply the appropriate serial programming port (e.g. `bash build.sh esp32s3 /dev/ttyUSB0`). For Pico, hold BOOTSEL while connecting to the programming computer and copy the generated `firmware/build/PlugHub.ino.uf2` to the mounted boot drive. Use the board's normal programming instructions; do not program through the console.

After provisioning, connect the device USB data port to the console and power the hub **separately**. Locate the hub address via the DHCP server/router or serial log, open `http://HUB_IP/`, and sign in as admin using PANDA_PASSWORD.

NVS/LittleFS retains settings across ordinary restarts; erasing flash or changing the filesystem partition can remove them. Wi-Fi credentials must be changed by rebuilding and flashing the firmware. HTTPS and OTA are not implemented. See the [firmware build checks](.github/workflows/firmware.yml); a compile result is not proof of correct PS5 USB enumeration.

Legacy plug-only targets can be built with full FQBNs `esp32:esp32:esp32`, `esp32:esp32:esp32c3`, or `esp32:esp32:esp32c6` and USB HID disabled.

### Optional direct Tuya 3.4/3.5 on ESP32 (experimental)

The external [LynkTuyaLocal](https://github.com/F1chter/LynkTuyaLocal) library (MIT) is relatively new and has not been tested with this firmware. Install it in the Arduino sketchbook libraries directory via ZIP in the Arduino IDE or:

```bash
mkdir -p ~/Arduino/libraries
git clone https://github.com/F1chter/LynkTuyaLocal.git ~/Arduino/libraries/LynkTuyaLocal
```

If you use a different Arduino sketchbook, use its libraries directory (see `arduino-cli config dump`). Set PANDA_ENABLE_TUYA to 1 in secrets.h, compile and upload again. Tuya will appear in the connector list. The library requires a 16-byte local key and supports protocol 3.4/3.5. ESP32 must have valid NTP time for state changes. In offline networks, configure a local NTP host using NTP_HOST. Use the Linux/Docker hub and Bridge for Tuya 3.1–3.3 or incompatible devices.

If optional Tuya compilation fails, disable it. The local HTTP connectors remain available.

## 4. Add smart plugs

On first launch, add a virtual Demo plug and test on/off without hardware. Then add a real plug:

- **Shelly Gen1:** IP, channel 0, optional local credentials.
- **Shelly Plus/Pro/Gen3+:** IP, channel 0. ESP32 supports only Basic authentication, not Digest. Use the Linux hub through Bridge for secured Gen2+ devices. Do not disable necessary authentication.
- **Tasmota:** IP, channel 1, optional HTTP username and password.
- **Tuya / Smart Life:** The plug must already be paired and support a local protocol. Find its IP, version, local key and ID using TinyTuya. Some plugs use a DPS other than 1. Cloud-only devices and Zigbee plugs are not supported by this direct driver.

After installing TinyTuya on Linux, run:

```bash
.venv/bin/python -m tinytuya scan
.venv/bin/python -m tinytuya wizard
```

The wizard generally requires your own Tuya Developer Cloud project linked to the Smart Life account, subject to Tuya's current terms. Its generated files may contain sensitive keys; never commit them. Re-pairing a device may change its local key. See the [TinyTuya documentation](https://github.com/jasonacox/tinytuya).

- **Matter:** Enable the local Matter.js controller, pair or share a Matter outlet, and select the commissioned outlet from the list. See [Matter setup](docs/matter.md).
- **Home Assistant:** IP:8123 (e.g. 192.168.1.50:8123), a switch entity such as switch.outlet, and a long-lived access token. Optional; Home Assistant is not required for other connectors.
- **Homey Pro:** Local IP, ID of a device with onoff capability, and a local API key with appropriate permissions. Create the API key in the Homey Web App (Settings / API Keys, depending on version), and retrieve the ID from https://tools.developer.homey.app/. Homey Cloud without local Pro access is unsupported.
- **Bridge:** Add the plug on the first hub. Click ID on its card and copy it. Add a Bridge record on the second hub with the first hub's IP:port, internal ID and PANDA_PASSWORD. Do not create loops (hub A → B → A).

Do not include http:// in a device address. Direct legacy drivers accept private IPv4 addresses (10/8, 172.16/12, 192.168/16 or 100.64/10 for Tailscale). Linux additionally accepts loopback for tests. DHCP reservations are recommended. Some Tuya plugs permit only one local connection at a time; close other local clients if necessary.

## 5. Integrate with your own application (Rust or other languages)

All variants use the common plug API. Authenticate using HTTP Basic admin:password or Bearer hub password. Write requests require X-Panda-Request: 1. HTTP on a LAN is unencrypted.

| Method | Path | Purpose |
|---|---|---|
| GET | /api/info | Platform and enabled connectors |
| GET | /api/devices | Device list without credentials |
| POST | /api/devices | Add a device |
| GET | /api/devices/{id}/state | Verify current state |
| POST | /api/devices/{id}/state | Set state with JSON {"on":true} or {"on":false} |
| DELETE | /api/devices/{id} | Remove the record, not turn off the plug |

[Reactor API](docs/reactor.md#5-p5plug-rest-api) and [Matter setup endpoints](docs/matter.md#api) are documented separately.

Example for the Linux hub (ESP32 uses port 80):

```bash
export HUB_URL=http://192.168.1.30:8080
read -rsp 'Hub password: ' HUB_PASSWORD; echo
curl -u "admin:$HUB_PASSWORD" "$HUB_URL/api/info"
curl -u "admin:$HUB_PASSWORD" "$HUB_URL/api/devices"
curl -u "admin:$HUB_PASSWORD" -H 'X-Panda-Request: 1' -H 'Content-Type: application/json' \
  -X POST "$HUB_URL/api/devices" -d '{"name":"Test","room":"Office","provider":"demo"}'
# Use the ID from the previous response:
ID=INSERT_ID
curl -u "admin:$HUB_PASSWORD" -H 'X-Panda-Request: 1' -H 'Content-Type: application/json' \
  -X POST "$HUB_URL/api/devices/$ID/state" -d '{"on":true}'
unset HUB_PASSWORD
```

Response: `{"online":true,"on":true}`, with optional watts in W. HTTP 502 reports online:false and on:null. HTTP 409 means the outlet did not confirm the requested state. The client must use the returned state, not optimistically toggle the UI.

Rust example (reqwest with the json feature, serde_json and tokio):

```rust
async fn set_plug(
    hub: &str, password: &str, id: &str, on: bool,
) -> Result<serde_json::Value, reqwest::Error> {
    reqwest::Client::new()
        .post(format!("{hub}/api/devices/{id}/state"))
        .bearer_auth(password)
        .header("X-Panda-Request", "1")
        .json(&serde_json::json!({"on": on}))
        .send().await?
        .error_for_status()?
        .json().await
}
```

For remote access, use a VPN (e.g. Tailscale on Raspberry Pi) or an authenticated HTTPS reverse proxy on your infrastructure. Never embed API keys in distributed frontend JavaScript. The backend may use its own credential store.

## 6. Security and MVP limitations

- The hub does not implement HTTPS, multiple user accounts, certification or a security audit. Never expose its HTTP port directly to the internet. Use an isolated IoT network and a strong password. MCUs store plug keys in unencrypted NVS or LittleFS; Linux stores them in a local file.
- Restrict external service tokens to necessary permissions. The Bridge uses the remote hub password; share it only with trusted devices.
- The standalone Matter controller API must remain on loopback. Keep fabric credentials, pairing codes and Wi-Fi passwords private. Do not expose port 5580.
- Pairing is supported only through the optional Linux Matter controller; generic Bluetooth discovery and universal brand compatibility are not implemented.
- Google Home's official account/device API is not implemented, and p5plug is not a certified Matter bridge.
- Never automatically disconnect PlayStation power while the console is running or in rest mode.
- Do not use this prototype with life-critical or hazardous devices (e.g. critical heating or medical devices). Respect electrical ratings. Opening or modifying mains-voltage hardware is unnecessary.
- Verify each physical outlet, including recovery after a power outage, before deployment.

## 7. Tests and verification status

```bash
python3 -m pip install -r requirements.txt
python3 -m unittest discover -s tests -v
node --check web/app.js
```

Automated tests cover authentication, CSRF, adding/deleting devices, state, persistence, offline handling, mock HTTP connectors, TinyTuya, the local Bridge, Reactor API, simulated Matter.js WebSocket commissioning/control, keyboard macro validation/report release and simulated native Bluetooth wake/address restoration. JavaScript syntax is checked. No physical plugs, consoles, USB gadget, Bluetooth adapter or Matter commissioning hardware were available. The Docker stacks and all MCU builds require target-platform verification. The Pico firmware port and self-powered USB behavior have not been tested on hardware. The local Chromium installation could not launch the optional browser smoke test.

To run the optional browser smoke test on your own computer (Playwright + Chromium):

```bash
pip install playwright
PYTHONPATH=. CHROMIUM=/usr/bin/chromium python3 tests/ui_smoke.py
```

Do not treat this MVP as production-ready until hardware and deployment tests have been completed.

## Protocol references

- [PS Reactor Core](https://gitlab.com/psreactor/core)
- [Matter.js Server](https://github.com/matter-js/matterjs-server)
- [Google Home APIs](https://developers.home.google.com/apis)
- [Google Home Matter Multi-Admin](https://support.google.com/googlenest/answer/13127223)
- [TinyTuya](https://github.com/jasonacox/tinytuya)
- [LynkTuyaLocal](https://github.com/F1chter/LynkTuyaLocal)
- [Shelly](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch/)
- [Tasmota](https://tasmota.github.io/docs/Commands/)
- [Home Assistant REST API](https://developers.home-assistant.io/docs/api/rest/)
- [Homey Web API](https://api.developer.homey.app/)
- [Arduino-ESP32](https://docs.espressif.com/projects/arduino-esp32/)
