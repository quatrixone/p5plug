"""Experimental, opt-in Bluetooth Classic wake service for a dedicated Linux adapter.

Inspired by the HCI paging approach documented by PS Reactor's bt-waker
(MIT) and AuRoN89/ps5-bt-wake (CC BY 4.0). No upstream code is copied.
Only the locally configured, user-owned console can be targeted.
"""
import hmac
import json
import os
import re
import signal
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

MAC = re.compile(r"(?:[0-9A-F]{2}:){5}[0-9A-F]{2}")

class WakeError(Exception):
    pass

def mac(value):
    value = value.upper()
    if not MAC.fullmatch(value) or value in {"00:00:00:00:00:00", "FF:FF:FF:FF:FF:FF"}:
        raise ValueError("Invalid Bluetooth address.")
    return value

class BlueZ:
    def __init__(self, adapter):
        if not re.fullmatch(r"hci[0-9]{1,3}", adapter):
            raise ValueError("Specify a dedicated hci adapter.")
        self.adapter = adapter

    def command(self, *args):
        try:
            result = subprocess.run(args, input="", capture_output=True, text=True,
                                    timeout=5, env={"PATH":"/usr/sbin:/usr/bin:/sbin:/bin", "LC_ALL":"C"})
            if result.returncode or re.search(r"\b(failed|invalid|not supported|error)\b", result.stdout, re.I):
                raise WakeError("Bluetooth command failed.")
            return result.stdout
        except (OSError, subprocess.SubprocessError):
            raise WakeError("Bluetooth tool unavailable or timed out.") from None

    def mgmt(self, *args):
        return self.command("btmgmt", "-i", self.adapter[3:], *args)

    def info(self):
        out = self.mgmt("info")
        addr = re.search(r"\baddr\s+([0-9A-Fa-f:]{17})\b", out)
        supported = re.search(r"supported settings:\s*([^\n]+)", out)
        current = re.search(r"current settings:\s*([^\n]+)", out)
        if not (addr and supported and current):
            raise WakeError("Cannot read adapter settings.")
        return mac(addr[1]), "powered" in current[1].split(), "br/edr" in supported[1].split()

    def power(self, on):
        self.mgmt("power", "on" if on else "off")
        if self.info()[1] != on:
            raise WakeError("Adapter did not change power state.")

    def address(self, addr):
        self.mgmt("public-addr", addr)

    def page(self, addr):
        # Bluetooth HCI Create Connection (BR/EDR), one directed page only.
        params = addr.split(":")[::-1] + ["18","CC","01","00","00","00","01"]
        out = self.command("hcitool", "-i", self.adapter, "cmd", "0x01", "0x0005", *params)
        event = re.search(r"0x0[fF]\s+plen\s+4\s+([0-9A-Fa-f]{2})\s+[0-9A-Fa-f]{2}\s+05\s+04", out)
        if not event or event[1] != "00":
            raise WakeError("HCI page was not accepted.")
        # Give the adapter time to page. We do not authenticate or send HID data.
        time.sleep(4)

class NativeWaker:
    def __init__(self, adapter, original, controller, console):
        self.adapter = adapter
        self.original, self.controller, self.console = map(mac, (original, controller, console))
        if len({self.original,self.controller,self.console}) != 3:
            raise ValueError("The adapter, paired controller and console addresses must differ.")
        self.lock = threading.Lock()
        self.state = "ready"
        self.worker = None

    def start(self):
        with self.lock:
            if self.state in {"working", "restore_failed"}:
                return False
            self.state = "working"
            self.worker = threading.Thread(target=self.wake)
            self.worker.start()
            return True

    def wake(self):
        changed = False
        state = "error"
        try:
            original, was_powered, classic = self.adapter.info()
            if original != self.original or not classic:
                return
            changed = True
            self.adapter.power(False)
            self.adapter.address(self.controller)
            self.adapter.power(True)
            if self.adapter.info()[0] != self.controller:
                raise WakeError("Adapter does not support a changed public address.")
            self.adapter.page(self.console)
            state = "page_sent"
        except (WakeError, ValueError):
            pass
        finally:
            if changed:
                try:
                    self.adapter.power(False)
                    if self.adapter.info()[0] != self.original:
                        self.adapter.address(self.original)
                    self.adapter.power(True)
                    if self.adapter.info()[0] != self.original:
                        raise WakeError("Original adapter address could not be restored.")
                    if not was_powered:
                        self.adapter.power(False)
                except (WakeError, ValueError):
                    state = "restore_failed"
            with self.lock:
                self.state = state

    def status(self):
        with self.lock:
            return {"state": self.state, "console_confirmed": False}

class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, status, result):
        body = json.dumps(result).encode()
        self.send_response(status)
        self.send_header("Content-Type","application/json")
        self.send_header("Content-Length",str(len(body)))
        self.send_header("Cache-Control","no-store")
        self.end_headers()
        self.wfile.write(body)

    def api(self):
        if not hmac.compare_digest(self.headers.get("Authorization","").encode(), self.server.token):
            return self.reply(401,{"error":"Unauthorized"})
        if self.command=="GET" and self.path=="/status":
            return self.reply(200,self.server.waker.status())
        if self.command=="POST" and self.path=="/wake":
            if self.headers.get("Content-Length","0")!="0" or self.headers.get("Transfer-Encoding"):
                return self.reply(400,{"error":"Expected empty request"})
            accepted=self.server.waker.start()
            return self.reply(202 if accepted else 409,{"accepted":accepted})
        self.reply(404,{"error":"Unknown endpoint"})
    do_GET=do_POST=api

def main():
    token=os.environ["P5_BT_TOKEN"].encode()
    if len(token)<24 or any(b<33 or b>126 for b in token):
        raise SystemExit("Set a strong private P5_BT_TOKEN.")
    server=ThreadingHTTPServer(("127.0.0.1",8092),Handler)
    server.token=b"Bearer "+token
    server.waker=NativeWaker(BlueZ(os.environ["P5_BT_ADAPTER"]),os.environ["P5_BT_ADAPTER_MAC"],
                             os.environ["P5_BT_CONTROLLER_MAC"],os.environ["P5_BT_CONSOLE_MAC"])
    def stop(*_):
        threading.Thread(target=server.shutdown,daemon=True).start()
    signal.signal(signal.SIGTERM,stop)
    signal.signal(signal.SIGINT,stop)
    try:
        server.serve_forever()
    finally:
        server.server_close()
        if server.waker.worker:
            server.waker.worker.join()

if __name__=="__main__":
    main()
