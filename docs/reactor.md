# PlayStation: PS Reactor Core + p5plug

**PS Reactor Core is the main PlayStation engine.** p5plug is a lightweight control layer that adds local smart plug management. It does not implement its own Remote Play protocol.

- Official upstream: https://gitlab.com/psreactor/core
- Reactor is licensed under GNU AGPLv3; its source is not copied into p5plug.
- The Docker build obtains upstream source and submodules directly from commit `b3eab2cccdebd63b6d398df4ecbf61c07d66f0f1`. The image includes upstream licensing and source-version information. When redistributing Reactor, comply with its license, including source-code and notice requirements.
- Remote Play pairing, plugin installation and approval, macros and advanced configuration take place in the original Reactor web UI. p5plug displays status and offers selected actions from the authenticated Reactor API. Earlier releases may not expose this API; use the pinned commit or a compatible later version.

## Architecture

```text
Phone / PC
    |
    v
p5plug web + REST (Linux / Docker, 8080)
    |                               |
    | Reactor API (8091)            +--> Tuya / Shelly / Tasmota / HA / Homey
    v                               +--> local Matter.js controller (optional)
PS Reactor Core (Rust, ARM64/AMD64)
    | Remote Play                       (optional)
    +-----------------> PlayStation <--- BT waker (classic ESP32)

MCU p5plug = standalone plug hub + native USB keyboard on supported boards + optional remote Linux p5plug client
```

| Platform | Reactor engine | Plugs and web |
|---|---|---|
| Raspberry Pi Zero 2 W / Raspberry Pi 3/4/5, 64-bit OS | ARM64 | Yes |
| Docker Linux ARM64 / AMD64 | Yes, separate container | Yes |
| ESP32 / S3 / C3 / C6 (p5plug firmware) | No, use Linux gateway | Yes |
| Classic ESP32 with Bluetooth Classic | Separate upstream BT waker; not the entire Reactor engine | Different firmware from p5plug |

Use a 64-bit OS on Raspberry Pi. The Zero 2 W has 512 MB RAM; build the Reactor image on a more powerful ARM64 machine or use a compatible prebuilt upstream release. Memory consumption and stability on the Zero 2 W have not been verified.

## 1. Docker (Linux)

This stack uses host networking for LAN discovery and PlayStation communication. Keep the services on a trusted network and restrict their ports to the LAN/VPN using a firewall.

```sh
git clone https://github.com/quatrixone/p5plug.git
cd p5plug
cp .env.example .env
chmod 600 .env
nano .env
```

Set your own passwords and host LAN address in the local `.env` file (example placeholders only; never commit real passwords):

```dotenv
PANDA_PASSWORD=CHANGE_TO_YOUR_LONG_RANDOM_HUB_PASSWORD
P5_REACTOR_URL=http://127.0.0.1:8091
P5_REACTOR_PASSWORD=CHANGE_TO_YOUR_REACTOR_WEB_PASSWORD
P5_REACTOR_WEB_URL=http://192.168.1.50:8091
P5_CONSOLE_KIND=PS5
```

```sh
docker compose -f compose.reactor.yaml build
docker compose -f compose.reactor.yaml run --rm --no-deps reactor setup
```

During interactive Reactor setup, configure pairing and the web interface on port 8091 (e.g. `0.0.0.0:8091` for direct LAN access; use loopback if LAN access is unnecessary). The Reactor web password must match `P5_REACTOR_PASSWORD`. A separate Docker volume retains Reactor configuration, keys and pairing. See the [upstream setup guide](https://gitlab.com/psreactor/core/-/blob/main/SETUP.md) for additional pairing steps.

```sh
docker compose -f compose.reactor.yaml up -d
docker compose -f compose.reactor.yaml logs -f
```

- p5plug: `http://HOST_IP:8080`, admin + PANDA_PASSWORD.
- Reactor: `http://HOST_IP:8091`, reactor + P5_REACTOR_PASSWORD.
- Configure desired plugins, macros and automatic pass in the Reactor UI.
- Use p5plug to monitor Reactor, request wake/rest/restart/automatic pass and control plugs separately.
- For optional native Matter support, see the [Matter overlay](matter.md).

The Compose build follows the upstream source layout but has not been built in the test environment (Docker was unavailable). Verify it before deployment. If the standard `compose.yaml` stack is already running, stop it before starting this stack to avoid shared port or volume conflicts. **Do not delete the volume containing existing settings.**

## 2. Raspberry Pi / Linux without Docker

Install and start a compatible Reactor version following the [upstream documentation](https://gitlab.com/psreactor/core). Complete `reactor setup` and run `reactor run` in a separate service or terminal. Install the local p5plug hub following the README and set the environment variables:

```sh
export P5_REACTOR_URL=http://127.0.0.1:8091
export P5_REACTOR_WEB_URL=http://192.168.1.50:8091
read -rsp 'Reactor web password: ' P5_REACTOR_PASSWORD; echo
export P5_REACTOR_PASSWORD
.venv/bin/python -m app.hub
```

If Reactor runs on another machine, set its internal address. Use the same environment variables for Docker/Portainer. The standard Compose stack can connect to an existing Reactor server; `compose.reactor.yaml` builds both services.

## 3. MCU — optional p5plug Reactor control client

The unmodified Rust Reactor engine does not run on ESP32 or Pico W/Pico 2 W. The shared MCU firmware has its own web interface and plug providers and can forward console requests through p5plug on Raspberry Pi or a PC. Configure `firmware/PlugHub/secrets.h`:

```cpp
#define PANDA_CONSOLE_GATEWAY "192.168.1.50:8080"
#define PANDA_CONSOLE_TOKEN "LINUX_P5PLUG_HUB_PASSWORD"
```

Build the firmware as described in the README. If the gateway is not configured, supported direct plugs and the local USB keyboard work independently. Communication is limited to known API routes and authenticated by the hub password. Never publish `secrets.h`.

## 4. Bluetooth wake from full shutdown

For the optional experimental native Linux backend, see [Bluetooth](bluetooth.md). It requires a dedicated compatible Bluetooth Classic adapter. For standalone USB keyboard recovery without Remote Play, see [Hardware](hardware.md).

Remote Play wake generally requires rest mode and network wake enabled. To turn on a fully shut-down console, use the [official Reactor BT waker](https://gitlab.com/psreactor/core/-/tree/main/bt-waker), separate ESPHome firmware for a **classic ESP32 with Bluetooth Classic** (e.g. ESP-WROOM-32). S3/C3/C6 do not support Bluetooth Classic. Use a separate board from the p5plug firmware if you need both. Pair and configure the waker following the upstream instructions, including the console and controller MAC addresses.

Enable HTTP Digest authentication on the waker and configure the Linux/Docker hub:

```dotenv
P5_WAKER_URL=http://192.168.1.60
P5_WAKER_USER=reactor
P5_WAKER_PASSWORD=YOUR_WAKER_PASSWORD
P5_CONSOLE_KIND=PS5
```

The Bluetooth power-on button appears after configuration. An accepted HTTP request does not confirm that the console has already powered on.

## 5. p5plug REST API

All routes require HTTP Basic admin authentication or Bearer authentication with the p5plug password. POST requires `X-Panda-Request: 1` and `Content-Type: application/json`.

| Method | Path | Purpose |
|---|---|---|
| GET | /api/console | Reactor status, availability, automatic pass, plugins and last result |
| POST | /api/console/action | Request an action with JSON `{"action":"wake"}` |

Allowed actions: `wake`, `rest`, `restart`, `auto_on`, `auto_off`, `stop_pass`, `bt_wake`, `recovery_key`, `hid_macro`. See the [keyboard API](hardware.md#common-keyboard-api) for local HID actions. HTTP 202 indicates that the request was accepted, not that power-on or restart has completed. Use the original Reactor web interface for its full feature set. Console passwords are never returned to the browser.

**Safe power management:** p5plug does not automatically disconnect power to the PlayStation or perform hard power cycles. Disconnect power only after a safe shutdown, not during rest mode, updates or disk activity. Use both web interfaces on a protected LAN/VPN rather than exposing their HTTP ports publicly.

## Verification status

Automated tests validate Linux REST integration against a simulated Reactor API. They do not prove physical console pairing, real console control or Bluetooth wake. The Reactor Docker image and ESP32 firmware must be built and verified on their respective platforms.
