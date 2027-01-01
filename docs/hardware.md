# Standalone hardware profile

The primary target is a small, always-on hub with Wi-Fi or LAN, Bluetooth, and a USB device-mode port connected to the user's console. The hub must execute its local keyboard actions and control its configured plugs without a mandatory PC, phone, cloud account, or Remote Play session. A phone is an optional companion, not part of the minimum recovery path.

## Hardware matrix

| Platform | Local plug hub | USB keyboard | Bluetooth | Original Reactor engine |
|---|---|---|---|---|
| Pi Zero 2 W (64-bit Linux) | Existing Linux app | Linux USB gadget backend | Classic + BLE; native wake experimental, adapter-dependent | Upstream Linux ARM64 build; RAM/stability unverified |
| Raspberry Pi 4/5 or other ARM64/AMD64 Linux | Existing Linux app | Only with a device-capable USB controller and exposed UDC | Onboard or USB Bluetooth Classic/BLE where supported | Upstream Linux build |
| ESP32-S3 | Existing C++ app | Native USB OTG/TinyUSB keyboard and local bounded keyboard macros (experimental) | BLE only, not Bluetooth Classic wake | No full upstream engine port |
| Original ESP32 (WROOM/WROVER) | Existing C++ app | No native USB device controller | Bluetooth Classic + BLE; separate upstream wake firmware | No full upstream engine port |
| ESP32-C3/C6 | Existing C++ app | Fixed-function USB Serial/JTAG is not USB gadget HID | BLE only | No full upstream engine port |
| Other Wi-Fi/Bluetooth/USB-device boards, e.g. RP2350/Pico 2 W | Port needed | Hardware-dependent | Hardware-dependent | Port needed |
| Android companion | Existing responsive browser client | Native USB gadget generally requires OS/vendor support; Bluetooth HID depends on device/OS and console support | Future companion | No Android engine or companion APK implemented |

USB host sockets are not necessarily USB gadget ports. On Linux check the actual UDC with `ls /sys/class/udc`. Do not connect two USB host ports together. On ESP32 use a native OTG connector, not the USB-to-UART programming connector. For a single chip, S3 is the ESP32 USB + Wi-Fi + BLE target; the original ESP32 is the Bluetooth Classic option. BLE is not interchangeable with Classic controller wake.

## Local USB keyboard (no Remote Play)

This interface sends a physical keyboard report over USB, independently of the PS5's network services. It cannot guarantee that a frozen kernel accepts input. Test the actual recovery screen and key on your firmware; no particular key is assumed by default. A keyboard cannot recover every crash. The API does not automatically infer a crash from lost ping, repeatedly send keys, or cut power.

### Pi Zero 2 W / compatible Linux

Use Raspberry Pi OS Lite 64-bit. On a Pi Zero 2 W, enable `dtoverlay=dwc2,dr_mode=peripheral` in the board's boot config (`/boot/firmware/config.txt` on current Raspberry Pi OS, or `/boot/config.txt` on older versions), then reboot. Ensure the USB data connector is in peripheral mode and the Pi has a suitable independent power supply. Consult the board documentation for power and port wiring; do not backfeed power between hosts.

On the Linux host:

```bash
sudo modprobe dwc2
ls /sys/class/udc
sudo groupadd -f p5hid
sudo usermod -aG p5hid "$USER"
getent group p5hid
# Use the actual numeric GID printed by getent.
sudo bash scripts/setup-usb-keyboard.sh "$(getent group p5hid | cut -d: -f3)"
```

This script creates a standard boot keyboard with eight-byte input reports. It refuses to replace an already bound gadget or existing HID device. Run it again after each reboot (or arrange a dedicated systemd oneshot after boot); it does not persist configfs changes. Log out and back in after adding your user to the group. Connect the gadget/data port to the console using a compatible data cable.

For a native hub, set `P5_HID_DEVICE=/dev/hidg0` and start the hub as the unprivileged user in the p5hid group. Set `P5_RECOVERY_KEY` only after identifying the required key (supported keys below).

### Docker, without running Reactor

Configure `.env` with the hub password, actual numeric `P5_HID_GID` from the host, and optionally `P5_RECOVERY_KEY`. The HID device must exist before starting the container; the overlay exposes only that keyboard node to the unprivileged hub.

```bash
docker compose -f compose.local.yaml -f compose.hid.yaml up -d --build
```

To add Bluetooth wake and Matter, first configure each as described in [Bluetooth](bluetooth.md) and [Matter](matter.md). Then, if wanted, use:

```bash
docker compose -f compose.local.yaml -f compose.hid.yaml \
  -f compose.bluetooth.yaml -f compose.matter.yaml up -d --build
```

Set `P5_MATTER_URL=ws://127.0.0.1:5580/ws` when adding the Matter controller. If using the original Reactor instead, replace `compose.local.yaml` with `compose.reactor.yaml` and complete the upstream pairing/setup. All overlays require a native Linux host with physical device access, not Docker Desktop or a remote cloud server.

### ESP32-S3/S2 firmware

Set `PANDA_ENABLE_USB_HID 1` in `firmware/PlugHub/secrets.h`. Select **USB-OTG (TinyUSB)** and disable USB CDC on boot when building as a dedicated keyboard; program via a separate UART/debug connector. The S3 Arduino CLI FQBN for a generic board is usually `esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default`; verify the board-specific options with `arduino-cli board details --fqbn esp32:esp32:esp32s3` and select the TinyUSB mode if the option names differ.

Set `PANDA_RECOVERY_KEY` only after verifying the console's recovery behavior. The firmware runs local keyboard operations even if no Reactor gateway exists. Its network server and direct Wi-Fi plug providers remain available after each bounded macro. This firmware has not yet been compiled or exercised on actual hardware. The S3 cannot natively do the Classic Bluetooth controller wake; a separate compatible Bluetooth Classic solution is needed if that function is required. Native Matter on the microcontroller is still a separate implementation task.

## Common keyboard API

Authenticated `GET /api/console` contains a `hid` capability object with enabled/available, last report state, and optional recovery key. USB gadget availability on Linux means the local device node is writable; it does not prove that the console has enumerated the device.

Use the existing authenticated `POST /api/console/action` with header `X-Panda-Request: 1` and JSON:

```json
{"action":"hid_macro","steps":[{"key":"enter","hold_ms":100},{"wait_ms":500},{"key":"escape"}]}
```

This is an illustrative macro for testing on a normal keyboard host, **not a recommended PS5 crash sequence**.

- Keys: enter, escape, space, tab, backspace, up, down, left, right, f1 through f12.
- Maximum 16 steps, maximum 5 seconds of configured wait/hold time, at least one key. Holds 50–500 ms; waits 1–2000 ms. No modifiers, arbitrary commands or arbitrary device paths.
- `{"action":"recovery_key"}` sends the locally configured key once.
- Linux reports `reports_sent`; ESP32 reports `reports_attempted`. Neither is confirmation from the console.
- The web interface can send an individual key or the configured recovery key. Saved macros, scheduled execution, crash classification and automatic recovery are future work. The original Reactor's Remote Play macros have a different schema and are not automatically compatible.

The implementation does not execute arbitrary upstream plugin binaries on an MCU. See [Engine portability](engine-port.md) for milestones and the Android companion boundary.

## Hardware validation gates

1. Confirm that the USB gadget enumerates as a keyboard on an ordinary host; test a known key and release report.
2. On the console, verify the intended key in an ordinary safe menu, then confirm the behavior of the specific crash/recovery screen if it occurs. Do not intentionally force destructive crashes.
3. Verify that plug control remains available with the console disconnected and without Internet.
4. Test Bluetooth wake only on the configured own console, confirm the adapter is restored, and check simultaneous Wi-Fi and BLE/Matter operation.
5. For unattended operation, test a reboot, Wi-Fi loss, cable removal and power loss. Require explicit evidence before enabling any automatic recovery.
