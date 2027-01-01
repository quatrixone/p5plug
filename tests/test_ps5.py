import io
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from app.ps5 import PS5


class PS5Tests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / "ps5.json"
        self.ps5 = PS5(self.path)
        self.ps5.action({"action": "save", "ip": "10.0.0.127"})

    @patch("app.ps5.os.access", return_value=True)
    @patch("app.ps5.subprocess.run")
    def test_pairing_is_private_and_bound_to_ip(self, run, access):
        run.return_value.returncode = 0
        run.return_value.stdout = json.dumps({
            "ok": True, "regist_key": b"12345678".hex(), "rp_key": "ab" * 16
        }).encode()
        status = self.ps5.action({"action": "pair", "account": "42", "pin": "01234567"})
        self.assertTrue(status["paired"])
        self.assertNotIn("key", status)
        self.assertNotIn("01234567", self.path.read_text())
        self.assertEqual(self.path.stat().st_mode & 0o777, 0o600)
        self.assertTrue(PS5(self.path).status()["paired"])
        self.assertFalse(self.ps5.action({"action": "save", "ip": "10.0.0.128"})["paired"])

    @patch("app.ps5.socket.create_connection")
    def test_payload_requires_complete_data(self, connect):
        with self.assertRaises(ValueError):
            self.ps5.payload(io.BytesIO(b"abc"), 4)
        connect.assert_not_called()
        self.assertEqual(self.ps5.payload(io.BytesIO(b"abc"), 3), {"bytes_sent": 3})
        connect.assert_called_once_with(("10.0.0.127", 9021), timeout=12)
        connect.return_value.__enter__.return_value.sendall.assert_called_once_with(b"abc")
