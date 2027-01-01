# Native Matter and Google Home

p5plug can use a **standalone local Matter.js controller** without Home Assistant, Homey or a cloud account. The Matter controller maintains its own fabric and communicates directly with compatible Matter devices using the Matter protocol. p5plug provides an authenticated API and plug UI; Matter.js performs secure commissioning and protocol operations.

The new provider is intended for On/Off Plug-in Unit and Dimmable Plug-in Unit endpoints. It supports commissioning with manual or QR payload codes, listing commissioned outlets, switching power and reading back the actual OnOff attribute. Existing integrations and PlayStation control remain independent.

| Platform | Local Matter protocol | p5plug control |
|---|---|---|
| Linux / Raspberry Pi ARM64 | Separate local Matter.js controller | Yes |
| Docker (Linux host networking) | Separate Matter.js container, own persistent fabric | Yes |
| ESP32 / Pico W / Pico 2 W p5plug Arduino firmware | Not implemented on the microcontroller | Bridge to a Linux p5plug Matter outlet |

Native ESP32 Matter would require a separate ESP-IDF/ESP-Matter controller implementation, which is not part of this firmware. A Pi Zero 2 W may not have enough RAM for both Reactor and Matter.js; use an adequately sized host and verify resource consumption.

## Google Home

There are two distinct integration directions:

- **Control plugs already in Google Home:** The official [Google Home APIs](https://developers.home.google.com/apis) are available through Android and iOS SDKs. There is no documented equivalent headless REST API for a Raspberry Pi/Docker/ESP32 client to enumerate and control the user's Google Home account devices. Full official account integration would require a native companion app using the Home SDK, OAuth registration, user permission and device support. This is not implemented.
- **Expose p5plug devices to Google Home:** [Google Cloud-to-cloud](https://developers.home.google.com/cloud-to-cloud) can expose a provider's devices to Google Home with account linking and fulfillment, not import all other providers' devices. A certified Matter bridge is another potential direction. Neither is implemented.

For Matter-capable plugs, **Matter Multi-Admin** solves local control without a Google Home account API:

1. In Google Home, select the Matter device and open its settings.
2. Open the linked Matter apps/services section and generate a temporary pairing code or QR payload.
3. In p5plug, add a Matter outlet and use the Matter pairing button. Choose the option for a device already on the network (Multi-Admin).
4. Enter the new pairing code while the commissioning window is open.
5. Refresh the commissioned outlet list, select the endpoint and save the record.

The device remains in Google Home and joins the independent p5plug fabric. Both controllers can control it. An original non-Matter Google Home device cannot become a Matter device just by adding it to Google Home.

See [Google's Matter setup and sharing guide](https://support.google.com/googlenest/answer/13127223). A native Android companion using the official SDK is the planned route for compatible non-Matter Google Home devices if account-wide access is needed. It would have to remain available for headless p5plug requests or provide direct mobile control; no such app or Google OAuth project has been shipped.

## Requirements

- 64-bit Linux, a reachable Matter-compatible device, IPv6 and multicast DNS (mDNS) on the local network.
- For Matter-over-Thread, an existing Thread border router and a working IPv6 route to the device.
- BLE/BlueZ is optional for already network-connected devices using Multi-Admin; it is required to onboard a new Wi-Fi device over BLE.
- Keep the Matter controller API on loopback. The upstream controller's WebSocket API does not authenticate clients.
- The Matter.js Server stable image is used because the previous Python Matter Server project has been retired. For reproducible deployments, pin an appropriate verified stable image version or digest after testing.

## Combined Docker stack: Reactor + Matter

First configure and initialize Reactor as shown in [reactor.md](reactor.md). Add this value to the local `.env`:

```dotenv
P5_MATTER_URL=ws://127.0.0.1:5580/ws
```

Then start the combined host-network stack from the repository directory:

```sh
docker compose -f compose.reactor.yaml -f compose.matter.yaml up -d --build
```

The Matter controller's data is kept in its own `matter-data` volume. Preserve that volume and its fabric secrets when upgrading. The p5plug UI remains on port 8080; the Matter controller API stays on 127.0.0.1:5580. Do not bind it to a public or LAN address.

For optional BLE commissioning of new Wi-Fi plugs, install and start BlueZ on the Linux host and power on its Bluetooth adapter. Add the BLE overlay:

```sh
docker compose -f compose.reactor.yaml -f compose.matter.yaml -f compose.matter.ble.yaml up -d --build
```

The optional BLE overlay mounts the host D-Bus socket read-only and uses the upstream unprivileged BlueZ backend. Set `P5_MATTER_BLUETOOTH_ADAPTER` in .env to the adapter's HCI index if necessary (default 0). Check host permissions and upstream BLE requirements. Do not run a privileged container just to bypass Bluetooth permissions.

For a new Wi-Fi plug, choose BLE pairing and supply the Wi-Fi network credentials. For fresh Thread devices that require provisioning a Thread dataset, use the controller's local management interface or first commission the device with an existing Thread-capable controller and then use Multi-Admin. No Thread dataset input is provided by the p5plug UI.

## Raspberry Pi without Docker

Install Matter.js Server following its [upstream instructions](https://github.com/matter-js/matterjs-server). Start the controller with storage in a private persistent directory and WebSocket listening on loopback port 5580, for example:

```sh
npx matter-server --listen-address 127.0.0.1 --port 5580 --storage-path "$HOME/.local/share/p5plug-matter"
```

The optional `--bluetooth-adapter 0` enables Bluetooth commissioning if the host supports it. Alternatively, start only the Matter container using `docker compose -f compose.matter.yaml up -d` and run the hub natively on the same host.

Then start the local p5plug application using its normal configuration plus:

```sh
export P5_MATTER_URL=ws://127.0.0.1:5580/ws
.venv/bin/python -m app.hub
```

Do not use the plain bridge-network `compose.yaml` to access the host loopback controller; the combined Reactor/Matter stack uses Linux host networking. Standalone MCU firmware can control a Matter plug after it is added to the Linux hub, by configuring a Bridge plug record with that hub's device ID and password.

## API

These endpoints are available on the Linux/Docker hub when enabled. The ordinary plug state routes work unchanged for stored Matter plugs. Keep the hub's HTTP endpoint restricted to a trusted LAN or encrypted VPN.

| Method | Path | Purpose |
|---|---|---|
| GET | /api/matter/outlets | List commissioned compatible outlet endpoints |
| POST | /api/matter/commission | Commission with a manual code or QR payload |
| POST | /api/devices | Save a Matter outlet record |
| GET / POST | /api/devices/{id}/state | Read or set and confirm OnOff |

All endpoints use p5plug authentication. POST also requires X-Panda-Request: 1 and Content-Type: application/json.

Commission request: `{"code":"INSERT_PAIRING_CODE","network_only":true}`. For new Wi-Fi BLE commissioning set network_only to false and optionally provide ssid/password. The request may take several minutes. Only the resulting node ID is returned.

Add an already commissioned endpoint using `{"provider":"matter","name":"Desk plug","node_id":"12","endpoint_id":1}` (example IDs from the outlet list). The hub rejects unlisted or non-outlet endpoints. Removing a p5plug record does not decommission the device from the controller. Use the controller's local management interface for fabric removal.

## Verification

The connector is tested against a simulated Matter.js WebSocket server, not a physical outlet. Real commissioning, Wi-Fi/BLE, Thread, IPv6/mDNS and the Matter Docker image require testing on the target network. This is not a certified Matter product. The p5plug API does not claim that a Google Home account has been linked or imported.

Upstream references:

- [Matter.js Server](https://github.com/matter-js/matterjs-server)
- [Matter.js Docker](https://github.com/matter-js/matterjs-server/blob/main/docs/docker.md)
- [WebSocket API](https://github.com/matter-js/matterjs-server/blob/main/docs/websockets_api.md)
- [Google Home APIs](https://developers.home.google.com/apis)
- [Google Home OAuth setup for Android](https://developers.home.google.com/apis/android/oauth)
