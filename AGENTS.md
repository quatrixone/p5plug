# Agent instructions

## Language

- Write all repository documentation, source comments, docstrings, development notes, tests, commit messages, issue descriptions, and pull request titles/descriptions in English.
- Use English for agent-generated project status reports and handoffs inside the repository.
- Keep existing localized user-interface text and translations consistent with their locale. Do not change the user's preferred interface language without a request.
- Do not translate API keys, configuration variable names, commands, protocol identifiers, or upstream third-party names and license text.

## Project architecture

- The primary target is a compact independently powered Wi-Fi + USB HID PlayStation recovery and smart-plug hub. USB device/peripheral mode, not Bluetooth, is the required console input transport. The hub must remain powered and on Wi-Fi when the console USB port loses power; PS5 USB VBUS is not the hub's primary supply.
- Target native USB-device-capable MCU boards (ESP32-S2/S3, Pico W/Pico 2 W) and Linux boards with a usable UDC (Pi Zero 2 W, other suitable Linux boards). Keep one MCU application with platform adapters rather than separate feature forks. Do not label USB-to-UART or fixed Serial/JTAG-only devices as native HID targets.
- Require a board-approved reverse-current-protected power path and appropriate USB VBUS detection on externally powered hardware. Never instruct users to connect two power outputs, inject 5 V into a GPIO, or backfeed the console. Test hot-plug, power loss, USB re-enumeration and Wi-Fi persistence before claiming support.
- Preserve operation without mandatory Bluetooth, phone, gateway, cloud or Remote Play. Bluetooth and Remote Play are optional, not default dependencies.
- Keep the original PS Reactor Core as an optional full-feature Linux engine. Implement local keyboard-first recovery independently; never present HID key macros as full upstream plugin/Remote Play compatibility.
- Separate USB HID, Bluetooth Classic console wake, BLE commissioning and Android companion capabilities. Report actual hardware support and never assume Bluetooth Classic is available on an ESP32-S3.
- Do not infer a kernel crash solely from network loss. Manual recovery keys require explicit operator action, and sent reports never prove recovery. Preserve keyboard key-release behavior and bounded, validated macro durations.
- Keep smart plug providers modular and optional.
- Preserve the lightweight Linux/ARM64/AMD64 server, shared ESP32/RP2040/RP2350 MCU firmware, shared web frontend, and Docker deployment.
- Keep native Matter control independent of Home Assistant and Homey. Store the controller's fabric privately and expose only a restricted authenticated p5plug API. Never expose its unauthenticated WebSocket endpoint on the LAN.
- Use documented official interfaces for Google Home. Do not claim Google Home account import is supported until the actual integration is implemented and tested. Matter Multi-Admin is not account import.
- Do not copy upstream Reactor source into this repository unnecessarily. Preserve its license and source attribution.
- Keep existing API routes backward-compatible where possible. Validate inputs and never expose passwords, tokens, pairing secrets or fabric credentials in API responses or logs.
- Do not automatically cut power to a running console or a console in rest mode. Report confirmed device state rather than treating an accepted command as success.

## Validation

- Run `python3 -m unittest discover -s tests -v` and `node --check web/app.js` after relevant changes.
- Regenerate `firmware/PlugHub/web_assets.h` with `python3 tools/embed_web.py` after any frontend change.
- Check shell scripts with `bash -n` and validate Compose files after deployment changes.
- Compile every declared MCU target in the firmware build matrix when tools are available. Document unverified hardware, firmware, Docker and integration tests explicitly. Never claim real-device or end-to-end testing if only mocks were exercised.
- Keep README and integration documentation synchronized with the implementation.
- Never commit actual credentials, private pairing codes, local data, generated caches or build outputs.
