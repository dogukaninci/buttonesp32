/*
 * ButtonBot - ESP8266 (NodeMCU/D1 Mini) veya ESP32 + SG90 servo, web üzerinden buton basma / aç-kapa
 * Model: https://makerworld.com/models/451683 (ButtonBot by Rexstuff)
 *
 * Özellikler
 *  - Web arayüzü: AÇ / KAPAT / TOGGLE / BAS butonları, durum göstergesi
 *  - REST API: /api/press /api/on /api/off /api/toggle /api/state /api/config
 *  - Ayarlar (boşta açısı, basma açısı, basılı tutma süresi) web'den değiştirilir, EEPROM'a kaydedilir
 *  - Servo hareketten sonra detach edilir: titreme ve boşta akım çekmesi olmaz
 *  - Açılışta servo boşta (idle) konumuna gider
 *  - WiFi bağlanamazsa "ButtonBot-Setup" AP'si açar (şifre: buttonbot)
 *  - mDNS: http://buttonbot.local
 *  - Ev dışından kontrol: MQTT (broker.hivemq.com veya EMQX Cloud Serverless) + GitHub Pages'teki docs/index.html
 *    Komut konusu:  buttonbot/<DEVICE_ID>/cmd    (on | off | toggle | press | press:1500 | sync)
 *    Durum konusu:  buttonbot/<DEVICE_ID>/state  (retained JSON)
 *    Çevrimiçi:     buttonbot/<DEVICE_ID>/online (retained "1"/"0")
 *    secrets.h içinde MQTT_HOST tanımlı değilse MQTT kapalı kalır, sadece yerel arayüz çalışır.
 *
 * Bağlantı (NodeMCU): Servo kırmızı -> Vin, kahverengi -> GND, turuncu -> D1
 */

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  #include <ESP8266mDNS.h>
  #include <Servo.h>
  typedef ESP8266WebServer WebServerT;
#else
  #include <WiFi.h>
  #include <WebServer.h>
  #include <ESPmDNS.h>
  #include <ESP32Servo.h>
  typedef WebServer WebServerT;
#endif
#include <EEPROM.h>

#include "secrets.h"   // WIFI_SSID, WIFI_PASS, MQTT_*  (secrets.example.h'yi secrets.h olarak kopyala)

#if defined(MQTT_HOST)
  #define USE_MQTT 1
  #include <WiFiClientSecure.h>
  #include <PubSubClient.h>    // Library Manager: "PubSubClient" (Nick O'Leary)
  #ifndef MQTT_PORT
    #define MQTT_PORT 8883
  #endif
  #ifndef DEVICE_ID
    #define DEVICE_ID "buttonbot"
  #endif
  WiFiClientSecure tlsClient;
  PubSubClient mqtt(tlsClient);
  const String TOPIC_BASE   = String("buttonbot/") + DEVICE_ID;
  const String TOPIC_CMD    = TOPIC_BASE + "/cmd";
  const String TOPIC_STATE  = TOPIC_BASE + "/state";
  const String TOPIC_ONLINE = TOPIC_BASE + "/online";
#endif

// ---------- Donanım ----------
#if defined(ESP8266)
  #define SERVO_PIN D1        // NodeMCU / D1 Mini (ESP8266): D1 = GPIO5
#else
  #define SERVO_PIN 18        // ESP32 DevKit: GPIO18
#endif
#define SERVO_MIN_US 500      // SG90 için tipik
#define SERVO_MAX_US 2400

// ---------- Varsayılan ayarlar ----------
struct Config {
  int restAngle  = 0;    // boşta konum (dişlinin bir uç noktası)
  int pressAngle = 70;   // butona basılan konum – montajdan sonra test ederek ayarla
  int holdMs     = 300;  // basılı tutma süresi
  int moveMs     = 350;  // servonun hedefe varması için beklenen süre
};

Config cfg;
WebServerT server(80);
Servo servo;

// Fiziksel buton toggle tipi olduğu için durum yazılımda tutulur
bool switchState = false;

// ---------- Bloklamayan basma state machine ----------
enum PressPhase { IDLE, GOING_DOWN, HOLDING, GOING_UP };
PressPhase phase = IDLE;
unsigned long phaseStart = 0;
int pendingPresses = 0;
int currentHoldMs = 0;

void servoWrite(int angle) {
  if (!servo.attached()) servo.attach(SERVO_PIN, SERVO_MIN_US, SERVO_MAX_US);
  servo.write(constrain(angle, 0, 180));
}

void servoRelease() {
  if (servo.attached()) servo.detach();
}

void queuePress(int holdMs = -1) {
  currentHoldMs = holdMs > 0 ? holdMs : cfg.holdMs;
  pendingPresses++;
}

void updatePress() {
  unsigned long now = millis();
  switch (phase) {
    case IDLE:
      if (pendingPresses > 0) {
        pendingPresses--;
        servoWrite(cfg.pressAngle);
        phase = GOING_DOWN;
        phaseStart = now;
      }
      break;
    case GOING_DOWN:
      if (now - phaseStart >= (unsigned long)cfg.moveMs) {
        phase = HOLDING;
        phaseStart = now;
      }
      break;
    case HOLDING:
      if (now - phaseStart >= (unsigned long)currentHoldMs) {
        servoWrite(cfg.restAngle);
        phase = GOING_UP;
        phaseStart = now;
      }
      break;
    case GOING_UP:
      if (now - phaseStart >= (unsigned long)cfg.moveMs) {
        servoRelease();
        phase = IDLE;
      }
      break;
  }
}

// ---------- Ayarlar (EEPROM) ----------
struct Stored {
  uint32_t magic;
  Config cfg;
  bool state;
};
const uint32_t MAGIC = 0xB077B077;

void loadConfig() {
  EEPROM.begin(sizeof(Stored));
  Stored st;
  EEPROM.get(0, st);
  if (st.magic == MAGIC) {
    cfg = st.cfg;
    switchState = st.state;
  }
}

void persist() {
  Stored st{MAGIC, cfg, switchState};
  EEPROM.put(0, st);
  EEPROM.commit();
}

void saveConfig() { persist(); }
void saveState()  { persist(); }

// ---------- JSON yardımcıları ----------
String stateJson() {
  String s = "{";
  s += "\"state\":\"" + String(switchState ? "on" : "off") + "\",";
  s += "\"busy\":" + String((phase != IDLE || pendingPresses > 0) ? "true" : "false") + ",";
  s += "\"rest\":" + String(cfg.restAngle) + ",";
  s += "\"press\":" + String(cfg.pressAngle) + ",";
  s += "\"hold\":" + String(cfg.holdMs) + ",";
  s += "\"move\":" + String(cfg.moveMs) + ",";
  s += "\"ip\":\"" + (WiFi.getMode() == WIFI_AP ? WiFi.softAPIP().toString() : WiFi.localIP().toString()) + "\",";
  s += "\"rssi\":" + String(WiFi.RSSI());
  s += "}";
  return s;
}

void sendState() {
  server.send(200, "application/json", stateJson());
}

// ---------- Web arayüzü ----------
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="tr"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ButtonBot</title>
<style>
 body{font-family:system-ui,sans-serif;background:#111;color:#eee;margin:0;padding:20px;max-width:420px;margin:auto}
 h1{font-size:22px;margin:0 0 16px}
 .state{font-size:18px;padding:14px;border-radius:12px;background:#222;margin-bottom:16px;text-align:center}
 .on{color:#4ade80}.off{color:#f87171}
 .grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
 button{font-size:17px;padding:16px;border:0;border-radius:12px;cursor:pointer;color:#fff}
 .b-on{background:#16a34a}.b-off{background:#dc2626}.b-tg{background:#2563eb}.b-pr{background:#525252}
 button:disabled{opacity:.5}
 details{margin-top:20px;background:#1b1b1b;border-radius:12px;padding:12px}
 label{display:flex;justify-content:space-between;align-items:center;margin:10px 0}
 input[type=number]{width:80px;padding:6px;border-radius:6px;border:1px solid #444;background:#222;color:#eee}
 .small{font-size:12px;color:#888;margin-top:12px}
</style></head><body>
<h1>ButtonBot</h1>
<div class="state" id="st">Durum: ...</div>
<div class="grid">
 <button class="b-on" onclick="api('on')">AÇ</button>
 <button class="b-off" onclick="api('off')">KAPAT</button>
 <button class="b-tg" onclick="api('toggle')">TOGGLE</button>
 <button class="b-pr" onclick="api('press')">SADECE BAS</button>
</div>
<details><summary>Ayarlar</summary>
 <label>Boşta açısı <input id="rest" type="number" min="0" max="180"></label>
 <label>Basma açısı <input id="press" type="number" min="0" max="180"></label>
 <label>Basılı tutma (ms) <input id="hold" type="number" min="50" max="5000"></label>
 <label>Hareket süresi (ms) <input id="move" type="number" min="100" max="2000"></label>
 <div class="grid">
  <button class="b-pr" onclick="test('rest')">Boşta konuma git</button>
  <button class="b-pr" onclick="test('press')">Basma konumuna git</button>
 </div><br>
 <button class="b-tg" style="width:100%" onclick="save()">Kaydet</button>
 <br><br>
 <button class="b-pr" style="width:100%" onclick="sync()">Durumu düzelt (basmadan ters çevir)</button>
</details>
<div class="small" id="info"></div>
<script>
async function api(p,opt){const r=await fetch('/api/'+p,opt);render(await r.json());}
function render(j){
 const st=document.getElementById('st');
 st.innerHTML='Durum: <b class="'+j.state+'">'+(j.state=='on'?'AÇIK':'KAPALI')+'</b>'+(j.busy?' (çalışıyor...)':'');
 document.getElementById('info').textContent='IP '+j.ip+' · RSSI '+j.rssi+' dBm';
 for(const k of ['rest','press','hold','move']){const e=document.getElementById(k);if(document.activeElement!==e)e.value=j[k];}
}
function v(k){return document.getElementById(k).value}
function save(){api('config?rest='+v('rest')+'&press='+v('press')+'&hold='+v('hold')+'&move='+v('move'),{method:'POST'})}
function test(k){api('angle?value='+v(k),{method:'POST'})}
function sync(){api('sync',{method:'POST'})}
api('state');setInterval(()=>api('state'),3000);
</script></body></html>
)rawliteral";

// ---------- Komutlar (web ve MQTT ortak) ----------
void publishState();

// Geçerli komut işlendiyse true döner
bool runCommand(String cmd) {
  cmd.trim();
  cmd.toLowerCase();
  if (cmd == "on") {
    if (!switchState) { queuePress(); switchState = true; saveState(); }
  } else if (cmd == "off") {
    if (switchState) { queuePress(); switchState = false; saveState(); }
  } else if (cmd == "toggle") {
    queuePress(); switchState = !switchState; saveState();
  } else if (cmd == "press") {
    queuePress();
  } else if (cmd.startsWith("press:")) {
    // Durumu değiştirmeden uzun basma, ör. "press:1500"
    queuePress(constrain(cmd.substring(6).toInt(), 50, 10000));
  } else if (cmd == "sync") {
    // Fiziksel cihaz yazılımdaki durumla uyuşmazsa: basmadan durumu ters çevir
    switchState = !switchState; saveState();
  } else {
    return false;
  }
  publishState();
  return true;
}

// ---------- HTTP handler'lar ----------
void handleOn()     { runCommand("on");     sendState(); }
void handleOff()    { runCommand("off");    sendState(); }
void handleToggle() { runCommand("toggle"); sendState(); }
void handleSync()   { runCommand("sync");   sendState(); }

void handlePress() {
  if (server.hasArg("hold")) runCommand("press:" + server.arg("hold"));
  else runCommand("press");
  sendState();
}

void handleConfig() {
  if (server.hasArg("rest"))  cfg.restAngle  = constrain(server.arg("rest").toInt(), 0, 180);
  if (server.hasArg("press")) cfg.pressAngle = constrain(server.arg("press").toInt(), 0, 180);
  if (server.hasArg("hold"))  cfg.holdMs     = constrain(server.arg("hold").toInt(), 50, 5000);
  if (server.hasArg("move"))  cfg.moveMs     = constrain(server.arg("move").toInt(), 100, 2000);
  saveConfig();
  if (phase == IDLE) { servoWrite(cfg.restAngle); delay(cfg.moveMs); servoRelease(); }
  publishState();
  sendState();
}

void handleAngle() {
  // Kalibrasyon: servoyu verilen açıya götür (kaydetmez)
  if (phase != IDLE) { server.send(409, "application/json", "{\"error\":\"busy\"}"); return; }
  int a = constrain(server.arg("value").toInt(), 0, 180);
  servoWrite(a);
  delay(cfg.moveMs);
  servoRelease();
  sendState();
}

void setupRoutes() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/state",  HTTP_GET, sendState);
  server.on("/api/on",     handleOn);
  server.on("/api/off",    handleOff);
  server.on("/api/toggle", handleToggle);
  server.on("/api/press",  handlePress);
  server.on("/api/sync",   handleSync);
  server.on("/api/config", handleConfig);
  server.on("/api/angle",  handleAngle);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
}

// ---------- WiFi ----------
void setupWiFi() {
  WiFi.mode(WIFI_STA);
#if defined(ESP8266)
  WiFi.hostname("buttonbot");
#else
  WiFi.setHostname("buttonbot");
#endif
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi'ye bağlanılıyor");
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("Bağlandı: http://%s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("Bağlanamadı, AP modu: ButtonBot-Setup / buttonbot -> http://192.168.4.1");
    WiFi.mode(WIFI_AP);
    WiFi.softAP("ButtonBot-Setup", "buttonbot");
  }
  if (MDNS.begin("buttonbot")) MDNS.addService("http", "tcp", 80);
}

// ---------- MQTT ----------
#if defined(USE_MQTT)
void onMqttMessage(char* topic, byte* payload, unsigned int len) {
  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  Serial.printf("MQTT komut: %s\n", msg.c_str());
  if (!runCommand(msg)) Serial.println("Bilinmeyen komut");
}

String chipIdHex() {
#if defined(ESP8266)
  return String(ESP.getChipId(), HEX);
#else
  return String((uint32_t)ESP.getEfuseMac(), HEX);
#endif
}

void mqttConnect() {
  static unsigned long lastTry = 0;
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED) return;
  if (lastTry != 0 && millis() - lastTry < 10000) return;
  lastTry = millis();

  String clientId = String("buttonbot-") + DEVICE_ID + "-" + chipIdHex();
  Serial.print("MQTT'ye bağlanılıyor... ");
  // Son vasiyet: bağlantı koparsa sunucu "0" yayınlar
#if defined(MQTT_USER)
  bool ok = mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASS, TOPIC_ONLINE.c_str(), 1, true, "0");
#else
  // Şifresiz public broker (ör. broker.hivemq.com)
  bool ok = mqtt.connect(clientId.c_str(), TOPIC_ONLINE.c_str(), 1, true, "0");
#endif
  if (ok) {
    Serial.println("bağlandı");
    mqtt.subscribe(TOPIC_CMD.c_str(), 1);
    mqtt.publish(TOPIC_ONLINE.c_str(), "1", true);
    publishState();
  } else {
    Serial.printf("başarısız, kod %d (10 sn sonra tekrar)\n", mqtt.state());
  }
}

void setupMqtt() {
  tlsClient.setInsecure();   // Sertifika doğrulaması yok; trafik yine de şifreli
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(30);
}
#endif

void publishState() {
#if defined(USE_MQTT)
  if (mqtt.connected()) mqtt.publish(TOPIC_STATE.c_str(), stateJson().c_str(), true);
#endif
}

// ---------- Ana akış ----------
void setup() {
  Serial.begin(115200);
  delay(200);

#if !defined(ESP8266)
  ESP32PWM::allocateTimer(0);
  servo.setPeriodHertz(50);
#endif

  loadConfig();

  // Açılışta boşta konumuna dön
  servoWrite(cfg.restAngle);
  delay(600);
  servoRelease();

  setupWiFi();
  setupRoutes();
  server.begin();
#if defined(USE_MQTT)
  setupMqtt();
#endif
}

void loop() {
  server.handleClient();
  updatePress();
#if defined(ESP8266)
  MDNS.update();
#endif

#if defined(USE_MQTT)
  mqttConnect();
  mqtt.loop();
#endif

  // Basma bitince (busy -> false) durumu yayınla
  static bool lastBusy = false;
  bool busy = (phase != IDLE || pendingPresses > 0);
  if (busy != lastBusy) { lastBusy = busy; publishState(); }

  // STA modunda bağlantı koparsa yeniden dene
  static unsigned long lastCheck = 0;
  if (WiFi.getMode() == WIFI_STA && millis() - lastCheck > 10000) {
    lastCheck = millis();
    if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
  }
}
