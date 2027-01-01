"""Sony Remote Play sign-in. Only the account ID is kept by the hub."""
import base64
import json
import os
import urllib.parse
import urllib.request

from app.reactor import NoRedirect, ReactorError

REDIRECT = "https://remoteplay.dl.playstation.net/remoteplay/redirect"
OAUTH = "https://auth.api.sonyentertainmentnetwork.com/2.0/oauth/"


def credentials():
    client = os.getenv("P5_SONY_CLIENT_ID")
    secret = os.getenv("P5_SONY_CLIENT_SECRET")
    if not client or not secret:
        raise ReactorError("Na hube chýba konfigurácia prihlásenia Sony.", 503)
    return client, secret


def login_url():
    client, _ = credentials()
    query = urllib.parse.urlencode({
        "service_entity": "urn:service-entity:psn", "response_type": "code",
        "client_id": client, "redirect_uri": REDIRECT, "scope": "psn:clientapp",
        "request_locale": "en_US", "ui": "pr", "service_logo": "ps",
        "layout_type": "popup", "smcid": "remoteplay", "prompt": "always",
        "PlatformPrivacyWs1": "minimal",
    })
    return OAUTH + "authorize?" + query


def exchange(url):
    if not isinstance(url, str):
        raise ValueError("Vlož celú návratovú adresu zo stránky Sony.")
    parts = urllib.parse.urlsplit(url.strip())
    codes = urllib.parse.parse_qs(parts.query).get("code", [])
    if parts._replace(query="", fragment="").geturl() != REDIRECT or len(codes) != 1:
        raise ValueError("Skopíruj celú adresu stránky redirect po prihlásení do Sony.")
    client, secret = credentials()
    auth = base64.b64encode(f"{client}:{secret}".encode()).decode()
    headers = {"Authorization": "Basic " + auth, "Accept": "application/json"}
    body = urllib.parse.urlencode({"grant_type": "authorization_code", "code": codes[0],
                                   "redirect_uri": REDIRECT}).encode()
    opener = urllib.request.build_opener(NoRedirect(), urllib.request.ProxyHandler({}))
    try:
        req = urllib.request.Request(OAUTH + "token", data=body, headers=headers)
        with opener.open(req, timeout=10) as result:
            token = json.loads(result.read(65536))["access_token"]
        if not isinstance(token, str) or not token:
            raise ValueError
        req = urllib.request.Request(OAUTH + "token/" + urllib.parse.quote(token, safe=""), headers=headers)
        with opener.open(req, timeout=10) as result:
            account = json.loads(result.read(65536))
        return str(account["user_id"])
    except urllib.error.HTTPError as error:
        if error.code in (400, 401, 403):
            raise ReactorError("Sony odmietlo prihlásenie. Otvor nové prihlásenie a skopíruj čerstvú adresu.") from None
        raise ReactorError("Služba Sony je momentálne nedostupná.") from None
    except (OSError, KeyError, TypeError, ValueError):
        raise ReactorError("Nepodarilo sa overiť účet Sony. Skús prihlásenie znova.") from None
