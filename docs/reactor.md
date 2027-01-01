# PlayStation: PS Reactor Core + p5plug

**PS Reactor Core je hlavný engine pre PlayStation.** p5plug je ľahká ovládacia vrstva a dopĺňa ho o lokálne smart zásuvky. Neimplementuje vlastný Remote Play protokol.

- Oficiálny upstream: https://gitlab.com/psreactor/core
- Reactor je licencovaný pod GNU AGPLv3; jeho kód nie je skopírovaný do p5plug.
- Docker build načíta zdroj priamo z upstream repozitára vrátane submodulov, na pripnutom commite `b3eab2cccdebd63b6d398df4ecbf61c07d66f0f1`. Obraz obsahuje upstream licenciu a informácie o zdrojovej verzii. Pri redistribúcii Reactor dodrž jeho licenciu vrátane povinností týkajúcich sa zdrojového kódu a oznámení.
- Párovanie Remote Play, inštalácia a schvaľovanie pluginov, makrá a podrobná konfigurácia sa vykonávajú v pôvodnom webovom rozhraní Reactor. p5plug poskytuje prehľad a vybrané akcie jeho autentifikovaného API. Staršie vydania nemusia mať toto API; použi uvedený commit alebo kompatibilnú novšiu verziu.

## Architektúra

```text
Mobil / PC
    |
    v
p5plug web + REST (Linux / Docker, 8080)
    |                               |
    | Reactor API (8091)            +--> Tuya / Shelly / Tasmota / HA / Homey
    v
PS Reactor Core (Rust, ARM64/AMD64)
    | Remote Play                       (voliteľné)
    +-----------------> PlayStation <--- BT waker (klasický ESP32)
    |
ESP32 p5plug = samostatný plug hub + vzdialený klient Linux p5plug
```

| Platforma | Reactor engine | Zásuvky a web |
|---|---|---|
| Raspberry Pi Zero 2 W / Raspberry Pi 3/4/5, 64-bit OS | ARM64 | Áno |
| Docker Linux ARM64 / AMD64 | Áno, samostatný kontajner | Áno |
| ESP32 / S3 / C3 / C6 (p5plug firmware) | Nie, prístup cez Linux gateway | Áno |
| Klasický ESP32 s Bluetooth Classic | Samostatný upstream BT waker; nie celý Reactor | Iný firmware než p5plug |

Použi 64-bit OS na Pi. Pi Zero 2 W má len 512 MB RAM; odporúčame zostaviť Reactor image na výkonnejšom ARM64 stroji alebo použiť kompatibilnú predkompilovanú upstream verziu. Reálna pamäťová náročnosť a stabilita na Zero 2 W neboli overené.

## 1. Docker (Linux)

Tento stack používa host networking kvôli LAN discovery a komunikácii s PlayStation. Všetky služby musia byť v dôveryhodnej sieti, firewallom obmedz porty na LAN/VPN.

```sh
git clone https://github.com/quatrixone/p5plug.git
cd p5plug
cp .env.example .env
chmod 600 .env
nano .env
```

V lokálnom `.env` nastav vlastné heslá a LAN adresu hostiteľa (príklad, nevkladaj reálne heslá do repozitára):

```dotenv
PANDA_PASSWORD=CHANGE_TO_YOUR_LONG_RANDOM_HUB_PASSWORD
P5_REACTOR_URL=http://127.0.0.1:8091
P5_REACTOR_PASSWORD=CHANGE_TO_YOUR_REACTOR_WEB_PASSWORD
P5_REACTOR_WEB_URL=http://192.168.1.50:8091
P5_CONSOLE_KIND=PS5
```

```sh
docker compose -f compose.reactor.yaml build
docker compose -f compose.reactor.yaml run --rm --no-deps reactor setup
```

Pri interaktívnom setup Reactor nastav párovanie a webové rozhranie na port 8091 (pre LAN rozhranie napr. `0.0.0.0:8091`; ak nepotrebuješ priamy prístup z LAN, použi loopback). Heslo pre web Reactor musí byť zhodné s `P5_REACTOR_PASSWORD`. Konfiguráciu Reactor, kľúče a párovanie zachováva samostatný Docker volume. Ďalšie kroky párovania sú v [upstream návode](https://gitlab.com/psreactor/core/-/blob/main/SETUP.md).

```sh
docker compose -f compose.reactor.yaml up -d
docker compose -f compose.reactor.yaml logs -f
```

- p5plug: `http://IP_HOSTA:8080`, admin + PANDA_PASSWORD.
- Reactor: `http://IP_HOSTA:8091`, reactor + P5_REACTOR_PASSWORD.
- V Reactor UI nastav požadované pluginy, makrá a automatický pass.
- V p5plug sleduj Reactor, vykonaj wake/rest/restart/auto pass a ovládaj zásuvky samostatne.

Compose build je pripravený podľa upstream zdrojov, ale v tomto pracovnom prostredí nebol vykonaný (Docker nie je dostupný). Pred nasadením ho otestuj. Ak už používaš bežný `compose.yaml`, najskôr zastav tento pôvodný stack, aby dva servery nepoužívali rovnaký port/volume. **Nevymazávaj volume s existujúcimi nastaveniami.**

## 2. Raspberry Pi / Linux bez Dockeru

Nainštaluj a spusti kompatibilný Reactor podľa [upstream dokumentácie](https://gitlab.com/psreactor/core). Dokonči `reactor setup` a `reactor run` v samostatnej službe/termináli. Nastav lokálny p5plug podľa README a pridaj premenné do prostredia:

```sh
export P5_REACTOR_URL=http://127.0.0.1:8091
export P5_REACTOR_WEB_URL=http://192.168.1.50:8091
read -rsp 'Reactor web password: ' P5_REACTOR_PASSWORD; echo
export P5_REACTOR_PASSWORD
.venv/bin/python -m app.hub
```

Ak Reactor beží na inom stroji, nastav jeho internú adresu. Pri Docker/Portainer konfigurácii použij rovnako premenné; bežný compose stack umožňuje pripojenie k už existujúcemu Reactor serveru, samostatný `compose.reactor.yaml` oba servery zostavuje.

## 3. ESP32 – ovládací klient p5plug

Rust Reactor engine sa na ESP32 nespúšťa. ESP32 firmware má vlastný web a zásuvky a môže presmerovať konzolové požiadavky cez p5plug na Raspberry Pi/PC. V `firmware/PlugHub/secrets.h` nastav:

```cpp
#define PANDA_CONSOLE_GATEWAY "192.168.1.50:8080"
#define PANDA_CONSOLE_TOKEN "HESLO_LINUX_P5PLUG"
```

Následne vytvor firmware podľa README. Ak gateway nenastavíš, zásuvky fungujú samostatne. Prepojenie je obmedzené na známe cesty API, autorizované heslom hubu. Nikdy nezverejňuj `secrets.h`.

## 4. Bluetooth wake z úplného vypnutia

Remote Play wake spravidla vyžaduje režim odpočinku a povolené prebúdzanie zo siete. Ak potrebuješ zapnutie z úplného vypnutia, môžeš použiť [oficiálny Reactor BT waker](https://gitlab.com/psreactor/core/-/tree/main/bt-waker), samostatný ESPHome firmware pre **klasický ESP32 s Bluetooth Classic** (napr. ESP-WROOM-32). S3/C3/C6 Bluetooth Classic nepodporujú. Neflashuj BT waker cez pôvodný firmware p5plug, ak chceš zachovať oba: použi samostatnú dosku. Waker páruj a nakonfiguruj podľa upstream postupu (vrátane MAC adries konzoly a ovládača).

Zapni autentifikáciu HTTP Digest na wakeri a na Linuxe/Dockeri nastav:

```dotenv
P5_WAKER_URL=http://192.168.1.60
P5_WAKER_USER=reactor
P5_WAKER_PASSWORD=YOUR_WAKER_PASSWORD
P5_CONSOLE_KIND=PS5
```

Tlačidlo „Zapnúť cez Bluetooth“ sa zobrazí po nastavení. Prijatie HTTP požiadavky neznamená potvrdenie, že konzola je už zapnutá.

## 5. REST API p5plug

Všetky cesty vyžadujú Basic admin alebo Bearer s heslom p5plug. POST vyžaduje `X-Panda-Request: 1` a `Content-Type: application/json`.

| Metóda | Cesta | Funkcia |
|---|---|---|
| GET | /api/console | Stav Reactor, dostupnosť, auto pass, pluginy, posledný výsledok |
| POST | /api/console/action | Požiadavka s JSON `{"action":"wake"}` |

Povolené akcie: `wake`, `rest`, `restart`, `auto_on`, `auto_off`, `stop_pass`, `bt_wake`. HTTP 202 znamená prijatie požiadavky, nie dokončené zapnutie alebo reštart. Úplná pôvodná funkcionalita Reactor sa používa cez jeho vlastný web. Žiadne konzolové heslá sa nevracajú do webového klienta.

**Bezpečné napájanie:** p5plug automaticky nevypína zásuvku PlayStation a nerobí hard power-cycle. Napájanie odpoj až po bezpečnom vypnutí konzoly; nie v režime odpočinku, pri updatoch ani pri práci s diskom. Oba weby používaj v chránenej lokálnej sieti/VPN, nie cez verejne prístupný HTTP port.

## Stav overenia

Linux REST integrácia je overená automatizovanými testami s lokálnym simulovaným Reactor API. Nie je to test reálneho párovania, konzoly ani BT zariadenia. Docker build Reactor a kompilácia ESP32 firmware vyžadujú overenie na zodpovedajúcich platformách.
