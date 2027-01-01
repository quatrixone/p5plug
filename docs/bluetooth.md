# Native Bluetooth Classic wake (experimental)

The optional native Linux service uses BlueZ management and a directed HCI page to the user's own paired console. The approach is documented by [PS Reactor bt-waker](https://gitlab.com/psreactor/core/-/tree/main/bt-waker) (MIT) and [AuRoN89/ps5-bt-wake](https://github.com/AuRoN89/ps5-bt-wake) (CC BY 4.0); no source is copied. This is separate from the USB HID keyboard and from BLE commissioning.

**Hardware requirement:** use a dedicated Bluetooth Classic adapter whose driver supports changing its public address through BlueZ. A built-in Pi adapter may not support this operation. Do not use an adapter that is shared with another active Bluetooth connection or Matter's BLE commissioning. Use a separate compatible USB adapter if necessary. Only configure your own console and paired controller; do not attempt to connect to other devices.

Install BlueZ (`btmgmt` and the legacy `hcitool` must be available; check the package for your OS). Identify the dedicated adapter with `btmgmt info`. Obtain your own console and paired controller Bluetooth addresses according to the upstream bt-waker documentation. Configure the following private settings in `.env`:

```dotenv
P5_NATIVE_WAKER_TOKEN=REPLACE_WITH_RANDOM_TOKEN_AT_LEAST_24_CHARACTERS
P5_BT_ADAPTER=hci1
P5_BT_ADAPTER_MAC=
P5_BT_CONTROLLER_MAC=
P5_BT_CONSOLE_MAC=
```

Fill in the actual original adapter address and the distinct paired controller and console addresses. Use `openssl rand -hex 32` to generate a private token. Keep the environment file mode 0600. Never publish the token or Bluetooth addresses.

```bash
docker compose -f compose.local.yaml -f compose.bluetooth.yaml up -d --build
```

For native Linux without Docker, run `python3 -m app.native_waker` with P5_BT_TOKEN (same token as above) and the adapter/address settings, as a dedicated service granted CAP_NET_ADMIN and CAP_NET_RAW. Set `P5_NATIVE_WAKER_URL=http://127.0.0.1:8092` and `P5_NATIVE_WAKER_TOKEN` in the **unprivileged** hub's environment. Do not give the web app root or raw Bluetooth privileges. The Bluetooth service listens only on loopback with a private bearer token. No MAC address is accepted through the API. Docker grants the Bluetooth sidecar only the two required networking capabilities, not privileged mode.

The sidecar verifies the original adapter address, temporarily changes it for a single page, and attempts to restore the original address and power state in a finally block. If restoration fails it refuses further requests. Inspect the adapter manually after an interrupted operation or unexpected shutdown; restart only after the actual hardware address has been restored. Do not stop or unplug the adapter while a wake operation is active. If the driver cannot change its public address, use the existing optional upstream ESP32 wake service rather than repeatedly retrying. A page accepted by the controller is not proof of console power-on. Observe the actual console.

This implementation is tested using simulated adapter behavior only. The Linux BlueZ commands, kernel capability behavior, actual adapter address changes, and PS4/PS5 wake have not yet been verified on hardware. Native Bluetooth Classic controller wake is distinct from BLE HID.
