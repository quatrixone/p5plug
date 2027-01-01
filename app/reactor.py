"""Client for the independent PS Reactor Core service (no upstream code vendored)."""
import base64
import json
import os
import urllib.error
import urllib.parse
import urllib.request
from app.hid import HidKeyboard, HidError

ACTIONS = {"wake":"/api/power/wake", "rest":"/api/power/rest",
           "restart":"/api/power/restart", "stop_pass":"/api/pass/stop",
           "auto_on":"/api/pass/auto", "auto_off":"/api/pass/auto",
           "bt_wake":None, "recovery_key":None, "hid_macro":None}
class ReactorError(Exception):
    def __init__(self,message,status=502):
        super().__init__(message)
        self.status=status

class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,*args,**kwargs): return None

def address(raw):
    if not raw: return ""
    p=urllib.parse.urlsplit(raw)
    if p.scheme not in ("http","https") or not p.hostname or p.username or p.password or p.query or p.fragment or p.path not in ("","/"):
        raise ValueError("Reactor/Waker URL musí byť http(s)://host:port bez prihlasovacích údajov.")
    _=p.port
    return raw.rstrip("/")

def short(v,limit=300):
    if isinstance(v,str):return v[:limit]
    if v is None or isinstance(v,(bool,int,float)):return v
    return None

def clean_record(v):
    if not isinstance(v,dict):return None
    return {k:short(v.get(k)) for k in ("op","ok","error","started","finished")}

class ReactorClient:
    def __init__(self,url="",password="",public_url="",waker_url="",waker_user="",waker_pass="",console_kind="PS5",hid_device="",recovery_key="",native_waker_url="",native_waker_token=""):
        self.url=address(url)
        self.password=password
        self.public_url=address(public_url)
        self.waker_url=address(waker_url)
        self.waker_user=waker_user
        self.waker_pass=waker_pass
        if console_kind not in ("PS5","PS4"):raise ValueError("P5_CONSOLE_KIND musí byť PS5 alebo PS4.")
        self.console_kind=console_kind
        self.hid=HidKeyboard(hid_device,recovery_key)
        self.native_waker_url=address(native_waker_url)
        if self.native_waker_url and (urllib.parse.urlsplit(self.native_waker_url).hostname!="127.0.0.1" or not self.native_waker_url.startswith("http://")):
            raise ValueError("Native waker must use HTTP on 127.0.0.1.")
        if bool(self.native_waker_url)!=bool(native_waker_token):
            raise ValueError("Native waker URL and token must be configured together.")
        self.native_waker_token=native_waker_token
    @classmethod
    def from_env(cls):
        return cls(os.getenv("P5_REACTOR_URL",""),os.getenv("P5_REACTOR_PASSWORD",""),
                   os.getenv("P5_REACTOR_WEB_URL",""),os.getenv("P5_WAKER_URL",""),
                   os.getenv("P5_WAKER_USER",""),os.getenv("P5_WAKER_PASSWORD",""),
                   os.getenv("P5_CONSOLE_KIND","PS5").upper(),
                   os.getenv("P5_HID_DEVICE",""),os.getenv("P5_RECOVERY_KEY",""),
                   os.getenv("P5_NATIVE_WAKER_URL",""),os.getenv("P5_NATIVE_WAKER_TOKEN",""))
    @property
    def enabled(self):return bool(self.url and self.password)
    @property
    def waker_enabled(self):return bool(self.native_waker_url or (self.waker_url and self.waker_user and self.waker_pass))
    def call(self,path,body=None):
        if not self.enabled:raise ReactorError("Nastav P5_REACTOR_URL a P5_REACTOR_PASSWORD.",503)
        headers={"Accept":"application/json","Authorization":"Basic "+base64.b64encode(("reactor:"+self.password).encode()).decode()}
        if body is not None:
            headers.update({"Content-Type":"application/json","Origin":self.url})
        req=urllib.request.Request(self.url+path,data=None if body is None else json.dumps(body).encode(),headers=headers,method="GET" if body is None else "POST")
        opener=urllib.request.build_opener(NoRedirect(),urllib.request.ProxyHandler({}))
        try:
            with opener.open(req,timeout=5) as r:
                raw=r.read(1048577)
                if len(raw)>1048576:raise ReactorError("Reactor odpovedal príliš veľkou správou.")
                result=json.loads(raw)
                if not isinstance(result,dict):raise ReactorError("Neočakávaný formát Reactor API.")
                return result
        except urllib.error.HTTPError as e:
            if e.code==409:raise ReactorError("Reactor je zaneprázdnený alebo odmietol operáciu.",409) from None
            if e.code in (401,403):raise ReactorError("Reactor odmietol autentifikáciu alebo požiadavku.") from None
            if e.code==503:raise ReactorError("Reactor nie je nakonfigurovaný; dokonči reactor setup.") from None
            raise ReactorError(f"Reactor odpovedal HTTP {e.code}.") from None
        except (OSError,ValueError):raise ReactorError("Reactor nedostupný alebo nevrátil platné JSON.") from None
    def status(self):
        base={"enabled":self.enabled,"available":False,"web_url":self.public_url,
              "bt_waker":self.waker_enabled,"console_kind":self.console_kind,"hid":self.hid.status()}
        if self.native_waker_url:
            base["bt_mode"]="native-linux"
            try:
                state=self.native_call("/status").get("state")
                base["bt_status"]=state if state in ("ready","working","page_sent","error","restore_failed") else "unavailable"
            except ReactorError:base["bt_status"]="unavailable"
        elif self.waker_enabled:base["bt_mode"]="external-esp32"
        if not self.enabled:return base
        try:
            s=self.call("/api/status")
            power=self.call("/api/power")
            plugins=s.get("plugins")
            plugin_summaries=[]
            if isinstance(plugins,list):
                for p in plugins[:12]:
                    if isinstance(p,dict):plugin_summaries.append({k:short(p.get(k),120) for k in ("name","state","version","running")})
            last=s.get("last_result")
            if isinstance(last,dict):
                last={k:short(last.get(k)) for k in ("line","result","text","at","t")}
            else:last=short(last,500)
            return {**base,"available":True,"version":short(s.get("version"),60),
                    "state":short(s.get("state") or s.get("status"),200),
                    "holder":short(s.get("holder") or power.get("holder"),120),
                    "auto_pass":s.get("auto_pass") if type(s.get("auto_pass")) is bool else None,
                    "last_result":last,"last_result_by":short(s.get("last_result_by"),120),
                    "plugins":plugin_summaries,"running":clean_record(power.get("running")),
                    "last_power":clean_record(power.get("last"))}
        except ReactorError as exc:return {**base,"error":str(exc)}
    def action(self,action,steps=None):
        if not isinstance(action,str) or action not in ACTIONS:raise ReactorError("Nepodporovaná konzolová akcia.",400)
        if action=="bt_wake":return self.bt_wake()
        if action in ("recovery_key","hid_macro"):
            try:
                result=self.hid.recover() if action=="recovery_key" else self.hid.run(steps)
                return {"requested":action,**result}
            except HidError as exc:
                raise ReactorError(str(exc),exc.status) from None
        data={"on":action=="auto_on"} if action in ("auto_on","auto_off") else {}
        result=self.call(ACTIONS[action],data)
        # Only acknowledge acceptance; do not claim the asynchronous console action succeeded.
        return {"requested":action,"accepted":True,"upstream":{k:short(result.get(k)) for k in ("accepted","ok","op","started","auto_pass","stopped_pass") if k in result}}
    def native_call(self,path,post=False):
        req=urllib.request.Request(self.native_waker_url+path,data=b"" if post else None,
                                   headers={"Authorization":"Bearer "+self.native_waker_token},
                                   method="POST" if post else "GET")
        opener=urllib.request.build_opener(NoRedirect(),urllib.request.ProxyHandler({}))
        try:
            with opener.open(req,timeout=2) as r:
                body=json.loads(r.read(4096))
                if not isinstance(body,dict):raise ValueError("Unexpected response.")
                return body
        except urllib.error.HTTPError as e:
            raise ReactorError("Native Bluetooth wake unavailable or busy.",409 if e.code==409 else 502) from None
        except (OSError,ValueError):
            raise ReactorError("Native Bluetooth wake service unavailable.") from None
    def bt_wake(self):
        if self.native_waker_url:
            if self.native_call("/wake",True).get("accepted") is not True:
                raise ReactorError("Native Bluetooth wake was not accepted.")
            return {"requested":"bt_wake","accepted":True,"console_confirmed":False}
        if not self.waker_enabled:raise ReactorError("BT waker nie je nakonfigurovaný.",503)
        path="/button/"+urllib.parse.quote(self.console_kind+" Power On",safe="")+"/press"
        mgr=urllib.request.HTTPPasswordMgrWithDefaultRealm()
        mgr.add_password(None,self.waker_url,self.waker_user,self.waker_pass)
        opener=urllib.request.build_opener(NoRedirect(),urllib.request.ProxyHandler({}),urllib.request.HTTPDigestAuthHandler(mgr))
        try:
            with opener.open(urllib.request.Request(self.waker_url+path,data=b"",method="POST"),timeout=5) as resp:
                resp.read(4096)
            return {"requested":"bt_wake","accepted":True,"note":"Bluetooth požiadavka odoslaná; konzola zatiaľ nepotvrdila zapnutie."}
        except (OSError,ValueError):raise ReactorError("BT waker odmietol požiadavku alebo je nedostupný.") from None
