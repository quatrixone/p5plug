"""Client for the independent PS Reactor Core service (no upstream code vendored)."""
import base64
import json
import os
import urllib.error
import urllib.parse
import urllib.request

ACTIONS = {"wake":"/api/power/wake", "rest":"/api/power/rest",
           "restart":"/api/power/restart", "stop_pass":"/api/pass/stop",
           "auto_on":"/api/pass/auto", "auto_off":"/api/pass/auto",
           "bt_wake":None}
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
    def __init__(self,url="",password="",public_url="",waker_url="",waker_user="",waker_pass="",console_kind="PS5"):
        self.url=address(url)
        self.password=password
        self.public_url=address(public_url)
        self.waker_url=address(waker_url)
        self.waker_user=waker_user
        self.waker_pass=waker_pass
        if console_kind not in ("PS5","PS4"):raise ValueError("P5_CONSOLE_KIND musí byť PS5 alebo PS4.")
        self.console_kind=console_kind
    @classmethod
    def from_env(cls):
        return cls(os.getenv("P5_REACTOR_URL",""),os.getenv("P5_REACTOR_PASSWORD",""),
                   os.getenv("P5_REACTOR_WEB_URL",""),os.getenv("P5_WAKER_URL",""),
                   os.getenv("P5_WAKER_USER",""),os.getenv("P5_WAKER_PASSWORD",""),
                   os.getenv("P5_CONSOLE_KIND","PS5").upper())
    @property
    def enabled(self):return bool(self.url and self.password)
    @property
    def waker_enabled(self):return bool(self.waker_url and self.waker_user and self.waker_pass)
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
              "bt_waker":self.waker_enabled,"console_kind":self.console_kind}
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
    def action(self,action):
        if not isinstance(action,str) or action not in ACTIONS:raise ReactorError("Nepodporovaná konzolová akcia.",400)
        if action=="bt_wake":return self.bt_wake()
        data={"on":action=="auto_on"} if action in ("auto_on","auto_off") else {}
        result=self.call(ACTIONS[action],data)
        # Only acknowledge acceptance; do not claim the asynchronous console action succeeded.
        return {"requested":action,"accepted":True,"upstream":{k:short(result.get(k)) for k in ("accepted","ok","op","started","auto_pass","stopped_pass") if k in result}}
    def bt_wake(self):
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
