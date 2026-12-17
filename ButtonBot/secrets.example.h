// Bu dosyayı "secrets.h" olarak kopyala ve kendi bilgilerini yaz.
// secrets.h .gitignore'da, GitHub'a gitmez.
#pragma once

#define WIFI_SSID "WiFi_Adin"
#define WIFI_PASS "WiFi_Sifren"

// ---- Ev dışından kontrol (MQTT) ----
// Kullanmak için ilgili satırların başındaki // işaretlerini kaldır.
//
// A) HiveMQ public broker (hesap yok, şifre yok):
//    Konu adını bilen herkes komut gönderebilir. DEVICE_ID uzun ve tahmin edilemez olsun,
//    kimseyle paylaşma. MQTT_USER / MQTT_PASS satırlarını yazma.
// #define MQTT_HOST "broker.hivemq.com"
// #define MQTT_PORT 8883
// #define DEVICE_ID "uzun-rastgele-bir-kimlik-yaz"
//
// B) EMQX Cloud Serverless (kullanıcı adı + şifre ile korunur):
// #define MQTT_HOST "xxxxxxxx.ala.eu-central-1.emqxsl.com"
// #define MQTT_PORT 8883
// #define MQTT_USER "buttonbot"
// #define MQTT_PASS "MQTT_Sifren"
// #define DEVICE_ID "evim"
