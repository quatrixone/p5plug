"""Standalone USB boot-keyboard runtime. No Remote Play session is required."""
import os
import re
import select
import stat
import threading
import time

# USB HID Usage IDs (Keyboard/Keypad page).
KEYS = {"enter": 0x28, "escape": 0x29, "space": 0x2C, "tab": 0x2B,
        "backspace": 0x2A, "right": 0x4F, "left": 0x50, "down": 0x51, "up": 0x52,
        **{f"f{i}": 0x39 + i for i in range(1, 13)}}

class HidError(Exception):
    def __init__(self, message, status=503):
        super().__init__(message)
        self.status = status

def validate_steps(steps):
    """Validate the entire bounded macro before sending any report."""
    if not isinstance(steps, list) or not 1 <= len(steps) <= 16:
        raise HidError("Expected 1–16 keyboard macro steps.", 400)
    result = []
    total = 0
    for step in steps:
        if not isinstance(step, dict):
            raise HidError("Invalid keyboard macro step.", 400)
        if set(step) == {"wait_ms"}:
            n = step["wait_ms"]
            if type(n) is not int or not 1 <= n <= 2000:
                raise HidError("Invalid wait duration (1–2000 ms).", 400)
            result.append((0, n))
        elif set(step) in ({"key"}, {"key", "hold_ms"}):
            key, n = step["key"], step.get("hold_ms", 100)
            if not isinstance(key, str) or key not in KEYS or type(n) is not int or not 50 <= n <= 500:
                raise HidError("Invalid key or hold duration (50–500 ms).", 400)
            result.append((KEYS[key], n))
        else:
            raise HidError("Unknown keyboard macro step.", 400)
        total += n
    if total > 5000 or not any(k for k, _ in result):
        raise HidError("Macro needs a key and must take no more than 5 seconds.", 400)
    return result

class HidKeyboard:
    def __init__(self, device="", recovery_key=""):
        if device and not re.fullmatch(r"/dev/hidg[0-9]{1,2}", device):
            raise ValueError("P5_HID_DEVICE must identify a Linux USB HID gadget.")
        if recovery_key and recovery_key not in KEYS:
            raise ValueError("Unknown P5_RECOVERY_KEY.")
        self.device = device
        self.recovery_key = recovery_key
        self.lock = threading.Lock()
        self.last = "idle"

    @property
    def enabled(self):
        return bool(self.device)

    def status(self):
        try:
            available = self.enabled and stat.S_ISCHR(os.stat(self.device).st_mode) and os.access(self.device, os.W_OK)
        except OSError:
            available = False
        return {"enabled": self.enabled, "available": available, "recovery_key": self.recovery_key or None,
                "busy": self.lock.locked(), "last": self.last}

    @staticmethod
    def send(fd, key):
        data = bytes([0, 0, key, 0, 0, 0, 0, 0])
        if not select.select([], [fd], [], 0.8)[1] or os.write(fd, data) != len(data):
            raise OSError("HID report not accepted.")

    def run(self, steps):
        plan = validate_steps(steps)
        if not self.enabled:
            raise HidError("USB HID keyboard is not configured.")
        if not self.lock.acquire(blocking=False):
            raise HidError("Keyboard macro is busy.", 409)
        fd = None
        try:
            fd = os.open(self.device, os.O_WRONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
            if not stat.S_ISCHR(os.fstat(fd).st_mode):
                raise OSError("Not a HID character device.")
            self.send(fd, 0)
            for key, ms in plan:
                if key:
                    self.send(fd, key)
                try:
                    time.sleep(ms / 1000)
                finally:
                    if key:
                        self.send(fd, 0)
            self.last = "reports_sent"
            return {"accepted": True, "reports_sent": True, "console_confirmed": False}
        except OSError:
            self.last = "error"
            if fd is not None:
                try:
                    self.send(fd, 0)
                except OSError:
                    pass
            raise HidError("USB HID report failed; check the gadget and console connection.", 502) from None
        finally:
            if fd is not None:
                os.close(fd)
            self.lock.release()

    def recover(self):
        if not self.recovery_key:
            raise HidError("Set the actual recovery key in P5_RECOVERY_KEY first.")
        return self.run([{"key": self.recovery_key}])
