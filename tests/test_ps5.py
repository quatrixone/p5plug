import io
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from app.ps5 import PS5
from app import sony
from app.reactor import ReactorError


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

    @patch("app.ps5.time.sleep")
    @patch("app.ps5.os.access", return_value=True)
    @patch("app.ps5.subprocess.run")
    @patch("app.ps5.socket.create_connection")
    def test_auto_pair_uses_console_account_and_keeps_pin_private(self, connect, run, access, sleep):
        elf = self.path.with_suffix(".elf")
        elf.write_bytes(b"test elf")
        sock = connect.return_value.__enter__.return_value
        sock.recv.side_effect = [b"Pin code: 0123 4567\nUser: Demo\nAccount ",
                                 b"ID: AAECAwQFBgc=\n"]
        run.return_value.returncode = 0
        run.return_value.stdout = json.dumps({
            "ok": True, "regist_key": b"12345678".hex(), "rp_key": "ab" * 16
        }).encode()
        with patch("app.ps5.PIN_ELF", elf):
            status = self.ps5.action({"action": "auto_pair"})
        self.assertTrue(status["paired"])
        self.assertEqual(run.call_args.kwargs["env"]["P5RP_PIN"], "01234567")
        self.assertEqual(run.call_args.kwargs["env"]["P5RP_ACCOUNT_ID"], "AAECAwQFBgc=")
        self.assertNotIn("01234567", json.dumps(status))
        self.assertNotIn("AAECAwQFBgc=", self.path.read_text())
        sock.sendall.assert_called_once_with(b"test elf")

    @patch("app.ps5.os.access", return_value=True)
    @patch("app.ps5.socket.create_connection")
    def test_pin_without_account_never_registers(self, connect, access):
        elf = self.path.with_suffix(".elf")
        elf.write_bytes(b"test elf")
        connect.return_value.__enter__.return_value.recv.side_effect = [b"Pin code: 0123 4567\n", b""]
        with patch("app.ps5.PIN_ELF", elf), patch("app.ps5.subprocess.run") as run:
            with self.assertRaises(ReactorError):
                self.ps5.action({"action": "auto_pair"})
            run.assert_not_called()

    @patch("app.sony.credentials", return_value=("client", "secret"))
    @patch("app.sony.urllib.request.build_opener")
    def test_sony_link_keeps_pairing_and_discards_tokens(self, opener, credentials):
        self.ps5.save({"ip": "10.0.0.127", "key": "12345678", "morning": "ab" * 16})
        result = opener.return_value.open.return_value.__enter__.return_value
        result.read.side_effect = [b'{"access_token":"temporary-token"}', b'{"user_id":"42"}']
        status = self.ps5.action({"action": "sony_link", "redirect_url": sony.REDIRECT + "?code=demo"})
        self.assertTrue(status["sony_linked"])
        self.assertTrue(status["paired"])
        self.assertNotIn("temporary-token", self.path.read_text())
        self.assertNotIn("sony_id", status)
        self.assertEqual(self.ps5.profile["sony_id"], self.ps5.account_id("42"))
        self.assertTrue(self.ps5.action({"action": "sony_unlink"})["paired"])
        self.assertFalse(self.ps5.status()["sony_linked"])

    @patch("app.sony.urllib.request.build_opener")
    def test_invalid_sony_redirect_rejected_before_network(self, opener):
        for url in (sony.REDIRECT + ".other?code=demo", sony.REDIRECT + "?code=a&code=b",
                    "https://example.test/redirect?code=demo"):
            with self.assertRaises(ValueError):
                sony.exchange(url)
        opener.assert_not_called()

    @patch("app.ps5.os.access", return_value=True)
    @patch("app.ps5.subprocess.run")
    def test_manual_link_without_pin_and_pair_later(self, run, access):
        status = self.ps5.action({"action": "manual_link", "account": "42"})
        self.assertTrue(status["manual_linked"])
        self.assertFalse(status["sony_linked"])
        self.assertFalse(status["paired"])
        self.assertNotIn("manual_id", status)
        run.assert_not_called()
        restored = PS5(self.path)
        run.return_value.returncode = 0
        run.return_value.stdout = json.dumps({
            "ok": True, "regist_key": b"12345678".hex(), "rp_key": "ab" * 16
        }).encode()
        restored.action({"action": "pair", "pin": "01234567"})
        self.assertEqual(run.call_args.kwargs["env"]["P5RP_ACCOUNT_ID"], self.ps5.account_id("42"))
        self.assertTrue(restored.status()["manual_linked"])
        status = restored.action({"action": "manual_unlink"})
        self.assertTrue(status["paired"])
        self.assertFalse(status["manual_linked"])

    def test_invalid_manual_id_preserves_existing_account(self):
        self.ps5.action({"action": "manual_link", "account": "AAECAwQFBgc="})
        for bad in ("0", "not-an-id", "18446744073709551616"):
            with self.assertRaises(ValueError):
                self.ps5.action({"action": "manual_link", "account": bad})
        self.assertEqual(self.ps5.profile["manual_id"], "AAECAwQFBgc=")
        self.assertFalse(self.ps5.action({"action": "save", "ip": "10.0.0.128"})["manual_linked"])

    @patch("app.ps5.time.sleep")
    @patch("app.ps5.os.access", return_value=True)
    @patch("app.ps5.subprocess.run")
    @patch("app.ps5.PS5.pairing_elf")
    def test_zero_console_id_uses_linked_account(self, elf, run, access, sleep):
        elf.return_value = {"pin": "01234567", "account": "AAAAAAAAAAA="}
        with self.assertRaisesRegex(ReactorError, "Not activated / Offline"):
            self.ps5.action({"action": "auto_pair"})
        run.assert_not_called()
        self.ps5.action({"action": "manual_link", "account": "42"})
        run.return_value.returncode = 0
        run.return_value.stdout = json.dumps({
            "ok": True, "regist_key": b"12345678".hex(), "rp_key": "ab" * 16
        }).encode()
        self.assertTrue(self.ps5.action({"action": "auto_pair"})["paired"])
        self.assertEqual(run.call_args.kwargs["env"]["P5RP_ACCOUNT_ID"], self.ps5.account_id("42"))
        self.assertEqual(run.call_args.kwargs["env"]["P5RP_PIN"], "01234567")
