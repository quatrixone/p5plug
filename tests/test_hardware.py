import os
import unittest
from unittest.mock import patch, call
from app.hid import HidKeyboard, HidError, validate_steps
from app.reactor import ReactorClient, ReactorError
from app.native_waker import NativeWaker, WakeError

class HidTests(unittest.TestCase):
    def test_validate(self):
        self.assertEqual(validate_steps([{"key":"enter"},{"wait_ms":500},{"key":"f12","hold_ms":50}]),[(0x28,100),(0,500),(0x45,50)])
        for steps in ([],[{"key":"nope"}],[{"key":"enter","hold_ms":True}],
                      [{"key":"enter","path":"/dev/input"}],[{"wait_ms":100}],
                      [{"key":"enter"}]+[{"wait_ms":2000}]*3):
            with self.assertRaises(HidError):
                validate_steps(steps)
    def test_unconfigured_and_path_rejected(self):
        self.assertFalse(ReactorClient().status()["hid"]["enabled"])
        with self.assertRaises(ReactorError):
            ReactorClient().action("recovery_key")
        with self.assertRaises(ValueError):
            HidKeyboard("/dev/input/event0","enter")
    def test_local_report_and_release(self):
        keyboard=HidKeyboard("/dev/hidg0","enter")
        with patch("app.hid.os.open",return_value=9), patch("app.hid.os.close") as close, \
             patch("app.hid.os.fstat",return_value=os.stat_result((0o020600,0,0,0,0,0,0,0,0,0))), \
             patch.object(keyboard,"send") as send, patch("app.hid.time.sleep"):
            result=keyboard.recover()
            self.assertEqual(send.call_args_list,[call(9,0),call(9,0x28),call(9,0)])
            self.assertFalse(result["console_confirmed"])
            close.assert_called_once_with(9)
        self.assertFalse(keyboard.lock.locked())
    def test_failure_does_not_confirm(self):
        keyboard=HidKeyboard("/dev/hidg0","enter")
        with patch("app.hid.os.open",side_effect=OSError):
            with self.assertRaises(HidError):
                keyboard.recover()
        self.assertEqual(keyboard.last,"error")
        self.assertFalse(keyboard.lock.locked())
    def test_macro_independent_of_reactor(self):
        client=ReactorClient(hid_device="/dev/hidg0",recovery_key="enter")
        with patch.object(client.hid,"run",return_value={"accepted":True,"console_confirmed":False}) as run:
            self.assertFalse(client.status()["enabled"])
            result=client.action("recovery_key")
            run.assert_called_once_with([{"key":"enter"}])
            self.assertFalse(result["console_confirmed"])

ORIGINAL="11:22:33:44:55:66"
CONTROLLER="AA:BB:CC:DD:EE:FF"
CONSOLE="12:34:56:78:9A:BC"
class FakeAdapter:
    def __init__(self):
        self.addr=ORIGINAL
        self.powered=True
        self.pages=[]
        self.fail_page=False
        self.fail_restore=False
    def info(self):
        return self.addr,self.powered,True
    def power(self,on):
        self.powered=on
    def address(self,addr):
        if self.fail_restore and addr==ORIGINAL:
            raise WakeError("Restore failed")
        self.addr=addr
    def page(self,addr):
        self.pages.append((self.addr,addr))
        if self.fail_page:
            raise WakeError("Page failed")

class WakerTests(unittest.TestCase):
    def setUp(self):
        self.adapter=FakeAdapter()
        self.waker=NativeWaker(self.adapter,ORIGINAL,CONTROLLER,CONSOLE)
    def run_wake(self):
        self.assertTrue(self.waker.start())
        self.waker.worker.join(2)
        self.assertFalse(self.waker.worker.is_alive())
    def test_wake_and_restore(self):
        self.run_wake()
        self.assertEqual(self.adapter.pages,[(CONTROLLER,CONSOLE)])
        self.assertEqual(self.adapter.addr,ORIGINAL)
        self.assertTrue(self.adapter.powered)
        self.assertEqual(self.waker.status(),{"state":"page_sent","console_confirmed":False})
    def test_original_mismatch_refused(self):
        self.adapter.addr=CONSOLE
        self.run_wake()
        self.assertEqual(self.adapter.pages,[])
        self.assertEqual(self.adapter.addr,CONSOLE)
        self.assertEqual(self.waker.status()["state"],"error")
    def test_restore_when_page_fails(self):
        self.adapter.fail_page=True
        self.adapter.powered=False
        self.run_wake()
        self.assertEqual(self.adapter.addr,ORIGINAL)
        self.assertFalse(self.adapter.powered)
        self.assertEqual(self.waker.status()["state"],"error")
    def test_restore_failure_blocks(self):
        self.adapter.fail_restore=True
        self.run_wake()
        self.assertEqual(self.waker.status()["state"],"restore_failed")
        self.assertFalse(self.waker.start())
    def test_native_client_requires_loopback(self):
        with self.assertRaises(ValueError):
            ReactorClient(native_waker_url="http://192.168.0.1:8092",native_waker_token="test")
        c=ReactorClient(native_waker_url="http://127.0.0.1:8092",native_waker_token="test")
        with patch.object(c,"native_call",side_effect=[{"state":"ready"},{"accepted":True}]):
            self.assertEqual(c.status()["bt_status"],"ready")
            self.assertFalse(c.action("bt_wake")["console_confirmed"])
