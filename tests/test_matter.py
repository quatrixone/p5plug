import json
import threading
import unittest
from websockets.sync.server import serve
from app.matter import MatterClient, MatterError
from test_hub import TestHub

class MatterTests(unittest.TestCase):
    def setUp(self):
        self.on=False
        self.commands=[]
        self.refuse=False
        self.server=serve(self.handle,"127.0.0.1",0)
        threading.Thread(target=self.server.serve_forever,daemon=True).start()
        self.client=MatterClient(f"ws://127.0.0.1:{self.server.socket.getsockname()[1]}/ws")
    def tearDown(self):
        self.server.shutdown()
    def handle(self,ws):
        ws.send(json.dumps({"schema_version":14,"fabric_id":1}))
        for raw in ws:
            req=json.loads(raw)
            command,args=req["command"],req["args"]
            self.commands.append((command,args))
            if command=="get_nodes":
                result=[{"node_id":12,"available":True,"attributes":{
                    "0/40/5":"Desk plug","1/29/0":[{"deviceType":266,"revision":1}],"1/6/0":self.on,
                    "2/29/0":[{"deviceType":256}],"2/6/0":False,"0/40/15":"private-fabric-info"}}]
            elif command=="device_command":
                if self.refuse:
                    ws.send(json.dumps({"message_id":req["message_id"],"error_code":8,"details":"PRIVATE"}));continue
                self.on=args["command_name"]=="on";result=None
            elif command=="read_attribute":
                result={args["attribute_path"]:self.on}
            elif command=="set_wifi_credentials":
                result=None
            elif command=="commission_with_code":
                result={"node_id":12,"attributes":{"secret":"PRIVATE"}}
            else:result=None
            ws.send(json.dumps({"message_id":req["message_id"],"result":result}))
    def test_outlets_and_power(self):
        self.assertEqual(self.client.outlets(),[{"node_id":"12","endpoint_id":1,"name":"Desk plug","available":True}])
        self.assertTrue(self.client.power("12",1,True))
        self.assertEqual(self.commands[-2],("device_command",{"node_id":12,"endpoint_id":1,"cluster_id":6,"command_name":"on","payload":{}}))
        self.assertEqual(self.commands[-1],("read_attribute",{"node_id":12,"attribute_path":"1/6/0"}))
        self.assertFalse(self.client.power("12",1,False))
        with self.assertRaises(MatterError):self.client.power("12",2,True)
    def test_commission_and_validation(self):
        self.assertEqual(self.client.commission("11111111111"),{"node_id":"12"})
        self.assertEqual(self.commands[-1],("commission_with_code",{"code":"11111111111","network_only":True}))
        self.client.commission("11111111111",False,"Test WiFi","test-password")
        self.assertEqual(self.commands[-2][0],"set_wifi_credentials")
        with self.assertRaises(ValueError):self.client.commission("bad")
        with self.assertRaises(ValueError):MatterClient("ws://192.168.1.1:5580/ws")
        with self.assertRaises(ValueError):self.client.power(True,1)
    def test_error_redaction(self):
        self.refuse=True
        with self.assertRaises(MatterError) as err:self.client.power("12",1,True)
        self.assertNotIn("PRIVATE",str(err.exception))

class MatterHubTests(unittest.TestCase):
    setUp=TestHub.setUp
    tearDown=TestHub.tearDown
    req=TestHub.req
    def test_disabled_and_auth(self):
        self.assertNotIn("matter",self.req("/api/info")[1]["providers"])
        self.assertEqual(self.req("/api/matter/outlets",auth=False)[0],401)
        self.assertEqual(self.req("/api/matter/commission","POST",{"code":"11111111111"},csrf=False)[0],403)
        self.assertEqual(self.req("/api/matter/outlets")[1],{"enabled":False,"outlets":[]})
    def test_configured_routes(self):
        fixture=MatterTests()
        fixture.setUp()
        try:
            self.server.matter=fixture.client
            self.assertIn("matter",self.req("/api/info")[1]["providers"])
            self.assertEqual(len(self.req("/api/matter/outlets")[1]["outlets"]),1)
            code,result=self.req("/api/matter/commission","POST",{"code":"11111111111"})
            self.assertEqual((code,result),(201,{"node_id":"12"}))
            code,result=self.req("/api/devices","POST",{"provider":"matter","name":"Matter plug","node_id":"12","endpoint_id":1})
            self.assertEqual(code,201)
            path="/api/devices/"+result["id"]+"/state"
            self.assertTrue(self.req(path,"POST",{"on":True})[1]["on"])
            self.assertFalse(self.req(path,"POST",{"on":False})[1]["on"])
            self.assertEqual(self.req("/api/devices","POST",{"provider":"matter","name":"Not a plug","node_id":"12","endpoint_id":2})[0],400)
        finally:fixture.tearDown()
del TestHub
