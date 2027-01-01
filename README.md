# p5plug – PlayStation Hub (MVP)

**PS Reactor Core + smart zásuvky v jednom ovládacom rozhraní.** Hlavnou funkcionalitou je ovládanie PlayStation cez samostatný Rust engine [PS Reactor Core](https://gitlab.com/psreactor/core) (GNU AGPLv3). p5plug pridáva lokálne ovládanie zásuviek, API a spoločný web na Raspberry Pi, Docker a ESP32.

## PlayStation – hlavná funkcionalita

- Stav Reactor, prebudenie Remote Play, režim odpočinku, reštart, automatický pass a prehľad pluginov.
- Párovanie, makrá a nastavenie pluginov cez pôvodné Reactor UI.
- Voliteľný zapínací BT waker na samostatnom klasickom ESP32.
- Lokálne zásuvky ako samostatný doplnok (bez automatického tvrdého vypínania konzoly).
- Raspberry Pi / Docker spúšťajú Reactor; ESP32 ovláda vzdialený engine cez Linux p5plug gateway.

**[Postup inštalácie PS Reactor, spoločný Docker stack, ESP32 a Bluetooth waker →](docs/reactor.md)**

Zásuvky môžu fungovať aj bez Reactor. Google Home účet sám o sebe nestačí: zásuvky musia poskytovať niektorý z podporovaných protokolov alebo byť dostupné cez Home Assistant / Homey. 

## Varianty

- **ESP32 / ESP32-S3 / ESP32-C3 / ESP32-C6:** Arduino C++ firmvér s vlastným webovým serverom; rovnaké HTML/CSS/JS je vložené priamo vo flash. Uloženie nastavení v NVS. Maximálne 12 záznamov.
- **Raspberry Pi Zero 2 W / Raspberry Pi 3, 4, 5 / Linux PC:** ľahký Python webový server bez ťažkého frameworku. Uloženie do JSON súboru. Maximálne 100 záznamov.
- **Docker:** rovnaká Linux aplikácia a rovnaké REST API. Pre Raspberry Pi odporúčam 64-bitový Raspberry Pi OS Lite alebo DietPi a Docker pre ARM64. Pre PC AMD64.
- **Bridge:** ESP32 aj Linux hub môže ovládať konkrétnu zásuvku už nakonfigurovanú v inom p5plug hube (nie automatický import).

Nejde o natívnu Android/iOS aplikáciu. Web je responzívny a môžeš ho otvoriť z mobilu, tabletu alebo PC. Zdrojový kód frontendu je spoločný pre všetky platformy.

## Kompatibilita

| Konektor | ESP32 | Raspberry Pi / Docker | Podmienky |
|---|---|---|---|
| Shelly Gen1 | priamo | priamo | lokálne HTTP / Basic auth |
| Shelly Gen2+ | priamo | priamo | RPC; autentifikovaný Gen2+ Digest je implementovaný iba na Linuxe |
| Tasmota | priamo | priamo | HTTP, voliteľné prihlasovacie údaje |
| Tuya / Smart Life LAN 3.1–3.5 | 3.4/3.5 voliteľne, **experimentálne** | priamo (TinyTuya) | lokálne Wi-Fi zariadenie, Local Key, IP, ID a DPS; nie všetky modely |
| Home Assistant | priamo cez existujúci HA | priamo cez existujúci HA | switch.* a dlhodobý token, HTTP |
| Homey Pro | priamo cez existujúci Homey | priamo cez existujúci Homey | lokálny API kľúč s oprávnením ovládania, device ID |
| Bridge | priamo | priamo | vzdialený p5plug Hub na LAN |
| Demo | áno | áno | virtuálna zásuvka bez hardvéru |
| Google Home / Zigbee / Matter / MQTT | nie priamo | nie priamo | nie sú implementované; nepriamo cez HA/Homey iba ak tam sú zásuvky podporované |

Ovládanie: zapnúť / vypnúť, overiť aktuálny stav, zoznam, filtrovanie, pridať a odstrániť záznam, aktuálny príkon pri Shelly Gen2+ / Homey, ak ho poskytuje zariadenie. Stav sa nepreberá optimisticky: hub číta odpoveď zásuvky. Pridávanie je manuálne; automatický discovery/pairing, plánovač, história spotreby, OTA a cloud nie sú v MVP.

## 1. Spustenie na Raspberry Pi bez Dockeru

Klonuj repozitár a prejdi do priečinka projektu:

```bash
git clone https://github.com/quatrixone/p5plug.git
cd p5plug
```

Na Raspberry Pi OS Lite / DietPi / Debian / Ubuntu:

```bash
sudo apt update
sudo apt install -y python3 python3-venv
bash install-linux.sh
read -rsp 'Heslo hubu (min. 12 ASCII znakov): ' PANDA_PASSWORD
echo
export PANDA_PASSWORD
.venv/bin/python -m app.hub
```

Otvoriť v prehliadači `http://IP_RASPBERRY:8080`.
Prihlásenie: používateľ **admin**, heslo podľa PANDA_PASSWORD.
Adresu zistíš cez `hostname -I`.

Na RHEL / Rocky / AlmaLinux použi `sudo dnf install python3 python3-pip`.
Na Windows môžeš aplikáciu spustiť aj cez Python 3.10+ (`python -m venv .venv`, `.venv\Scripts\python.exe -m pip install -r requirements.txt`, v PowerShelli nastav `$env:PANDA_PASSWORD`, potom `.venv\Scripts\python.exe -m app.hub`). Iba Linux je cieľová testovacia platforma.

Voliteľné premenné:
- PANDA_BIND – predvolené 0.0.0.0.
- PANDA_PORT – predvolené 8080.
- PANDA_DATA – predvolené priečinok data/ vedľa app/.
- PANDA_PASSWORD – povinné vlastné heslo (12+ ASCII znakov bez medzier).

Zásuvky a kľúče sú uložené v `data/devices.json`. V Linuxe súbor vzniká s oprávnením 0600. Chráň aj zálohy. Pri presune na nový hub ho skopíruj so zastaveným serverom.

## 2. Docker Compose na Raspberry Pi alebo PC

Predpoklad: Docker Engine a Docker Compose v2 z oficiálneho zdroja, funkčné pre cieľovú architektúru.

```bash
cp .env.example .env
chmod 600 .env
nano .env
# Nastav vlastné dlhé PANDA_PASSWORD.
docker compose up -d --build
docker compose logs -f
```

Aplikácia: `http://IP_SERVERA:8080` (alebo port z .env). Prihlásenie admin + heslo.
Perzistentné nastavenia sú v Docker volume `hub-data`. Bez parametra `-v` pri down sa volume nezmaže.
Nedávaj dve inštancie na ten istý volume súčasne. Ak na hoste funguje firewall, povoľ port iba z dôveryhodnej LAN/VPN.

Alternatíva pre Portainer Standalone: najskôr na hoste vytvor image:

```bash
docker build -t p5plug:local .
```

Potom použi `compose.portainer.yaml` ako stack a v Portaineri nastav environment variable PANDA_PASSWORD. Image musí byť na tom istom hoste. Pre Swarm je potrebná dostupná registry a vhodne naviazaný perzistentný storage; tento príklad nie je Swarm cluster konfigurácia.

## 3. ESP32 – flash cez Arduino CLI

Cieľové dosky: generický ESP32, S3, C3 a C6. Použi správne FQBN pre svoju konkrétnu dosku. Podporovaný je Arduino-ESP32 core 3.x a ArduinoJson 7. Nevyžaduje sa SPIFFS/LittleFS upload.

1. Nainštaluj Arduino CLI: https://arduino.github.io/arduino-cli/
2. Nainštaluj ESP32 board package a ArduinoJson:

```bash
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install "ArduinoJson"
arduino-cli board list
```

3. Nastav Wi-Fi a heslo hubu:

```bash
cd firmware
cp PlugHub/secrets.example.h PlugHub/secrets.h
nano PlugHub/secrets.h
```

Uprav WIFI_SSID, WIFI_PASSWORD a PANDA_PASSWORD. Súbor secrets.h nezverejňuj. Predvolené heslo firmvér odmieta. Ak je Wi-Fi nesprávne, zariadenie čaká na spojenie; nastav správne údaje a znovu nahraj firmvér.

4. Build a upload (príklad ESP32-S3):

```bash
bash build.sh esp32:esp32:esp32s3 /dev/ttyACM0
```

Iné dosky:
- ESP32: esp32:esp32:esp32
- ESP32-S3: esp32:esp32:esp32s3
- ESP32-C3: esp32:esp32:esp32c3
- ESP32-C6: esp32:esp32:esp32c6

Názov portu môže byť /dev/ttyUSB0, /dev/ttyACM0 alebo COMx. Pri potrebe vyber konkrétny board FQBN z `arduino-cli board listall`. Na Windows spusti generátor `python ..\tools\embed_web.py` a príkazy `arduino-cli compile --fqbn esp32:esp32:esp32s3 --output-dir build PlugHub` a `arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32s3 --input-dir build PlugHub` z priečinka firmware.

5. Otvor Serial Monitor:

```bash
arduino-cli monitor -p /dev/ttyACM0 --config baudrate=115200
```

Po pripojení zobrazí IP hubu. Otvor `http://IP_ESP32/`, prihlás sa admin + PANDA_PASSWORD.

Nastavenia sa uchovávajú v NVS pri reštarte; úplné vymazanie flash ich odstráni. Wi-Fi credential nie je v UI – mení sa prebuildovaním firmvéru. Rovnako zatiaľ nie je HTTPS ani OTA.

### Voliteľná priama Tuya 3.4/3.5 na ESP32 (experimentálne)

Použitá externá knižnica: https://github.com/F1chter/LynkTuyaLocal (MIT). Ide o mladú knižnicu a nie je otestovaná s týmto firmvérom. Nainštaluj ju do Arduino sketchbook libraries, napr. prostredníctvom ZIP v Arduino IDE alebo:

```bash
mkdir -p ~/Arduino/libraries
git clone https://github.com/F1chter/LynkTuyaLocal.git ~/Arduino/libraries/LynkTuyaLocal
```

Ak máš iný Arduino sketchbook, použi jeho libraries adresár (pozri `arduino-cli config dump`). V secrets.h nastav PANDA_ENABLE_TUYA na 1. Znova skompiluj a nahraj. Tuya bude v zozname konektorov. Knižnica vyžaduje 16-bajtový Local Key a podporuje 3.4/3.5; pre zmenu stavu musí mať ESP32 správny čas z NTP. Pre offline sieť nakonfiguruj vlastný lokálny NTP host v NTP_HOST. Tuya 3.1–3.3 alebo nekompatibilné modely ovládaj cez Linux/Docker hub a Bridge.

Pri chybe kompilácie optional Tuya vypni; lokálne HTTP konektory tým zostanú dostupné.

## 4. Pridávanie zásuviek

Prvé spustenie: Pridať zásuvku → Simulácia → názov. Otestuj ON/OFF bez hardvéru. Potom pridaj reálnu zásuvku:

- **Shelly Gen1:** IP, kanál 0, prípadne lokálne údaje.
- **Shelly Plus/Pro/Gen3+:** IP, kanál 0. Na ESP32 je podporovaný iba Basic auth, nie Digest; pri zabezpečenom Shelly Gen2+ použi Linux hub cez Bridge. Neodstraňuj autentifikáciu, ak je potrebná.
- **Tasmota:** IP, kanál 1, voliteľný používateľ/heslo (HTTP).
- **Tuya / Smart Life:** Zásuvka musí byť už spárovaná a podporovať lokálny protokol. Nájdi jej IP, verziu, local key a ID cez TinyTuya. Niektoré zariadenia potrebujú odlišný DPS než 1. Cloud-only zariadenia a Zigbee zásuvky nie sú týmto priamym driverom podporované.

Na Linuxe po inštalácii TinyTuya:

```bash
.venv/bin/python -m tinytuya scan
.venv/bin/python -m tinytuya wizard
```

Wizard spravidla vyžaduje vlastný Tuya Developer Cloud projekt a prepojený Smart Life účet, podľa platných podmienok Tuya. Výsledné súbory môžu obsahovať citlivé kľúče. Neukladaj ich do Git repozitára. Ak zariadenie znovu spáruješ, Local Key sa môže zmeniť.
Dokumentácia: https://github.com/jasonacox/tinytuya

- **Home Assistant:** IP:8123, napr. 192.168.1.50:8123, entita switch.zasuvka, long-lived access token. Voliteľné; HA nemusí byť nainštalovaný, pokiaľ nepotrebuješ tento konektor.
- **Homey Pro:** lokálna IP, ID zariadenia s capability onoff a lokálny API kľúč s príslušnými právami. Použi API kľúč v Homey Web App (Settings / API Keys, podľa verzie), ID z nástroja https://tools.developer.homey.app/. Homey Cloud bez lokálneho Pro nie je podporovaný.
- **Bridge:** Na prvom hube pridaj zásuvku; na karte stlač ID a skopíruj ho. Na druhom hube pridaj Bridge, zadaj IP:port prvého hubu, interné ID a jeho heslo PANDA_PASSWORD. Nevytváraj cykly (hub A -> B -> A).

Nevkladaj http:// do adresy. Ovládače používajú IPv4 privátne adresy (10/8, 172.16/12, 192.168/16 alebo Tailscale 100.64/10). Linux pripúšťa aj loopback na testy. Odporúčam DHCP rezervácie. Niektoré Tuya zásuvky umožňujú len jedno lokálne spojenie naraz; pri chybe ukonči ostatných lokálnych klientov.

## 5. Integrácia do vlastnej aplikácie (Rust alebo iného jazyka)

Všetky varianty implementujú rovnaký formát API. Použi Authorization Basic admin:heslo alebo Bearer heslo hubu. Pri zápise musí byť X-Panda-Request: 1. Nezabudni, že HTTP na LAN nie je šifrované.

| Metóda | Cesta | Význam |
|---|---|---|
| GET | /api/info | platforma a dostupné konektory |
| GET | /api/devices | zoznam bez citlivých údajov |
| POST | /api/devices | pridanie zariadenia |
| GET | /api/devices/{id}/state | overenie stavu |
| POST | /api/devices/{id}/state | nastavenie stavu, JSON {"on":true} alebo {"on":false} |
| DELETE | /api/devices/{id} | odstránenie záznamu, nie vypnutie zásuvky |

Príklad Linux hubu (ESP32 port 80):

```bash
export HUB_URL=http://192.168.1.30:8080
read -rsp 'Heslo hubu: ' HUB_PASSWORD; echo
curl -u "admin:$HUB_PASSWORD" "$HUB_URL/api/info"
curl -u "admin:$HUB_PASSWORD" "$HUB_URL/api/devices"
curl -u "admin:$HUB_PASSWORD" -H 'X-Panda-Request: 1' -H 'Content-Type: application/json' \
  -X POST "$HUB_URL/api/devices" -d '{"name":"Test","room":"Pracovňa","provider":"demo"}'
# Použi ID z predchádzajúceho výsledku:
ID=VLOZ_ID
curl -u "admin:$HUB_PASSWORD" -H 'X-Panda-Request: 1' -H 'Content-Type: application/json' \
  -X POST "$HUB_URL/api/devices/$ID/state" -d '{"on":true}'
unset HUB_PASSWORD
```

Odpoveď: `{"online":true,"on":true}`, prípadne watts v jednotke W. Pri chybe 502 je online:false a on:null. HTTP 409 znamená, že zásuvka nepotvrdila požadovaný stav. Klient nemá slepo prepnúť UI, ale rešpektovať vrátený stav.

Rust príklad (reqwest + serde_json s povoleným json feature, tokio):

```rust
async fn set_plug(
    hub: &str, password: &str, id: &str, on: bool,
) -> Result<serde_json::Value, reqwest::Error> {
    reqwest::Client::new()
        .post(format!("{hub}/api/devices/{id}/state"))
        .bearer_auth(password)
        .header("X-Panda-Request", "1")
        .json(&serde_json::json!({"on": on}))
        .send().await?
        .error_for_status()?
        .json().await
}
```

Pre bezpečný vzdialený prístup použi VPN (napr. Tailscale na Raspberry Pi) alebo autentifikovaný HTTPS reverse proxy na vlastnej infraštruktúre. API kľúče neukladaj do distribuovaného frontend JavaScriptu. Backend môže používať vlastný credential store.

## 6. Bezpečnosť a hranice MVP

- Hub nemá HTTPS, multiuser účty, certifikáciu ani bezpečnostný audit. Nepublikuj HTTP port priamo na internet. Použi izolovanú IoT sieť a silné heslo; na ESP32 sú kľúče v NVS bez šifrovania, v Linuxe v lokálnom súbore.
- Tokeny existujúcich služieb musia byť obmedzené na potrebné práva. Bridge používa rovnaké heslo ako vzdialený hub, preto ho zveruj iba vlastným zariadeniam.
- Aplikácia neponúka párovanie po Bluetooth ani univerzálnu kompatibilitu so všetkými značkami. Google Home API ani Google Matter Bridge tu nie sú implementované.
- Nepoužívaj tento prototyp na životne dôležité alebo nebezpečné zariadenia (napr. kritické kúrenie, medicínske prístroje). Na zásuvkách dodrž ich elektrické parametre. Nie je potrebné otvárať ani upravovať 230 V hardvér.
- Pred nasadením sa odporúča otestovať reálne ovládanie každej zásuvky vrátane obnovy po výpadku.

## 7. Testy a stav dodávky

```bash
python3 -m unittest discover -s tests -v
node --check web/app.js
```

Zrealizované: sedem automatických Python testov (autentifikácia, CSRF, pridávanie/mazanie, stav a perzistencia, chybový stav, mock HTTP konektory, reálny lokálny bridge, mock TinyTuya; niektoré testy kombinujú viac kontrol). JavaScript prešiel syntaktickou kontrolou. Kód pre ESP32 nebol skompilovaný, Docker image nebol postavený, lebo v pracovnom prostredí nebol Arduino CLI/SDK ani Docker. Prehliadačový smoke test je pribalený, ale lokálny Chromium v pracovnom prostredí nebolo možné spustiť. Skutočné fyzické zásuvky neboli dostupné. Nenasadzuj ako hotový produkčný produkt bez hardvérového overenia.

Voliteľný UI test na vlastnom počítači (Playwright + Chromium):
```bash
pip install playwright
PYTHONPATH=. CHROMIUM=/usr/bin/chromium python3 tests/ui_smoke.py
```

## Zdroje protokolov

- TinyTuya: https://github.com/jasonacox/tinytuya
- LynkTuyaLocal: https://github.com/F1chter/LynkTuyaLocal
- Shelly: https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch/
- Tasmota: https://tasmota.github.io/docs/Commands/
- Home Assistant: https://developers.home-assistant.io/docs/api/rest/
- Homey Web API: https://api.developer.homey.app/
- Arduino-ESP32: https://docs.espressif.com/projects/arduino-esp32/
