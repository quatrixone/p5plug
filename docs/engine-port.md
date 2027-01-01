# Engine portability and the keyboard-first profile

p5plug must keep a local recovery engine and local plug control on the hardware hub. Remote Play and Bluetooth are optional, not part of the required crash-keyboard workflow. Independent hub power, Wi-Fi, and a native USB device HID path are the required hardware baseline. The original [PS Reactor Core](https://gitlab.com/psreactor/core) is still supported as a separate optional Linux service for users who want all of its original functions.

## Split by capability

- **Local control:** network health observation, explicit recovery state, configuration, local keyboard macros, local smart plug drivers, and authenticated UI/API (Bluetooth wake is an optional extension). The first bounded manual keyboard runtime is in the Linux app and shared ESP32-S2/S3 / Pico W / Pico 2 W firmware. Automatic recovery, durable macro storage, plugin compatibility, and crash classification are not implemented.
- **Original Reactor compatibility:** preserve the upstream Linux ARM64/AMD64 engine, full plugin processes and Remote Play macros when installed. Its process supervision, Chiaki dependency, screenshot, image matching and OCR use cases are not implemented by HID. A physical keyboard does not reproduce gamepad button commands, screenshots, on-screen text injection, or title matching. Port the engine logic independently rather than claiming that a different input transport is the original full engine.
- **MCU:** port the portable state machine, configuration validation, macro scheduling and plugin permissions; use ESP-IDF tasks/static modules rather than Linux executable plugins. Implement each supported plugin's hardware-independent behavior explicitly. Native USB HID on S3/S2 and Pico W/Pico 2 W, plus Wi-Fi smart plug drivers and board-specific independent power.
- **Android companion (future):** optional official Google Home Home APIs, account authorization, device commissioning where supported, optional screen-assisted features or UI. Do not force the phone to be running for a local recovery key or supported LAN plug. The Android Bluetooth HID device API may work with compatible phone/console combinations, but it does not emulate USB gadget mode and is not equivalent to a wired crash keyboard. Do not claim a headless Google Home account import.
- **Other Linux hardware:** same application and contracts; enable each device backend only when appropriate hardware and privileges exist.

## Acceptance criteria

1. Reboot the hub with the phone absent and no Reactor/Remote Play service: configured local plugs and connected keyboard remain operational.
2. Match Linux and MCU keyboard macro validation and key-release behavior; run test vectors across both targets. Preserve the USB HID path when the console network is unreachable.
3. Add a persisted local macro library, an explicitly configured recovery routine and bounded execution/retry state machine. A network timeout alone is not proof of a kernel crash; require appropriate confirmed conditions and operator-approved actions. Never automatically hard-cut active console power.
4. Profile memory and CPU on the S3 with PSRAM and on the Pi Zero 2 W. For optional upstream feature parity, port or rebuild each upstream plugin and run its actual tests; if screens/Remote Play are required by a plugin, report that dependency clearly.
5. Test independent power, Wi-Fi, USB HID, plug control and USB re-enumeration on physical devices. Native Matter commissioning and Bluetooth Classic wake are optional validation tracks. Provision unsupported features through an optional Android companion only if they cannot run on the hub; make the dependency visible.
6. Publish and preserve source/license notices for any derivative Reactor code (AGPL-3.0-only) and other third-party components. Do not copy upstream credentials, models or binaries without validating the applicable license and release artifacts.

The current ESP32 firmware is not a full Reactor engine port. The local manual keyboard runtime is the first implementation step of the keyboard-first profile, not a claim that all upstream plugins or macros are present.
