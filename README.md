# ButtonBot (ESP8266 NodeMCU / ESP32, Arduino)

[ButtonBot](https://makerworld.com/models/451683) (MakerWorld, Rexstuff) gövdesi için ESP8266 (NodeMCU, D1 Mini) veya ESP32 + SG90 servo Arduino sketch'i. Kart tipi derlemede otomatik seçilir.
Butona web arayüzünden veya REST API'den basar, aç/kapa durumunu takip eder.

## Bağlantı

| Servo kablosu | NodeMCU / D1 Mini (ESP8266) | ESP32 DevKit |
|---|---|---|
| Kırmızı (V+) | Vin / 5V | VIN / 5V |
| Kahverengi (GND) | GND | GND |
| Turuncu (sinyal) | D1 (GPIO5) | GPIO18 |

Pin `ButtonBot/ButtonBot.ino` içindeki `SERVO_PIN` ile değiştirilebilir.

USB adaptör en az 500 mA olmalı.

## Kurulum (Arduino IDE)

1. **ESP8266 (NodeMCU):** Preferences → Additional Boards Manager URLs'e
   `https://arduino.esp8266.com/stable/package_esp8266com_index.json` ekle, Boards Manager'dan **esp8266** kur,
   kart olarak **NodeMCU 1.0 (ESP-12E Module)** seç. Ek kütüphane gerekmez.
2. **ESP32:** Boards Manager'dan **esp32 by Espressif** kur, Library Manager'dan **ESP32Servo** kur.
   Ev dışından kontrol kullanacaksan iki kart için de **PubSubClient** kütüphanesini kur (aşağıya bak).
3. `ButtonBot/secrets.example.h` dosyasını aynı klasörde `secrets.h` olarak kopyala, WiFi bilgilerini yaz.
4. `ButtonBot/ButtonBot.ino`.yu aç, yükle, Serial Monitor'ü 115200 baud ile aç.
5. Tarayıcıda `http://buttonbot.local` (veya seri monitörde yazan IP).
   WiFi'ye bağlanamazsa `ButtonBot-Setup` ağı açılır (şifre `buttonbot`), adres `http://192.168.4.1`.

## Kalibrasyon

Servo kornasını dişliye takmadan önce kartı bir kez çalıştır: servo **boşta açısına** (varsayılan 0°) gider.
Bu konumda dişliyi tak. Sonra web'de **Ayarlar** menüsünden "Basma konumuna git" ile açıyı artırarak
butona tam basan değeri bul ve **Kaydet**'e bas. Ayarlar kalıcıdır (EEPROM).

## API

| Endpoint | İşlev |
|---|---|
| `GET /api/state` | Durum + ayarlar (JSON) |
| `/api/on` | Kapalıysa basar, durumu AÇIK yapar |
| `/api/off` | Açıksa basar, durumu KAPALI yapar |
| `/api/toggle` | Her zaman basar, durumu ters çevirir |
| `/api/press?hold=1500` | Durumu değiştirmeden basar (opsiyonel uzun basma) |
| `POST /api/sync` | Basmadan durumu ters çevirir (fiziksel cihazla senkron bozulursa) |
| `POST /api/config?rest=0&press=70&hold=300&move=350` | Ayarları kaydeder |
| `POST /api/angle?value=45` | Kalibrasyon için servoyu açıya götürür |

Örnek: `curl http://buttonbot.local/api/toggle`

Not: Cihazın gerçek açık/kapalı durumu okunmuyor; ButtonBot sadece basar. Durum yazılımda tutulur.
Biri butona elle basarsa "Durumu düzelt" ile senkronla.

## Ev dışından kontrol (MQTT + GitHub Pages)

Kart, bulut bir MQTT sunucusuna bağlanır. `docs/index.html` sayfası (GitHub Pages) da aynı sunucuya
tarayıcıdan bağlanıp komut gönderir. Böylece mobil veriyle de çalışır. Şifreler repoya girmez:
kartta `secrets.h`, telefonda tarayıcının kendi hafızası.

1. **EMQX Cloud Serverless** (ücretsiz, kredi kartı gerekmez): emqx.com → Cloud → Serverless → **Start for free**.
   - Deployment oluştur (bölge: Frankfurt). *Overview*: adresi kopyala (ör. `xxxx.ala.eu-central-1.emqxsl.com`).
     Portlar: **8883** (kart, mqtts), **8084** (web sayfası, wss).
   - *Access Control → Authentication*: bir kullanıcı adı + şifre ekle.
   - HiveMQ Cloud Serverless da olur (portlar 8883 / 8884).
2. Arduino IDE → Library Manager → **PubSubClient** (Nick O'Leary) kur.
3. `secrets.h` içine ekle:
   ```cpp
   #define MQTT_HOST "xxxx.ala.eu-central-1.emqxsl.com"
   #define MQTT_PORT 8883
   #define MQTT_USER "kullanici"
   #define MQTT_PASS "sifre"
   #define DEVICE_ID "evim"
   ```
   Yükle. Serial Monitor'de `MQTT'ye bağlanılıyor... bağlandı` görmelisin.
4. GitHub'da repo → **Settings → Pages** → *Build and deployment*: Source **Deploy from a branch**,
   Branch **main**, klasör **/docs** → Save. Bir iki dakika sonra sayfa
   `https://dogukaninci.github.io/buttonesp32/` adresinde açılır.
   (Ücretsiz hesapta Pages için repo public olmalı. Repoda şifre yok, public yapmak güvenli.)
5. Sayfada **Bağlantı ayarları**'nı aç: adres, port (EMQX 8084), kullanıcı, şifre ve `DEVICE_ID`'yi gir → **Kaydet ve bağlan**.
   "Cihaz çevrimiçi" yazınca butonlar çalışır. Telefonda **Ana ekrana ekle** ile uygulama gibi kullanabilirsin.

MQTT konuları: `buttonbot/<DEVICE_ID>/cmd` (on, off, toggle, press, press:1500, sync),
`buttonbot/<DEVICE_ID>/state` (retained JSON), `buttonbot/<DEVICE_ID>/online` (retained 1/0).

Kalibrasyon ayarları güvenlik için sadece yerel arayüzden (`http://<kartın IP'si>`) yapılır.
