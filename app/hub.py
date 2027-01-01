"""p5plug — lightweight LAN API and static web app."""
import base64
import hmac
import ipaddress
import json
import logging
import os
import re
import secrets
import time
from http.cookies import CookieError, SimpleCookie
import threading
import urllib.error
import urllib.parse
import urllib.request
import uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from app import sony
from app.ps5 import PS5
from app.reactor import ReactorClient, ReactorError
from app.matter import MatterClient, MatterError, node_id, endpoint_id

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
PROVIDERS = ["demo", "shelly1", "shelly2", "tasmota", "tuya", "home_assistant", "homey", "bridge", "matter"]
LABELS = {"demo":"Simulation","shelly1":"Shelly Gen1","shelly2":"Shelly Gen2+",
          "tasmota":"Tasmota","tuya":"Tuya / Smart Life","home_assistant":"Home Assistant",
          "homey":"Homey Pro","bridge":"p5plug Hub","matter":"Matter"}
LOG = logging.getLogger("hub")
MAX_DEVICES = 100
SAFE_ID = re.compile(r"^[A-Za-z0-9_.-]{1,128}$")

class DeviceError(Exception):
    pass

def string(data, key, max_len=128, required=False):
    v = data.get(key, "")
    if not isinstance(v, str) or len(v) > max_len or (required and not v.strip()):
        raise ValueError(f"Invalid field: {key}")
    return v

def normalize(data):
    if not isinstance(data, dict):
        raise ValueError("Expected a JSON object.")
    provider = data.get("provider")
    if provider not in PROVIDERS:
        raise ValueError("Unsupported connector.")
    d = {"id":uuid.uuid4().hex, "provider":provider,
         "name":string(data,"name",64,True).strip(), "room":string(data,"room",64).strip()}
    if provider == "demo":
        return {**d,"demo_on":False}
    if provider == "matter":
        return {**d,"node_id":str(node_id(data.get("node_id"))),"endpoint_id":endpoint_id(data.get("endpoint_id"))}
    host = string(data, "host", 64, True)
    # Only an explicit LAN IPv4 address and an optional port; no redirects/URLs.
    m = re.fullmatch(r"(\d{1,3}(?:\.\d{1,3}){3})(?::(\d{1,5}))?", host)
    if not m:
        raise ValueError("Enter an IPv4 address with optional :port and no http:// prefix.")
    ip = ipaddress.IPv4Address(m[1])
    if not any(ip in ipaddress.IPv4Network(n) for n in
               ["10.0.0.0/8","172.16.0.0/12","192.168.0.0/16","100.64.0.0/10","127.0.0.0/8"]):
        raise ValueError("Only local IPv4 addresses are allowed.")
    if m[2] and not 1 <= int(m[2]) <= 65535:
        raise ValueError("Invalid port.")
    if provider == "tuya" and m[2]:
        raise ValueError("Enter the Tuya IP address without a port.")
    d["host"] = host
    if provider in ("shelly1","shelly2","tasmota","tuya"):
        default = 1 if provider in ("tasmota","tuya") else 0
        channel = data.get("channel", default)
        if type(channel) is not int or not (default <= channel <= (255 if provider=="tuya" else 31)):
            raise ValueError("Invalid channel or DPS.")
        d["channel"] = channel
    if provider in ("shelly1","shelly2","tasmota"):
        d["username"] = string(data,"username",64)
        d["password"] = string(data,"password",128)
    if provider in ("tuya","home_assistant","homey","bridge"):
        device_id = string(data,"device_id",128,True)
        if not SAFE_ID.fullmatch(device_id):
            raise ValueError("Invalid device ID.")
        if provider == "home_assistant" and not device_id.startswith("switch."):
            raise ValueError("Home Assistant requires an entity such as switch.name.")
        d["device_id"] = device_id
    if provider == "tuya":
        version = string(data,"version",3,True)
        if version not in ("3.1","3.2","3.3","3.4","3.5"):
            raise ValueError("Unsupported Tuya version.")
        d["version"] = version
        d["local_key"] = string(data,"local_key",16,True)
        if len(d["local_key"].encode()) != 16:
            raise ValueError("The Tuya local key must be 16 bytes.")
    if provider in ("home_assistant","homey","bridge"):
        d["token"] = string(data,"token",512,True)
    return d

class Store:
    def __init__(self, path):
        self.path = Path(path)
        self.path.parent.mkdir(parents=True,exist_ok=True)
        self.lock = threading.RLock()
        self.devices = json.loads(self.path.read_text()) if self.path.exists() else {}
    def save(self):
        tmp = self.path.with_suffix(".tmp")
        fd = os.open(tmp, os.O_CREAT | os.O_WRONLY | os.O_TRUNC, 0o600)
        with os.fdopen(fd,"w") as f:
            json.dump(self.devices,f,ensure_ascii=False,indent=2)
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp,self.path)
    def public(self,d):
        return {k:d[k] for k in ("id","name","room","provider","host","channel","node_id","endpoint_id") if k in d}
    def list(self):
        with self.lock:
            return [self.public(d) for d in self.devices.values()]
    def get(self,i):
        with self.lock:
            return self.devices[i].copy()
    def add(self,data):
        d = normalize(data)
        with self.lock:
            if len(self.devices) >= MAX_DEVICES:
                raise ValueError("Device limit reached.")
            self.devices[d["id"]] = d
            try: self.save()
            except Exception:
                del self.devices[d["id"]]
                raise
            return self.public(d)
    def remove(self,i):
        with self.lock:
            d = self.devices.pop(i)
            try: self.save()
            except Exception:
                self.devices[i] = d
                raise
    def demo_set(self,i,on):
        with self.lock:
            old = self.devices[i]["demo_on"]
            self.devices[i]["demo_on"] = on
            try: self.save()
            except Exception:
                self.devices[i]["demo_on"] = old
                raise

class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,*args,**kwargs):
        return None

def request(d, path, method="GET", body=None, auth=None):
    url = "http://" + d["host"] + path
    handlers = [NoRedirect(), urllib.request.ProxyHandler({})]
    headers = {"Accept":"application/json"}
    if auth in ("bearer","bridge"):
        headers["Authorization"] = "Bearer " + d["token"]
    if auth == "shelly" and d.get("username") and d.get("password"):
        mgr = urllib.request.HTTPPasswordMgrWithDefaultRealm()
        mgr.add_password(None,"http://" + d["host"],d["username"],d["password"])
        handlers += [urllib.request.HTTPDigestAuthHandler(mgr),urllib.request.HTTPBasicAuthHandler(mgr)]
    if body is not None:
        headers["Content-Type"]="application/json"
        body=json.dumps(body).encode()
    if auth == "bridge":
        headers["X-Panda-Request"]="1"
    try:
        req=urllib.request.Request(url,data=body,headers=headers,method=method)
        with urllib.request.build_opener(*handlers).open(req,timeout=4) as resp:
            raw=resp.read(131073)
            if len(raw)>131072: raise DeviceError("Response too large.")
            return json.loads(raw) if raw else {}
    except (OSError,ValueError,urllib.error.URLError) as exc:
        # Never include URL, key, token or upstream response in client errors.
        if isinstance(exc,urllib.error.HTTPError):
            raise DeviceError(f"Device returned HTTP {exc.code}.") from None
        raise DeviceError("The device is unavailable or returned invalid JSON.") from None

def state(on, watts=None):
    if type(on) is not bool:
        raise DeviceError("The device did not return an ON/OFF state.")
    result={"online":True,"on":on}
    if type(watts) in (float,int):
        result["watts"]=watts
    return result

def tuya_device(d):
    try:
        import tinytuya
    except ImportError:
        raise DeviceError("Install the tinytuya dependency.") from None
    dev=tinytuya.OutletDevice(d["device_id"],d["host"],d["local_key"],version=float(d["version"]),connection_timeout=3)
    dev.set_socketRetryLimit(1)
    return dev

def control(d, desired=None, matter=None):
    """Send only an explicit desired state; read it back before reporting success."""
    p=d["provider"]
    ch=d.get("channel",0)
    if p == "matter":
        return state((matter or MatterClient()).power(d["node_id"],d["endpoint_id"],desired))
    if p == "shelly2":
        base=f"/rpc/Switch.GetStatus?id={ch}"
        if desired is not None:
            request(d,"/rpc/Switch.Set","POST",{"id":ch,"on":desired},auth="shelly")
        v=request(d,base,auth="shelly")
        return state(v.get("output"),v.get("apower"))
    if p == "shelly1":
        base=f"/relay/{ch}"
        if desired is not None:
            request(d,base+"?turn="+("on" if desired else "off"),auth="shelly")
        v=request(d,base,auth="shelly")
        return state(v.get("ison"))
    if p == "tasmota":
        cmd=f"Power{ch}"
        q={"cmnd":cmd+(" ON" if desired else " OFF") if desired is not None else cmd}
        if d.get("password"):
            q.update(user=d.get("username") or "admin",password=d["password"])
        v=request(d,"/cm?"+urllib.parse.urlencode(q))
        r=v.get(cmd.upper(),v.get("POWER") if ch==1 else None)
        return state({"ON":True,"OFF":False}.get(r))
    if p == "tuya":
        try:
            dev=tuya_device(d)
            if desired is not None:
                v=dev.set_status(desired,ch)
                if isinstance(v,dict) and ("Error" in v or "Err" in v):
                    raise DeviceError("Tuya rejected the command.")
            v=dev.status()
            return state(v.get("dps",{}).get(str(ch)))
        except DeviceError: raise
        except Exception: raise DeviceError("Tuya protocol or communication error.") from None
    if p == "home_assistant":
        entity=d["device_id"]
        if desired is not None:
            request(d,"/api/services/switch/turn_"+("on" if desired else "off"),"POST",{"entity_id":entity},auth="bearer")
        v=request(d,"/api/states/"+entity,auth="bearer")
        return state({"on":True,"off":False}.get(v.get("state")))
    if p == "homey":
        base="/api/manager/devices/device/"+d["device_id"]
        if desired is not None:
            request(d,base+"/capability/onoff","PUT",{"value":desired},auth="bearer")
        v=request(d,base,auth="bearer")
        caps=v.get("capabilitiesObj") or {}
        return state((caps.get("onoff") or {}).get("value"),(caps.get("measure_power") or {}).get("value"))
    if p == "bridge":
        base="/api/devices/"+d["device_id"]+"/state"
        # The remote API accepts bearer auth and uses a custom header on writes.
        v=request(d,base,"GET" if desired is None else "POST",None if desired is None else {"on":desired},auth="bridge")
        if not v.get("online"): raise DeviceError("Remote plug unavailable.")
        return state(v.get("on"),v.get("watts"))
    raise DeviceError("Unsupported connector.")

class HubServer(ThreadingHTTPServer):
    daemon_threads=True
    def __init__(self,address,store,password,reactor=None,matter=None):
        self.store=store
        self.ps5=PS5(store.path.parent/"ps5.json")
        self.password=password
        self.sessions={}
        self.session_lock=threading.Lock()
        self.reactor=reactor if reactor is not None else ReactorClient()
        self.matter=matter if matter is not None else MatterClient()
        self.matter_lock=threading.Lock()
        self.device_locks=[threading.RLock() for _ in range(32)]
        super().__init__(address,Handler)
    def lock_for(self,i):
        return self.device_locks[hash(i)%len(self.device_locks)]

class Handler(BaseHTTPRequestHandler):
    server_version="PandaHub/0.1"
    def log_message(self,fmt,*args):
        # Paths include device IDs, but never credentials or request bodies.
        LOG.info("%s %s",self.command,self.path.split("?")[0])
    def reply(self,status,data,mime="application/json",extra=None):
        raw=json.dumps(data,ensure_ascii=False).encode() if mime=="application/json" else data
        self.send_response(status)
        self.send_header("Content-Type",mime)
        self.send_header("Content-Length",str(len(raw)))
        self.send_header("Cache-Control","no-store")
        self.send_header("X-Content-Type-Options","nosniff")
        self.send_header("Referrer-Policy","no-referrer")
        self.send_header("Content-Security-Policy","default-src 'self'; style-src 'self'; script-src 'self'; connect-src 'self'; img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'")
        if extra:
            for k,v in extra.items(): self.send_header(k,v)
        self.end_headers()
        self.wfile.write(raw)
    def authorized(self):
        got=self.headers.get("Authorization","").encode()
        raw=("admin:"+self.server.password).encode()
        if got:
            return any(hmac.compare_digest(got,v) for v in [b"Basic "+base64.b64encode(raw),b"Bearer "+self.server.password.encode()])
        with self.server.session_lock:
            return self.server.sessions.get(self.session_token(),0)>time.monotonic()

    def session_token(self):
        try:
            token=SimpleCookie(self.headers.get("Cookie","")).get("p5session")
        except CookieError:
            return ""
        return token.value if token else ""

    def login(self):
        data=self.body()
        if not isinstance(data,dict) or data.get("username")!="admin" or not isinstance(data.get("password"),str) or not hmac.compare_digest(data["password"].encode(),self.server.password.encode()):
            self.reply(401,{"error":"Incorrect username or password."})
            return
        token=secrets.token_urlsafe(32)
        now=time.monotonic()
        with self.server.session_lock:
            sessions=self.server.sessions
            for key,expiry in list(sessions.items()):
                if expiry<=now or key==self.session_token():
                    del sessions[key]
            sessions[token]=now+43200
        self.reply(200,{"ok":True},extra={"Set-Cookie":f"p5session={token}; Path=/; HttpOnly; SameSite=Strict; Max-Age=43200"})

    def logout(self):
        with self.server.session_lock:
            self.server.sessions.pop(self.session_token(),None)
        self.reply(200,{"ok":True},extra={"Set-Cookie":"p5session=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0"})
    def body(self):
        if self.headers.get("Content-Type","").split(";")[0]!="application/json":
            raise ValueError("Use application/json.")
        n=int(self.headers.get("Content-Length","0"))
        if not 0<n<=8192: raise ValueError("Invalid JSON size.")
        return json.loads(self.rfile.read(n))
    def handle_route(self):
        path=urllib.parse.urlsplit(self.path).path
        if self.command=="GET":
            files={"/":("index.html","text/html; charset=utf-8"),"/app.js":("app.js","text/javascript; charset=utf-8"),"/style.css":("style.css","text/css; charset=utf-8")}
            if path in files:
                name,mime=files[path]
                self.reply(200,(WEB/name).read_bytes(),mime)
                return
        if path in ("/api/login","/api/logout") and self.command=="POST":
            if self.headers.get("X-Panda-Request")!="1":
                self.reply(403,{"error":"Missing X-Panda-Request."})
                return
            if path=="/api/login":
                self.login()
            else:
                self.logout()
            return
        if not self.authorized():
            self.reply(401,{"error":"Sign in required."});return
        if self.command != "GET" and self.headers.get("X-Panda-Request")!="1":
            self.reply(403,{"error":"Missing X-Panda-Request."});return
        store=self.server.store
        if path=="/api/matter/outlets" and self.command=="GET":
            self.reply(200,{"enabled":self.server.matter.enabled,"outlets":self.server.matter.outlets() if self.server.matter.enabled else []});return
        if path=="/api/matter/commission" and self.command=="POST":
            data=self.body()
            if not isinstance(data,dict):raise ValueError("Expected a JSON object.")
            if not self.server.matter_lock.acquire(blocking=False):
                self.reply(409,{"error":"Matter commissioning is already in progress."});return
            try:
                result=self.server.matter.commission(data.get("code"),data.get("network_only",True),data.get("ssid",""),data.get("password",""))
                self.reply(201,result)
            finally:self.server.matter_lock.release()
            return
        if path=="/api/ps5/sony/login-url" and self.command=="GET":
            self.reply(200,{"url":sony.login_url()})
            return
        if path in ("/api/ps5","/api/ps5/payload") and self.command=="POST":
            self.reply(200,self.server.ps5.request(self,path.endswith("/payload")));return
        if path=="/api/ps5" and self.command=="GET":
            self.reply(200,self.server.ps5.status());return
        if path=="/api/console" and self.command=="GET":
            self.reply(200,self.server.reactor.status());return
        if path=="/api/console/action" and self.command=="POST":
            data=self.body()
            if not isinstance(data,dict):raise ValueError("Expected a JSON object.")
            self.reply(202,self.server.reactor.action(data.get("action"),data.get("steps")));return
        if self.command=="GET":
            if path=="/api/info":
                self.reply(200,{"name":"p5plug","login":True,"ps5":self.server.ps5.status(),"platform":"Linux / Docker","providers":[p for p in PROVIDERS if p!="matter" or self.server.matter.enabled],"limit":MAX_DEVICES});return
            if path=="/api/devices":
                self.reply(200,store.list());return
        if path=="/api/devices" and self.command=="POST":
            data=self.body()
            if isinstance(data,dict) and data.get("provider")=="matter":
                d=normalize(data)
                if not any(o["node_id"]==d["node_id"] and o["endpoint_id"]==d["endpoint_id"] for o in self.server.matter.outlets()):
                    raise ValueError("Select an already commissioned Matter outlet.")
            self.reply(201,store.add(data));return
        m=re.fullmatch(r"/api/devices/([a-f0-9]{32})(/state)?",path)
        if m:
            i=m[1]
            with self.server.lock_for(i):
                d=store.get(i)
                if not m[2] and self.command=="DELETE":
                    store.remove(i);self.reply(200,{"ok":True});return
                if m[2] and self.command in ("GET","POST"):
                    desired=None
                    if self.command=="POST":
                        body=self.body()
                        if not isinstance(body,dict) or type(body.get("on")) is not bool: raise ValueError("The on field must be a boolean.")
                        desired=body["on"]
                    if d["provider"]=="demo":
                        if desired is not None: store.demo_set(i,desired)
                        v=state(store.get(i)["demo_on"])
                    else:
                        v=control(d,desired,self.server.matter) if d["provider"]=="matter" else control(d,desired)
                    if desired is not None and v["on"] != desired:
                        self.reply(409,{"error":"The plug did not confirm the requested state.",**v});return
                    self.reply(200,v);return
        self.reply(404,{"error":"Unknown API route."})
    def route(self):
        try: self.handle_route()
        except KeyError: self.reply(404,{"error":"Device not found."})
        except ValueError as exc: self.reply(400,{"error":str(exc)[:160]})
        except ReactorError as exc: self.reply(exc.status,{"error":str(exc)})
        except MatterError as exc: self.reply(502,{"online":False,"on":None,"error":str(exc)})
        except DeviceError as exc: self.reply(502,{"online":False,"on":None,"error":str(exc)})
        except (BrokenPipeError,ConnectionResetError): pass
        except Exception:
            LOG.error("Unexpected request error.")
            self.reply(500,{"error":"Internal error."})
    do_GET=do_POST=do_DELETE=route

def main():
    logging.basicConfig(level=logging.INFO,format="%(levelname)s %(message)s")
    password=os.getenv("PANDA_PASSWORD","")
    if password=="CHANGE-THIS-BEFORE-USE" or len(password)<12 or not password.isascii() or any(ord(c)<33 or ord(c)>126 for c in password):
        raise SystemExit("Set PANDA_PASSWORD to at least 12 printable ASCII characters without spaces.")
    store=Store(Path(os.getenv("PANDA_DATA",str(ROOT/"data")))/"devices.json")
    address=(os.getenv("PANDA_BIND","0.0.0.0"),int(os.getenv("PANDA_PORT","8080")))
    hub=HubServer(address,store,password,ReactorClient.from_env(),MatterClient.from_env())
    LOG.info("p5plug on port %s",address[1])
    try: hub.serve_forever()
    except KeyboardInterrupt: pass
    finally:
        hub.server_close()
        hub.ps5.stop()

if __name__=="__main__":
    main()
