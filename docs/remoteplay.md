# Local PS5 control on Linux

The hub serves a single PS5 profile. The optional p5pad process uses libchiaki v1.10.0 for registration and controller feedback. Its audio and video processing is disabled. The console can still send network traffic during a session. The helper is adapted from [P5 Manager's p5rp](https://github.com/quatrixone/p5-manager/tree/main/rpnative) and is distributed separately under [AGPLv3](../remoteplay/LICENSE).

Build on Debian or Raspberry Pi OS from the repository root:

```sh
sudo apt install git cmake ninja-build gcc g++ pkg-config libjson-c-dev libminiupnpc-dev libevent-dev libssl-dev python3-protobuf protobuf-compiler
cmake -S remoteplay -B remoteplay/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build remoteplay/build --target p5pad -j2
```

The hub detects the executable automatically. The standard Docker image and MCU firmware do not include it. Linux payload delivery works independently of the helper.

## Pairing

For automatic pairing, install the trusted helper files from your local P5 Manager checkout in the hub's `remoteplay/` directory. The hub uses the existing loader on TCP 9021. The files are separate from the p5plug source.

```sh
cp ../ps5webpayload/p5managerclient/rp-get-pin/rp-get-pin.elf remoteplay/
cp ../ps5webpayload/p5managerclient/offact/offact.elf remoteplay/
```

- [rp-get-pin](https://github.com/idlesauce/ps5-remoteplay-get-pin) generates the PIN and reads the foreground user's account ID. The hub keeps the PIN in memory for up to 110 seconds. Automatic pairing prefers a nonzero console account ID. If the console returns eight zero bytes, the hub uses the linked account ID. If the console rejects that registration, use the offline activation option.
- [offact](https://github.com/quatrixone/p5-manager/tree/main/p5managerclient/offact) is an optional GPLv3+ activation helper. Offline activation can change the foreground user's account settings. For an empty account slot, enter a valid PSN ID and enable the PS5 FTP service on TCP 2120. An existing console ID takes priority.
- Link an account before manual pairing. Choose **Open Sony login**, sign in on Sony's page and paste the complete redirect URL, or choose **Zadať PSN ID ručne** and supply the decimal or Base64 ID. Press **Prepojiť účet** to save the selected identity without a PIN. The hub uses the linked account ID for manual pairing and offline activation. It stores only the linked ID, never the redirect URL or access token. Unlinking leaves existing pairing intact. Configure the OAuth client with `P5_SONY_CLIENT_ID` and `P5_SONY_CLIENT_SECRET` in the private service environment. The authenticated API provides GET `/api/ps5/sony/login-url` and POST `/api/ps5` actions `sony_link` (redirect_url) and `sony_unlink`. Manual account actions are `manual_link` (account) and `manual_unlink`.

1. Save the PS5's local IPv4 address. Changing it clears the local pairing.
2. On PS5, enable Remote Play under Settings → System → Remote Play. Open Pair Device and enter the eight digits in p5plug after linking the account. The hub stores keys in `ps5.json` in its data directory with mode 0600. It does not store the PIN.
3. For wake from rest mode, enable Stay Connected to the Internet and Enable Turning On PS5 from Network. Wake sends a unicast UDP request to port 9302. Wait for the console to start before connecting the controller. Disconnect when finished.
4. To send a payload, select a trusted ELF or BIN file of up to 16 MiB. The PS5 must already have a compatible loader listening on TCP 9021. The displayed byte count confirms transmission only.

The pairing actions are `auto_pair`, `activate_pair`, `activate`, `get_pin`, `pair_pin` and `forget`. The hub never returns the PIN or registration keys.

The authenticated API exposes GET /api/ps5 for profile status, POST /api/ps5 for JSON actions `save` (ip), `pair` (account, pin), `wake`, `connect`, `tap` (button) and `stop`, and POST /api/ps5/payload for a raw application/octet-stream body. POST requests require X-Panda-Request: 1.

Real console pairing, controller operation and payload execution require hardware verification.
