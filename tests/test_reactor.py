import base64
import json
import threading
import unittest
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from app.reactor import ReactorClient, ReactorError
from test_hub import TestHub

class FakeReactor(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def reply(self,code,body):
        self.send_response(code)
        self.send_header("Content-Type","application/json")
        self.end_headers()
        self.wfile.write(json.dumps(body).encode())
    def handle_api(self):
        srv=self.server
        if self.headers.get("Authorization")!="Basic "+base64.b64encode(b"reactor:test-secret").decode():
            self.reply(401,{"error":"secret"});return
        if self.command=="POST":
            body=json.loads(self.rfile.read(int(self.headers.get("Content-Length",0))))
            srv.requests.append((self.path,body,self.headers.get("Origin"),self.headers.get("Content-Type")))
            if self.path=="/api/power/restart":
                self.reply(409,{"error":"test-secret"});return
            self.reply(202,{"accepted":True,"password":"test-secret"});return
        if self.path=="/api/status":
            self.reply(200,{"version":"0.1","auto_pass":True,"holder":None,"plugins":[{"name":"example","version":"1","state":"ready","password":"test-secret"}],"password":"test-secret"})
        elif self.path=="/api/power":
            self.reply(200,{"holder":None,"running":None,"last":{"op":"wake","ok":True}})
        elif self.path=="/redirect":
            self.send_response(302);self.send_header("Location","/api/status");self.end_headers()
        else:self.reply(404,{})
    do_GET=do_POST=handle_api

class ReactorTests(unittest.TestCase):
    def setUp(self):
        self.server=ThreadingHTTPServer(("127.0.0.1",0),FakeReactor)
        self.server.requests=[]
        threading.Thread(target=self.server.serve_forever,daemon=True).start()
        self.url=f"http://127.0.0.1:{self.server.server_port}"
        self.client=ReactorClient(self.url,"test-secret",self.url)
    def tearDown(self):
        self.server.shutdown();self.server.server_close()
    def test_status(self):
        s=self.client.status()
        self.assertTrue(s["available"])
        self.assertTrue(s["auto_pass"])
        self.assertEqual(s["plugins"][0]["name"],"example")
        self.assertNotIn("test-secret",json.dumps(s))
        self.assertEqual(s["last_power"]["op"],"wake")
    def test_actions_and_origin(self):
        for action,path,data in [
            ("wake","/api/power/wake",{}),("rest","/api/power/rest",{}),
            ("auto_on","/api/pass/auto",{"on":True}),
            ("auto_off","/api/pass/auto",{"on":False}),
            ("stop_pass","/api/pass/stop",{})]:
            r=self.client.action(action)
            self.assertTrue(r["accepted"])
            self.assertNotIn("test-secret",str(r))
            self.assertEqual(self.server.requests[-1],(path,data,self.url,"application/json"))
    def test_conflict_and_allowlist(self):
        with self.assertRaises(ReactorError) as err:self.client.action("restart")
        self.assertEqual(err.exception.status,409)
        self.assertNotIn("test-secret",str(err.exception))
        with self.assertRaises(ReactorError) as err:self.client.action("cut_power")
        self.assertEqual(err.exception.status,400)
        self.assertEqual(len(self.server.requests),1)
    def test_disabled_and_bad_auth(self):
        self.assertFalse(ReactorClient().status()["enabled"])
        self.assertFalse(ReactorClient(self.url,"wrong").status()["available"])
        with self.assertRaises(ReactorError):ReactorClient().action("wake")
        with self.assertRaises(ReactorError):self.client.action("bt_wake")
    def test_redirect_and_unsafe_urls(self):
        with self.assertRaises(ReactorError):self.client.call("/redirect")
        for url in ("file:///etc/passwd","http://user:pw@127.0.0.1","http://127.0.0.1/api"):
            with self.assertRaises(ValueError):ReactorClient(url,"secret")

# Reuse the real hub API fixture, without inheriting every other test.
class ReactorHubTests(unittest.TestCase):
    setUp=TestHub.setUp
    tearDown=TestHub.tearDown
    req=TestHub.req
    def test_routes_protected_and_disabled(self):
        self.assertEqual(self.req("/api/console",auth=False)[0],401)
        self.assertEqual(self.req("/api/console/action","POST",{"action":"wake"},csrf=False)[0],403)
        self.assertFalse(self.req("/api/console")[1]["enabled"])
        self.assertEqual(self.req("/api/console/action","POST",{"action":"wake"})[0],503)
        self.assertEqual(self.req("/api/console/action","POST",{"action":"cut_power"})[0],400)
    def test_routes_configured(self):
        fake=ThreadingHTTPServer(("127.0.0.1",0),FakeReactor)
        fake.requests=[]
        threading.Thread(target=fake.serve_forever,daemon=True).start()
        try:
            self.server.reactor=ReactorClient(f"http://127.0.0.1:{fake.server_port}","test-secret")
            self.assertTrue(self.req("/api/console")[1]["available"])
            code,data=self.req("/api/console/action","POST",{"action":"wake"})
            self.assertEqual(code,202);self.assertEqual(data["requested"],"wake")
            self.assertEqual(self.req("/api/console/action","POST",{"action":"restart"})[0],409)
        finally:fake.shutdown();fake.server_close()

# unittest discovery must not collect the imported fixture a second time.
del TestHub
