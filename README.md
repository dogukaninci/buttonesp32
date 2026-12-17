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

Kart bir MQTT sunucusuna bağlanır, `docs/index.html` sayfası (GitHub Pages) da aynı sunucuya
tarayıcıdan bağlanıp komut gönderir. Mobil veriyle de çalışır.

**Varsayılan: HiveMQ public broker (`broker.hivemq.com`).** Hesap ve şifre gerekmez.
Paylaşımlı bir sunucudur: konu adını bilen herkes komut gönderebilir, ara sıra yoğunluktan bağlantı reddedebilir.
Bu yüzden `DEVICE_ID` uzun ve rastgele olsun, kimseyle paylaşma.

1. Arduino IDE → Library Manager → **PubSubClient** (Nick O'Leary) kur.
2. `secrets.h` içine ekle (MQTT_USER / MQTT_PASS yazma):
   ```cpp
   #define MQTT_HOST "broker.hivemq.com"
   #define MQTT_PORT 8883
   #define DEVICE_ID "uzun-rastgele-bir-kimlik"
   ```
   Yükle. Serial Monitor'de `MQTT'ye bağlanılıyor... bağlandı` görmelisin.
3. GitHub'da repo → **Settings → Pages** → Source **Deploy from a branch**, Branch **main**, klasör **/docs** → Save.
   Sayfa `https://dogukaninci.github.io/buttonesp32/` adresinde açılır.
   (Ücretsiz hesapta Pages için repo public olmalı. Repoda şifre veya DEVICE_ID yok.)
4. Sayfada **Bağlantı ayarları**: sunucu `broker.hivemq.com`, port `8884`, kullanıcı ve şifre boş,
   cihaz kimliği = `DEVICE_ID` → **Kaydet ve bağlan**. "Cihaz çevrimiçi" yazınca butonlar çalışır.

**Şifreli alternatif: EMQX Cloud Serverless** (ücretsiz). `secrets.h`'ye adresi, `MQTT_PORT 8883`,
`MQTT_USER`, `MQTT_PASS` yaz; sayfada port `8084` ve kullanıcı/şifreyi gir.

MQTT konuları: `buttonbot/<DEVICE_ID>/cmd` (on, off, toggle, press, press:1500, sync),
`buttonbot/<DEVICE_ID>/state` (retained JSON), `buttonbot/<DEVICE_ID>/online` (retained 1/0).

Kalibrasyon ayarları sadece yerel arayüzden (`http://<kartın IP'si>`) yapılır.
