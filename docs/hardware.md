# Standalone hardware profile

The primary target is a compact **independently powered Wi-Fi + USB HID** hub, connected to the PS5 USB data port. No Bluetooth, PC, phone, cloud account, or Remote Play session is required for local keyboard actions or supported direct LAN plugs.

## Hardware matrix

| Platform | Wi-Fi + native USB HID | Plug control | Delivery status |
|---|---|---|---|
| ESP32-S3 mini boards (e.g. XIAO ESP32S3 / generic S3) | Native USB OTG/TinyUSB | Local HTTP drivers; optional experimental Tuya 3.4/3.5 | Shared MCU firmware; generic S3 build profile |
| ESP32-S2 mini boards | Native USB OTG/TinyUSB | Same ESP32 drivers | Shared MCU firmware; generic S2 build profile |
| Raspberry Pi Pico W (RP2040) | Native USB device + Wi-Fi | Local HTTP drivers; no direct Tuya/Matter yet | Shared MCU firmware, Arduino-Pico/TinyUSB profile; unverified on hardware |
| Raspberry Pi Pico 2 W (RP2350) | Native USB device + Wi-Fi | Same Pico drivers | Shared MCU firmware, Arduino-Pico/TinyUSB profile; unverified on hardware |
| Raspberry Pi Zero 2 W | Wi-Fi + Linux USB gadget (device port) | Linux providers, including optional native Matter | Native Linux / Docker |
| Other compact Linux boards with Wi-Fi and an exposed device-mode UDC | Board-dependent | Linux providers | Same Linux hub; verify gadget-mode and power design |
| RP2040/RP2350 third-party boards with supported Wi-Fi | Board-dependent | Shared MCU drivers when the Arduino-Pico core supports its radio and USB | Adapt the FQBN; board-specific testing required |
| Original ESP32, ESP32-C3/C6, Pico/Pico 2 without W | Missing native programmable USB HID or Wi-Fi | Legacy plug-only support where Wi-Fi exists | Not suitable as the complete dongle without extra hardware |

A USB-A/USB-C/micro-USB connector alone is not enough. Use a native USB device port, not a USB-to-UART programming port or host-only port. A small board can connect via a short compatible data cable, and should not mechanically strain the console's connector. The ESP32-S2/S3 support native USB device mode, while the C3/C6 integrated USB Serial/JTAG is fixed-function. See [Espressif USB documentation](https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_overview/usb_overview.html). Pico W and Pico 2 W have USB device and Wi-Fi hardware; other boards need their own driver support. See [Arduino-Pico USB](https://arduino-pico.readthedocs.io/en/latest/usb.html).

## Independent power (required)

```text
Independent certified 5 V power supply
                |
   Board-approved reverse-current-protected power input
                |
           p5plug hub  <---- Wi-Fi ---->  Smart plugs / browser
                |
       Native USB device (data, VBUS detection, ground)
                |
              PS5
```

The diagram is a functional topology, **not an electrical wiring schematic**. The hub must remain powered when the PS5 enters rest mode, is shut down, or is disconnected from mains power. Do not rely on console USB VBUS and do not use an unspecified Y cable that connects two 5 V power sources.

- **Pico W / Pico 2 W:** the official board power path uses a diode from USB VBUS to VSYS. Follow the board datasheet's second-power-source circuit with reverse-current protection at VSYS; do not connect an external 5 V supply to the USB VBUS pin. See the power chapter in the [Pico W datasheet](https://datasheets.raspberrypi.com/picow/pico-w-datasheet.pdf) and [Pico 2 W datasheet](https://pip-assets.raspberrypi.com/categories/1088-raspberry-pi-pico-2-w/documents/RP-008304-DS-4-pico-2-w-datasheet.pdf). Choose a suitable regulated supply and board-specific rated components.
- **ESP32-S2/S3 mini boards:** use the board's documented external power input and a power-path design that prevents current flowing into the console USB VBUS. Not all mini development boards isolate their 5 V pins from USB. Verify the actual schematic before connecting two supplies. [Espressif self-powered USB guidance](https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/api-reference/peripherals/usb_device.html) also requires suitable VBUS detection.
- **Pi Zero 2 W / compatible Linux:** use an independent supply at the supported power input and an appropriately engineered USB gadget power path with reverse-current blocking and VBUS detection. A separate PWR IN connector by itself is not evidence that the data connector cannot backfeed the PS5. Do not use USB host-to-host cables or improvised dual-power wiring.
- **MCU firmware:** PANDA_USB_VBUS_SENSE_PIN accepts a board-specific safe 3.3 V logic output from a VBUS detector. A high level gates keyboard enumeration/input; a low level detaches the USB device and leaves network services running. Never connect 5 V VBUS directly to a GPIO. Set the actual sense GPIO before independent-power deployment. The default -1 is for preliminary bench testing with USB enumeration only; it is not a self-powered USB-compliant design. Poll-based detection is prototype behavior and does not guarantee USB timing under blocking I/O. For production, use the board/driver's hardware-compliant VBUS detection and verify electrical/timing behavior.
- Do not use the untested firmware/power combination as unattended recovery hardware until qualified. Test the PS5 USB cable disconnected, rest mode and shut down; the hub must stay powered and accessible, must not put power into the console's disconnected VBUS, and must correctly re-enumerate on return. A USB keyboard cannot power on a completely unpowered console. Rest-mode USB behavior depends on [console power settings](https://www.playstation.com/en-gb/support/hardware/power-saving/).

## Local USB keyboard (no Remote Play)

This interface sends a physical keyboard report over USB, independently of the PS5's network services. It cannot guarantee that a frozen kernel accepts input. Test the actual recovery screen and key on your firmware; no particular key is assumed by default. A keyboard cannot recover every crash. The API does not automatically infer a crash from lost ping, repeatedly send keys, or cut power.

### Pi Zero 2 W / compatible Linux

Use Raspberry Pi OS Lite 64-bit. On a Pi Zero 2 W, enable `dtoverlay=dwc2,dr_mode=peripheral` in the board's boot config (`/boot/firmware/config.txt` on current Raspberry Pi OS, or `/boot/config.txt` on older versions), then reboot. Ensure the USB data connector is in peripheral mode, follow the independent-power requirements above, and use an appropriate USB gadget power path.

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

To add the local Matter controller without Bluetooth or Reactor (use an existing commissioning path where supported), configure [Matter](matter.md) and use:

```bash
docker compose -f compose.local.yaml -f compose.hid.yaml \
  -f compose.matter.yaml up -d --build
```

Set `P5_MATTER_URL=ws://127.0.0.1:5580/ws` when adding the Matter controller. If using the original Reactor instead, replace `compose.local.yaml` with `compose.reactor.yaml` and complete the upstream pairing/setup. All overlays require a native Linux host with physical device access, not Docker Desktop or a remote cloud server.

### ESP32-S3/S2 firmware

USB HID is enabled by default. Change any old PANDA_ENABLE_USB_HID 0 override to 1. Select **USB-OTG (TinyUSB)** and disable USB CDC on boot when building as a dedicated keyboard; program via a separate UART/debug connector. The S3 Arduino CLI FQBN for a generic board is usually `esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default`; verify the board-specific options with `arduino-cli board details --fqbn esp32:esp32:esp32s3` and select the TinyUSB mode if the option names differ.

Set `PANDA_RECOVERY_KEY` only after verifying the console's recovery behavior. The firmware runs local keyboard operations even if no Reactor gateway exists. Its network server and direct Wi-Fi plug providers remain available after each bounded macro. This firmware has not yet been compiled or exercised on actual hardware. Bluetooth is not required. Native Matter on the microcontroller is still a separate implementation task.

### Pico W / Pico 2 W firmware

Use the [README build instructions](../README.md#3-mcu-firmware--esp32-s2s3-pico-w--pico-2-w) and firmware/build.sh picow or firmware/build.sh pico2w. Both use the same local hub, authenticated API, HTML/CSS/JS, and key macro parser as ESP32. The Arduino-Pico core uses the TinyUSB device stack, an IPv4-only Wi-Fi stack without Bluetooth, and LittleFS with a 256 KB partition. Set the independent-power VBUS sense GPIO for your hardware and initialize the LittleFS partition only if it is blank. Pico firmware supports the Wi-Fi HTTP plug providers; direct Tuya, Matter and Google Home account import need separate implementations or optional bridges/companion functionality. Build and actual PS5 USB/plug tests are still required.

## Common keyboard API

Authenticated `GET /api/console` contains a `hid` capability object with enabled/available, last report state, and optional recovery key. MCU builds also report whether a VBUS monitor is configured, and the sensed state when it is configured. USB gadget availability on Linux means the local device node is writable; it does not prove that the console has enumerated the device.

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
4. With the PS5 USB cable disconnected or VBUS removed, confirm the independently powered Wi-Fi hub and plugs remain operational; verify safe electrical isolation and correct USB re-enumeration after power returns. Bluetooth is optional and not a baseline validation dependency.
5. For unattended operation, test a reboot, Wi-Fi loss, cable removal and power loss. Require explicit evidence before enabling any automatic recovery.
