import base64
import json
import os
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
from unittest.mock import patch
from app.hub import HubServer,Store,normalize,control

class FakePlug(BaseHTTPRequestHandler):
    on=False
    def log_message(self,*a): pass
    def run(self):
        cls=type(self); path=self.path
        body=json.loads(self.rfile.read(int(self.headers.get("Content-Length",0))) or b"{}")
        if "Switch.Set" in path: cls.on=body["on"]
        if "turn=on" in path or "ON" in path or "turn_on" in path: cls.on=True
        if "turn=off" in path or "OFF" in path or "turn_off" in path: cls.on=False
        if path.endswith("/capability/onoff"): cls.on=body["value"]
        v={"output":cls.on,"apower":9.2 if cls.on else 0,"ison":cls.on,
           "POWER":"ON" if cls.on else "OFF","state":"on" if cls.on else "off",
           "capabilitiesObj":{"onoff":{"value":cls.on},"measure_power":{"value":9.2}}}
        if path.startswith("/api/") and self.headers.get("Authorization")!="Bearer test-token":
            self.send_error(401);return
        raw=json.dumps(v).encode();self.send_response(200);self.send_header("Content-Type","application/json");self.send_header("Content-Length",str(len(raw)));self.end_headers();self.wfile.write(raw)
    do_GET=do_POST=do_PUT=run

class TestHub(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.store=Store(Path(self.temp.name)/"devices.json")
        self.server=HubServer(("127.0.0.1",0),self.store,"test-password-123")
        threading.Thread(target=self.server.serve_forever,daemon=True).start()
        self.url=f"http://127.0.0.1:{self.server.server_port}"
    def tearDown(self):
        self.server.shutdown();self.server.server_close();self.temp.cleanup()
    def req(self,path,method="GET",body=None,auth=True,csrf=True):
        headers={}
        if auth:headers["Authorization"]="Basic "+base64.b64encode(b"admin:test-password-123").decode()
        if csrf:headers["X-Panda-Request"]="1"
        if body is not None:headers["Content-Type"]="application/json"
        data=None if body is None else json.dumps(body).encode()
        r=urllib.request.Request(self.url+path,data=data,headers=headers,method=method)
        try:
            with urllib.request.urlopen(r,timeout=10) as res:return res.status,json.loads(res.read()) if res.headers.get_content_type()=="application/json" else res.read()
        except urllib.error.HTTPError as res:return res.code,json.loads(res.read())
    def test_auth_csrf(self):
        self.assertEqual(self.req("/api/devices",auth=False)[0],401)
        self.assertEqual(self.req("/api/devices","POST",{"name":"A","provider":"demo"},csrf=False)[0],403)
        self.assertEqual(self.req("/")[0],200)
    def test_crud_persistence_and_boolean(self):
        code,d=self.req("/api/devices","POST",{"name":"A","provider":"demo","room":"Office"})
        self.assertEqual(code,201); p="/api/devices/"+d["id"]
        self.assertFalse(self.req(p+"/state")[1]["on"])
        self.assertEqual(self.req(p+"/state","POST",{"on":"true"})[0],400)
        self.assertTrue(self.req(p+"/state","POST",{"on":True})[1]["on"])
        self.assertTrue(Store(self.store.path).get(d["id"])["demo_on"])
        self.assertEqual(self.req(p,"DELETE")[0],200)
        self.assertEqual(self.req(p+"/state")[0],404)
    def test_secrets_and_lan_validation(self):
        code,d=self.req("/api/devices","POST",{"name":"A","provider":"tuya","host":"192.168.1.50","device_id":"dev1","local_key":"1234567890123456","version":"3.3"})
        self.assertEqual(code,201);self.assertNotIn("local_key",d);self.assertNotIn("device_id",d)
        self.assertEqual(self.req("/api/devices","POST",{"name":"A","provider":"shelly2","host":"8.8.8.8"})[0],400)
        self.assertEqual(self.req("/api/devices","POST",{"name":"A","provider":"shelly2","host":"127.0.0.1:99/evil"})[0],400)
    def test_connectors_mock_http(self):
        fake=ThreadingHTTPServer(("127.0.0.1",0),FakePlug)
        threading.Thread(target=fake.serve_forever,daemon=True).start()
        host=f"127.0.0.1:{fake.server_port}"
        try:
            for provider in ("shelly1","shelly2","tasmota","home_assistant","homey"):
                with self.subTest(provider=provider):
                    d=normalize({"name":"A","provider":provider,"host":host,"device_id":"switch.test","token":"test-token"})
                    self.assertTrue(control(d,True)["on"]);self.assertFalse(control(d,False)["on"])
        finally:fake.shutdown();fake.server_close()
    def test_bridge(self):
        upstream=self.store.add({"name":"remote","provider":"demo"})
        # Test via an actual HTTP API, not a mock.
        d=normalize({"name":"remote","provider":"bridge","host":"127.0.0.1:"+str(self.server.server_port),
                     "device_id":upstream["id"],"token":"test-password-123"})
        self.assertTrue(control(d,True)["on"]);self.assertFalse(control(d,False)["on"])
    def test_tuya_mock(self):
        class FakeTuya:
            on=False
            def set_status(self,v,ch):self.on=v;return {"dps":{str(ch):v}}
            def status(self):return {"dps":{"1":self.on}}
        d=normalize({"name":"A","provider":"tuya","host":"192.168.0.5","device_id":"dev","local_key":"1234567890123456","version":"3.3"})
        with patch("app.hub.tuya_device",return_value=FakeTuya()):
            self.assertTrue(control(d,True)["on"]);self.assertFalse(control(d,False)["on"])
    def test_offline(self):
        # A local socket that isn't serving HTTP fails without reporting an ON/OFF state.
        from unittest.mock import patch
        from app.hub import DeviceError
        d=self.store.add({"name":"Unavailable","provider":"shelly2","host":"127.0.0.1:1"})
        with patch("app.hub.control",side_effect=DeviceError("offline")):
            code,s=self.req("/api/devices/"+d["id"]+"/state")
            self.assertEqual(code,502);self.assertFalse(s["online"]);self.assertIsNone(s["on"])

if __name__=="__main__":unittest.main()
