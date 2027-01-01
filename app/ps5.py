"""Local PS5 profile, Chiaki controller and independent payload delivery."""
import base64
import ftplib
import ipaddress
import io
import json
import os
import re
import select
import socket
import subprocess
import tempfile
import threading
import time
from pathlib import Path

from app import sony
from app.reactor import ReactorError

REMOTE = Path(__file__).resolve().parents[1] / "remoteplay"
HELPER = REMOTE / "build/p5pad"
PIN_ELF = REMOTE / "rp-get-pin.elf"
ACTIVATE_ELF = REMOTE / "offact.elf"
BUTTONS = set("ps cross circle square triangle up down left right options share l1 r1".split())
MAX_PAYLOAD = 16 * 1024 * 1024


class PS5:
    def __init__(self, path):
        self.path = path
        self.lock = threading.Lock()
        self.pad = None
        self.pending = None
        self.profile = json.loads(path.read_text()) if path.exists() else {}

    def status(self):
        return {"ip": self.profile.get("ip", ""), "paired": "key" in self.profile,
                "sony_linked": bool(self.profile.get("sony_id")),
                "manual_linked": bool(self.profile.get("manual_id")),
                "ready": os.access(HELPER, os.X_OK),
                "pin_elf": PIN_ELF.is_file(), "activate_elf": ACTIVATE_ELF.is_file(),
                "pin_ready": bool(self.pending and time.monotonic() < self.pending[0]),
                "connected": self.pad is not None and self.pad.poll() is None}

    def save(self, profile):
        if profile.get("ip") == self.profile.get("ip"):
            for name in ("sony_id", "manual_id"):
                if name in self.profile:
                    profile.setdefault(name, self.profile[name])
        self.pending = None
        with tempfile.NamedTemporaryFile(dir=self.path.parent, delete=False) as f:
            f.write(json.dumps(profile).encode())
        os.replace(f.name, self.path)
        self.profile = profile

    def stop(self):
        if self.pad:
            self.pad.stdin.close()
            try:
                self.pad.wait(timeout=4)
            except subprocess.TimeoutExpired:
                self.pad.kill()
                self.pad.wait()
            self.pad.stdout.close()
            self.pad = None

    @staticmethod
    def account_id(account):
        if not isinstance(account, str) or not re.fullmatch(r"[0-9]{1,20}|[A-Za-z0-9+/]{11}=", account):
            raise ValueError("Enter a decimal or Base64 PSN account ID.")
        if account.isdigit() and int(account) >= 2**64:
            raise ValueError("Invalid PSN account ID.")
        raw = int(account).to_bytes(8, "little") if account.isdigit() else base64.b64decode(account)
        if not any(raw):
            raise ValueError("The PSN account ID cannot be zero.")
        return base64.b64encode(raw).decode("ascii")

    def selected_account(self, data):
        return data.get("account") or self.profile.get("manual_id") or self.profile.get("sony_id")

    def pair(self, data):
        account, pin = self.account_id(self.selected_account(data)), data.get("pin")
        if not isinstance(pin, str) or not re.fullmatch("[0-9]{8}", pin):
            raise ValueError("Enter the eight-digit code from the PS5.")
        ip = self.profile["ip"]
        self.stop()
        for attempt in range(3):
            result = subprocess.run([HELPER, "regist", "--host", ip], timeout=35,
                                    env={"P5RP_PIN": pin, "P5RP_ACCOUNT_ID": account},
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            response = json.loads(result.stdout)
            if not result.returncode and response.get("ok") is True:
                break
            reason = (result.stderr or b"").strip().split(b"\n")[-1]
            if reason == b"search" and attempt < 2:
                time.sleep(1.5 * (attempt + 1))
                continue
            messages = {
                b"search": "PS5 did not answer the pairing request. Check Remote Play and UDP port 9295.",
                b"account": "PS5 rejected the account ID. Check the active user and their PSN ID.",
                b"registration": "PS5 rejected registration. Check the PIN and the active user account.",
                b"busy": "PS5 is already using Remote Play. Disconnect the other client and try again.",
                b"refused": "PS5 rejected registration. Check the account and Remote Play settings.",
            }
            raise ReactorError(messages.get(reason, "Pairing failed. Check the account and PIN."))
        key = bytes.fromhex(response["regist_key"]).decode("ascii")
        morning = response["rp_key"]
        if not re.fullmatch("[a-fA-F0-9]{1,16}", key) or not re.fullmatch("[a-fA-F0-9]{32}", morning):
            raise ReactorError("Invalid PS5 response.")
        self.save({"ip": ip, "key": key, "morning": morning})

    def pairing_elf(self, file):
        if not file.is_file():
            raise ReactorError(f"The hub is missing {file.name}.", 503)
        try:
            with socket.create_connection((self.profile["ip"], 9021), timeout=5) as sock:
                sock.sendall(file.read_bytes())
                sock.shutdown(socket.SHUT_WR)
                deadline = time.monotonic() + 45
                output = bytearray()
                while len(output) < 65536 and time.monotonic() < deadline:
                    sock.settimeout(max(0.1, deadline - time.monotonic()))
                    chunk = sock.recv(4096)
                    if not chunk:
                        break
                    output.extend(chunk)
                    account = re.search(rb"(?m)^Account ID:[ \t]*([A-Za-z0-9+/]{11}=)[ \t]*\r?\n", output)
                    if file == PIN_ELF:
                        pin = re.search(rb"(?m)^Pin code:[ \t]*([0-9]{4})[ \t]*([0-9]{4})[ \t]*\r?\n", output)
                        if pin and account:
                            return {"account": account[1].decode(), "pin": (pin[1]+pin[2]).decode()}
                    elif b"Activated: failed" in output:
                        break
                    elif account and re.search(rb"(?m)^Activated: (yes|already)\r?\n", output):
                        return {"account": account[1].decode()}
        except OSError:
            raise ReactorError("PS5 did not respond on port 9021. Check that the console is on and the ELF loader is running.") from None
        raise ReactorError("PS5 returned invalid data. Check the active user and Remote Play.")

    def activate(self, account):
        if not account:
            self.pairing_elf(ACTIVATE_ELF)
            return
        account = self.account_id(account)
        if not ACTIVATE_ELF.is_file():
            raise ReactorError("The hub is missing offact.elf.", 503)
        path = "/data/.p5manager-offact"
        try:
            with ftplib.FTP() as ftp:
                ftp.connect(self.profile["ip"], 2120, timeout=8)
                ftp.login()
                try:
                    ftp.storbinary("STOR " + path, io.BytesIO((account + "\n").encode()))
                    self.pairing_elf(ACTIVATE_ELF)
                finally:
                    try:
                        ftp.delete(path)
                    except ftplib.error_perm as error:
                        if not str(error).startswith("550"):
                            raise
        except ftplib.all_errors:
            raise ReactorError("Could not send the account ID via FTP on port 2120.") from None

    def pairing_action(self, data):
        if self.status()["connected"]:
            raise ReactorError("Disconnect the controller before pairing.", 409)
        action = data["action"]
        if action == "forget":
            self.save({"ip": self.profile["ip"]})
            return
        if action == "pair":
            self.pair(data)
            return
        if action == "pair_pin":
            if not self.status()["pin_ready"]:
                raise ReactorError("The code expired. Get a new PIN.", 409)
            self.pair(self.pending[1])
            return
        self.pending = None
        if action in ("activate", "activate_pair"):
            if action == "activate_pair" and not PIN_ELF.is_file():
                raise ReactorError("The hub is missing rp-get-pin.elf.", 503)
            self.activate(self.selected_account(data))
            if action == "activate":
                return
        pair = self.pairing_elf(PIN_ELF)
        # A local user without an account ID can still return a valid PIN.
        if pair["account"] == "AAAAAAAAAAA=":
            linked = self.selected_account(data)
            if not linked:
                raise ReactorError("The PS5 has no account ID. Link a PSN account and select Not activated / Offline.", 409)
            pair["account"] = self.account_id(linked)
        else:
            self.account_id(pair["account"])
        self.pending = (time.monotonic() + 110, pair)
        if action != "get_pin":
            time.sleep(1)
            self.pair(pair)

    def wake(self):
        credential = int(self.profile["key"], 16)
        message = ("WAKEUP * HTTP/1.1\nclient-type:vr\nauth-type:R\nmodel:w\napp-type:r\n"
                   f"user-credential:{credential}\ndevice-discovery-protocol-version:00030010\n")
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.sendto(message.encode(), (self.profile["ip"], 9302))

    def expect(self, value, timeout):
        if not select.select([self.pad.stdout], [], [], timeout)[0] or self.pad.stdout.readline() != value:
            self.stop()
            raise ReactorError("Remote Play disconnected or the PS5 did not respond.")

    def action(self, data):
        action = data.get("action")
        if action == "save":
            ip = ipaddress.IPv4Address(str(data.get("ip", "")))
            if not any(ip in ipaddress.IPv4Network(net) for net in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")):
                raise ValueError("Enter a local IPv4 address for the PS5.")
            if str(ip) != self.profile.get("ip"):
                self.stop()
                self.save({"ip": str(ip)})
        elif action in ("sony_link", "sony_unlink", "manual_link", "manual_unlink"):
            if not self.profile.get("ip"):
                raise ReactorError("Save the PS5 IP address first.", 409)
            profile = self.profile.copy()
            if action == "sony_link":
                profile["sony_id"] = self.account_id(sony.exchange(data.get("redirect_url")))
                profile["manual_id"] = None
            elif action == "manual_link":
                profile["manual_id"] = self.account_id(data.get("account"))
                profile["sony_id"] = None
            else:
                profile["sony_id" if action == "sony_unlink" else "manual_id"] = None
            self.save(profile)
        elif action == "stop":
            self.stop()
        elif action not in ("pair", "wake", "connect", "tap", "auto_pair", "activate_pair",
                            "activate", "get_pin", "pair_pin", "forget"):
            raise ValueError("Unknown PS5 action.")
        elif not self.profile:
            raise ReactorError("Save the PS5 IP address first.", 409)
        elif not self.status()["ready"]:
            raise ReactorError("The Chiaki client is unavailable.", 503)
        elif action in ("pair", "auto_pair", "activate_pair", "activate", "get_pin", "pair_pin", "forget"):
            self.pairing_action(data)
        elif "key" not in self.profile:
            raise ReactorError("Pair the PS5 first.", 409)
        elif action == "wake":
            self.wake()
        elif action == "connect":
            if not self.status()["connected"]:
                self.stop()
                self.pad = subprocess.Popen([HELPER, "--host", self.profile["ip"]],
                    env={"P5RP_REGIST_KEY": self.profile["key"], "P5RP_MORNING": self.profile["morning"]},
                    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
                self.expect(b"ready\n", 30)
        else:
            button = data.get("button")
            if not isinstance(button, str) or button not in BUTTONS:
                raise ValueError("Invalid button.")
            if not self.status()["connected"]:
                raise ReactorError("Connect the controller first.", 409)
            self.pad.stdin.write((button + "\n").encode())
            self.pad.stdin.flush()
            self.expect(b"sent\n", 3)
        return self.status()

    def payload(self, stream, size):
        if not self.profile:
            raise ReactorError("Save the PS5 IP address first.", 409)
        if not 0 < size <= MAX_PAYLOAD:
            raise ValueError("The file must be at most 16 MiB.")
        data = stream.read(size)
        if len(data) != size:
            raise ValueError("Incomplete file.")
        with socket.create_connection((self.profile["ip"], 9021), timeout=12) as sock:
            sock.sendall(data)
            sock.shutdown(socket.SHUT_WR)
        return {"bytes_sent": size}

    def request(self, handler, upload):
        if not self.lock.acquire(blocking=False):
            raise ReactorError("Another PS5 operation is in progress.", 409)
        try:
            if upload:
                if handler.headers.get("Content-Type") != "application/octet-stream":
                    raise ValueError("Expected a binary file.")
                handler.connection.settimeout(30)
                return self.payload(handler.rfile, int(handler.headers.get("Content-Length", "0")))
            data = handler.body()
            if not isinstance(data, dict):
                raise ValueError("Expected a JSON object.")
            return self.action(data)
        except (OSError, subprocess.SubprocessError, json.JSONDecodeError, KeyError, UnicodeError):
            if not upload:
                self.stop()
            raise ReactorError("The PS5 or client did not respond. Check the connection and service status.") from None
        finally:
            self.lock.release()
