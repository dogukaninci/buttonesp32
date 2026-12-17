// Bu dosyayı "secrets.h" olarak kopyala ve kendi bilgilerini yaz.
// secrets.h .gitignore'da, GitHub'a gitmez.
#pragma once

#define WIFI_SSID "WiFi_Adin"
#define WIFI_PASS "WiFi_Sifren"

// ---- Ev dışından kontrol (MQTT) ----
// Kullanmak için aşağıdaki satırların başındaki // işaretlerini kaldır.
// EMQX Cloud Serverless (ücretsiz): Overview'daki adresi MQTT_HOST'a yaz,
// Access Control -> Authentication'da oluşturduğun kullanıcıyı MQTT_USER / MQTT_PASS'a yaz.
// DEVICE_ID: web sayfasında da aynısını gireceksin.

// #define MQTT_HOST "xxxxxxxx.ala.eu-central-1.emqxsl.com"
// #define MQTT_PORT 8883
// #define MQTT_USER "buttonbot"
// #define MQTT_PASS "MQTT_Sifren"
// #define DEVICE_ID "evim"
