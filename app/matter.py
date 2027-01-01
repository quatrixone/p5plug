"""Client for a private, standalone Matter.js controller running on this host."""
import json
import os
import re
import time
import uuid
from urllib.parse import urlsplit

class MatterError(Exception):
    """Sanitized controller error; upstream messages may contain pairing data."""

def node_id(value):
    # JSON numbers are safe only within the JavaScript integer range.
    if type(value) is str and re.fullmatch(r"[1-9][0-9]{0,15}",value):
        value=int(value)
    if type(value) is not int or not 1<=value<=9007199254740991:
        raise ValueError("Invalid Matter node ID.")
    return value

def endpoint_id(value):
    if type(value) is str and re.fullmatch(r"[0-9]{1,5}",value):
        value=int(value)
    if type(value) is not int or not 1<=value<=65534:
        raise ValueError("Invalid Matter endpoint ID.")
    return value

class MatterClient:
    def __init__(self,url=""):
        self.url=url
        if url:
            parsed=urlsplit(url)
            if (parsed.scheme!="ws" or parsed.hostname not in ("127.0.0.1","::1")
                or parsed.path!="/ws" or parsed.username or parsed.password or parsed.query or parsed.fragment
                or not parsed.port):
                raise ValueError("P5_MATTER_URL must use a loopback WebSocket: ws://127.0.0.1:5580/ws.")
    @classmethod
    def from_env(cls):
        return cls(os.getenv("P5_MATTER_URL",""))
    @property
    def enabled(self):
        return bool(self.url)
    def call(self,command,args=None,timeout=8):
        if not self.enabled:
            raise MatterError("Matter controller is not configured.")
        try:
            from websockets.sync.client import connect
            message_id=uuid.uuid4().hex
            with connect(self.url,open_timeout=4,close_timeout=1,max_size=4*1024*1024,proxy=None) as conn:
                conn.send(json.dumps({"message_id":message_id,"command":command,"args":args or {}}))
                deadline=time.monotonic()+timeout
                while (remaining:=deadline-time.monotonic())>0:
                    response=json.loads(conn.recv(timeout=remaining))
                    # Initial server information and unsolicited events have no matching ID.
                    if not isinstance(response,dict) or response.get("message_id")!=message_id:
                        continue
                    if "error_code" in response:
                        conn.close()
                        raise MatterError("Matter controller rejected the request.")
                    if "result" not in response:
                        raise MatterError("Invalid Matter server response.")
                    return response["result"]
                raise MatterError("Matter controller timed out.")
        except MatterError:
            raise
        except Exception:
            raise MatterError("Matter controller or device is unavailable.") from None
    def outlets(self):
        nodes=self.call("get_nodes")
        if not isinstance(nodes,list):
            raise MatterError("Invalid Matter node list.")
        outlets=[]
        for node in nodes:
            if not isinstance(node,dict):
                continue
            try:
                nid=node_id(node.get("node_id"))
            except ValueError:
                continue
            attrs=node.get("attributes") or {}
            if not isinstance(attrs,dict):
                continue
            for key,types in attrs.items():
                # Descriptor DeviceTypeList (cluster 29, attribute 0).
                m=re.fullmatch(r"([0-9]+)/29/0",key)
                if not m or not isinstance(types,list):
                    continue
                try: ep=endpoint_id(m[1])
                except ValueError: continue
                # On/Off Plug-in Unit (0x010A), Dimmable Plug-in Unit (0x010B).
                if not any(isinstance(t,dict) and t.get("deviceType",t.get("device_type")) in (266,267) for t in types):
                    continue
                path=f"{ep}/6/0"
                if type(attrs.get(path)) is not bool:
                    continue
                name=attrs.get(f"{ep}/57/5") or attrs.get("0/40/5") or f"Matter outlet {nid}/{ep}"
                outlets.append({"node_id":str(nid),"endpoint_id":ep,"name":str(name)[:64],
                                "available":node.get("available") is True})
        return outlets[:100]
    def power(self,nid,ep,desired=None):
        nid=node_id(nid);ep=endpoint_id(ep)
        if desired is not None:
            if type(desired) is not bool:
                raise ValueError("Matter power state must be boolean.")
            # Scope commands to commissioned outlet endpoints, not arbitrary devices.
            if not any(o["node_id"]==str(nid) and o["endpoint_id"]==ep for o in self.outlets()):
                raise MatterError("Matter outlet endpoint is not registered.")
            self.call("device_command",{"node_id":nid,"endpoint_id":ep,"cluster_id":6,
                       "command_name":"on" if desired else "off","payload":{}})
        path=f"{ep}/6/0"
        result=self.call("read_attribute",{"node_id":nid,"attribute_path":path})
        if not isinstance(result,dict) or type(result.get(path)) is not bool:
            raise MatterError("Matter outlet did not confirm its on/off state.")
        return result[path]
    def commission(self,code,network_only=True,ssid="",password=""):
        if (not isinstance(code,str) or not re.fullmatch(r"(?:[0-9]{11}|[0-9]{21}|MT:[A-Z0-9.\-]{8,250})",code)):
            raise ValueError("Enter a Matter manual pairing code or QR payload.")
        if type(network_only) is not bool:
            raise ValueError("network_only must be boolean.")
        if not isinstance(ssid,str) or not isinstance(password,str) or len(ssid.encode())>32 or len(password.encode())>64:
            raise ValueError("Invalid Wi-Fi credentials.")
        if ssid and network_only:
            raise ValueError("Wi-Fi credentials require BLE commissioning.")
        if ssid:
            self.call("set_wifi_credentials",{"ssid":ssid,"credentials":password})
        result=self.call("commission_with_code",{"code":code,"network_only":network_only},timeout=240)
        if not isinstance(result,dict):
            raise MatterError("Matter commissioning result was not confirmed.")
        return {"node_id":str(node_id(result.get("node_id")))}
