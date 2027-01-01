# Local PS5 control on Linux

The hub serves a single PS5 profile. The optional p5pad process uses libchiaki v1.10.0 for registration and controller feedback. Its audio and video processing is disabled. The console can still send network traffic during a session. The helper is adapted from [P5 Manager's p5rp](https://github.com/quatrixone/p5-manager/tree/main/rpnative) and is distributed separately under [AGPLv3](../remoteplay/LICENSE).

Build on Debian or Raspberry Pi OS from the repository root:

```sh
sudo apt install git cmake ninja-build gcc g++ pkg-config libjson-c-dev libminiupnpc-dev libevent-dev libssl-dev python3-protobuf protobuf-compiler
cmake -S remoteplay -B remoteplay/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build remoteplay/build --target p5pad -j2
```

The hub detects the executable automatically. The standard Docker image and MCU firmware do not include it. Linux payload delivery works independently of the helper.

1. Save the PS5's local IPv4 address. Changing it clears the local pairing.
2. On PS5, enable Remote Play under Settings → System → Remote Play. Open Pair Device and enter the eight digits and the account's numeric PSN ID or eight-byte Base64 ID in p5plug. The hub stores keys in `ps5.json` in its data directory with mode 0600. It does not store the PIN.
3. For wake from rest mode, enable Stay Connected to the Internet and Enable Turning On PS5 from Network. Wake sends a unicast UDP request to port 9302. Wait for the console to start before connecting the controller. Disconnect when finished.
4. To send a payload, select a trusted ELF or BIN file of up to 16 MiB. The PS5 must already have a compatible loader listening on TCP 9021. The displayed byte count confirms transmission only.

The authenticated API exposes GET /api/ps5 for profile status, POST /api/ps5 for JSON actions `save` (ip), `pair` (account, pin), `wake`, `connect`, `tap` (button) and `stop`, and POST /api/ps5/payload for a raw application/octet-stream body. POST requests require X-Panda-Request: 1.

Real console pairing, controller operation and payload execution require hardware verification.
