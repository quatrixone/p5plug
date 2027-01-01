# Agent instructions

## Language

- Write all repository documentation, source comments, docstrings, development notes, tests, commit messages, issue descriptions, and pull request titles/descriptions in English.
- Use English for agent-generated project status reports and handoffs inside the repository.
- Keep existing localized user-interface text and translations consistent with their locale. Do not change the user's preferred interface language without a request.
- Do not translate API keys, configuration variable names, commands, protocol identifiers, or upstream third-party names and license text.

## Project architecture

- The primary target is standalone local PlayStation recovery and smart plug control on Wi-Fi/LAN, Bluetooth, USB device-capable hardware. Preserve operation without a mandatory phone, gateway or Remote Play session.
- Keep the original PS Reactor Core as an optional full-feature Linux engine. Implement local keyboard-first recovery independently; never present HID key macros as full upstream plugin/Remote Play compatibility.
- Separate USB HID, Bluetooth Classic console wake, BLE commissioning and Android companion capabilities. Report actual hardware support and never assume Bluetooth Classic is available on an ESP32-S3.
- Do not infer a kernel crash solely from network loss. Manual recovery keys require explicit operator action, and sent reports never prove recovery. Preserve keyboard key-release behavior and bounded, validated macro durations.
- Keep smart plug providers modular and optional.
- Preserve the lightweight Linux/ARM64/AMD64 server, standalone ESP32 firmware, shared web frontend, and Docker deployment.
- Keep native Matter control independent of Home Assistant and Homey. Store the controller's fabric privately and expose only a restricted authenticated p5plug API. Never expose its unauthenticated WebSocket endpoint on the LAN.
- Use documented official interfaces for Google Home. Do not claim Google Home account import is supported until the actual integration is implemented and tested. Matter Multi-Admin is not account import.
- Do not copy upstream Reactor source into this repository unnecessarily. Preserve its license and source attribution.
- Keep existing API routes backward-compatible where possible. Validate inputs and never expose passwords, tokens, pairing secrets or fabric credentials in API responses or logs.
- Do not automatically cut power to a running console or a console in rest mode. Report confirmed device state rather than treating an accepted command as success.

## Validation

- Run `python3 -m unittest discover -s tests -v` and `node --check web/app.js` after relevant changes.
- Regenerate `firmware/PlugHub/web_assets.h` with `python3 tools/embed_web.py` after any frontend change.
- Check shell scripts with `bash -n` and validate Compose files after deployment changes.
- Document unverified hardware, firmware, Docker and integration tests explicitly. Never claim real-device or end-to-end testing if only mocks were exercised.
- Keep README and integration documentation synchronized with the implementation.
- Never commit actual credentials, private pairing codes, local data, generated caches or build outputs.
