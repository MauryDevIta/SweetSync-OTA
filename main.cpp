/*
 * SweetSync ESP32-S3 — Lettore glicemia su TFT 2.8"
 * Display: TFT_eSPI (ILI9341 320x240)
 * Board:   Freenove ESP32-S3 WROOM
 *
 * Ottimizzazioni per la nuova board:
 *  - Interfaccia grafica a pieno schermo con font grandi
 *  - Colori del testo dinamici (Verde, Giallo, Rosso)
 *  - Utilizzo del LED RGB WS2812 integrato (GPIO 42) con Adafruit NeoPixel
 *  - Frecce di tendenza convertite in testo leggibile per i font TFT
 */

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <time.h>
#include <TFT_eSPI.h>
#include <Adafruit_NeoPixel.h>
#include <Wire.h>
#include <FT6336U.h>
#include <vector>
#include <Preferences.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <esp_task_wdt.h>
#include <esp_idf_version.h>
#include <esp_system.h>
#include <ArduinoOTA.h>
#include <esp_ota_ops.h>
#include <HTTPUpdate.h>
#include <mbedtls/sha1.h>

#define FIRMWARE_VERSION  3.2
// Sostituisci questo URL con il link Raw al tuo file update.json su GitHub
#define UPDATE_JSON_URL "https://raw.githubusercontent.com/MauryDevIta/SweetSync-OTA/refs/heads/main/versione.json"

// ─── LOGGING DI PRODUZIONE ───────────────────────────────────────────────────
#define DEBUG_LOGS 0
#if DEBUG_LOGS
  #define DBG_PRINT(x)      Serial.print(x)
  #define DBG_PRINTLN(x)    Serial.println(x)
  #define DBG_PRINTF(...)   Serial.printf(__VA_ARGS__)
#else
  #define DBG_PRINT(x)      do {} while (0)
  #define DBG_PRINTLN(x)    do {} while (0)
  #define DBG_PRINTF(...)   do {} while (0)
#endif

// ─── ROOT CA BUNDLE (TLS REALE) ──────────────────────────────────────────────
// Contiene: ISRG Root X1, GTS Root R1, GTS Root R4 (Nightscout) +
// DigiCert Global Root G2, USERTrust RSA Certification Authority (GitHub OTA)
static const char* ROOT_CA_BUNDLE = R"CA_BUNDLE(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIFVzCCAz+gAwIBAgINAgPlk28xsBNJiGuiFzANBgkqhkiG9w0BAQwFADBHMQsw
CQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEU
MBIGA1UEAxMLR1RTIFJvb3QgUjEwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAw
MDAwWjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZp
Y2VzIExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjEwggIiMA0GCSqGSIb3DQEBAQUA
A4ICDwAwggIKAoICAQC2EQKLHuOhd5s73L+UPreVp0A8of2C+X0yBoJx9vaMf/vo
27xqLpeXo4xL+Sv2sfnOhB2x+cWX3u+58qPpvBKJXqeqUqv4IyfLpLGcY9vXmX7w
Cl7raKb0xlpHDU0QM+NOsROjyBhsS+z8CZDfnWQpJSMHobTSPS5g4M/SCYe7zUjw
TcLCeoiKu7rPWRnWr4+wB7CeMfGCwcDfLqZtbBkOtdh+JhpFAz2weaSUKK0Pfybl
qAj+lug8aJRT7oM6iCsVlgmy4HqMLnXWnOunVmSPlk9orj2XwoSPwLxAwAtcvfaH
szVsrBhQf4TgTM2S0yDpM7xSma8ytSmzJSq0SPly4cpk9+aCEI3oncKKiPo4Zor8
Y/kB+Xj9e1x3+naH+uzfsQ55lVe0vSbv1gHR6xYKu44LtcXFilWr06zqkUspzBmk
MiVOKvFlRNACzqrOSbTqn3yDsEB750Orp2yjj32JgfpMpf/VjsPOS+C12LOORc92
wO1AK/1TD7Cn1TsNsYqiA94xrcx36m97PtbfkSIS5r762DL8EGMUUXLeXdYWk70p
aDPvOmbsB4om3xPXV2V4J95eSRQAogB/mqghtqmxlbCluQ0WEdrHbEg8QOB+DVrN
VjzRlwW5y0vtOUucxD/SVRNuJLDWcfr0wbrM7Rv1/oFB2ACYPTrIrnqYNxgFlQID
AQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4E
FgQU5K8rJnEaK0gnhS9SZizv8IkTcT4wDQYJKoZIhvcNAQEMBQADggIBAJ+qQibb
C5u+/x6Wki4+omVKapi6Ist9wTrYggoGxval3sBOh2Z5ofmmWJyq+bXmYOfg6LEe
QkEzCzc9zolwFcq1JKjPa7XSQCGYzyI0zzvFIoTgxQ6KfF2I5DUkzps+GlQebtuy
h6f88/qBVRRiClmpIgUxPoLW7ttXNLwzldMXG+gnoot7TiYaelpkttGsN/H9oPM4
7HLwEXWdyzRSjeZ2axfG34arJ45JK3VmgRAhpuo+9K4l/3wV3s6MJT/KYnAK9y8J
ZgfIPxz88NtFMN9iiMG1D53Dn0reWVlHxYciNuaCp+0KueIHoI17eko8cdLiA6Ef
MgfdG+RCzgwARWGAtQsgWSl4vflVy2PFPEz0tv/bal8xa5meLMFrUKTX5hgUvYU/
Z6tGn6D/Qqc6f1zLXbBwHSs09dR2CQzreExZBfMzQsNhFRAbd03OIozUhfJFfbdT
6u9AWpQKXCBfTkBdYiJ23//OYb2MI3jSNwLgjt7RETeJ9r/tSQdirpLsQBqvFAnZ
0E6yove+7u7Y/9waLd64NnHi/Hm3lCXRSHNboTXns5lndcEZOitHTtNCjv0xyBZm
2tIMPNuzjsmhDYAPexZ3FL//2wmUspO8IFgV6dtxQ/PeEMMA3KgqlbbC1j+Qa3bb
bP6MvPJwNQzcmRk13NfIRmPVNnGuV/u3gm3c
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICCTCCAY6gAwIBAgINAgPlwGjvYxqccpBQUjAKBggqhkjOPQQDAzBHMQswCQYD
VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG
A1UEAxMLR1RTIFJvb3QgUjQwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw
WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz
IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjQwdjAQBgcqhkjOPQIBBgUrgQQAIgNi
AATzdHOnaItgrkO4NcWBMHtLSZ37wWHO5t5GvWvVYRg1rkDdc/eJkTBa6zzuhXyi
QHY7qca4R9gq55KRanPpsXI5nymfopjTX15YhmUPoYRlBtHci8nHc8iMai/lxKvR
HYqjQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW
BBSATNbrdP9JNqPV2Py1PsVq8JQdjDAKBggqhkjOPQQDAwNpADBmAjEA6ED/g94D
9J+uHXqnLrmvT/aDHQ4thQEd0dlq7A/Cr8deVl5c1RxYIigL9zC2L7F8AjEA8GE8
p/SgguMh1YQdc4acLa/KNJvxn7kjNuK8YAOdgLOaVsjh4rsUecrNIdSUtUlD
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH
MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI
2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx
1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ
q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz
tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ
vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP
BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV
5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY
1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4
NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG
Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91
8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe
pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl
MrY=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIF3jCCA8agAwIBAgIQAf1tMPyjylGoG7xkDjUDLTANBgkqhkiG9w0BAQwFADCB
iDELMAkGA1UEBhMCVVMxEzARBgNVBAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0pl
cnNleSBDaXR5MR4wHAYDVQQKExVUaGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNV
BAMTJVVTRVJUcnVzdCBSU0EgQ2VydGlmaWNhdGlvbiBBdXRob3JpdHkwHhcNMTAw
MjAxMDAwMDAwWhcNMzgwMTE4MjM1OTU5WjCBiDELMAkGA1UEBhMCVVMxEzARBgNV
BAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNleSBDaXR5MR4wHAYDVQQKExVU
aGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMTJVVTRVJUcnVzdCBSU0EgQ2Vy
dGlmaWNhdGlvbiBBdXRob3JpdHkwggIiMA0GCSqGSIb3DQEBAQUAA4ICDwAwggIK
AoICAQCAEmUXNg7D2wiz0KxXDXbtzSfTTK1Qg2HiqiBNCS1kCdzOiZ/MPans9s/B
3PHTsdZ7NygRK0faOca8Ohm0X6a9fZ2jY0K2dvKpOyuR+OJv0OwWIJAJPuLodMkY
tJHUYmTbf6MG8YgYapAiPLz+E/CHFHv25B+O1ORRxhFnRghRy4YUVD+8M/5+bJz/
Fp0YvVGONaanZshyZ9shZrHUm3gDwFA66Mzw3LyeTP6vBZY1H1dat//O+T23LLb2
VN3I5xI6Ta5MirdcmrS3ID3KfyI0rn47aGYBROcBTkZTmzNg95S+UzeQc0PzMsNT
79uq/nROacdrjGCT3sTHDN/hMq7MkztReJVni+49Vv4M0GkPGw/zJSZrM233bkf6
c0Plfg6lZrEpfDKEY1WJxA3Bk1QwGROs0303p+tdOmw1XNtB1xLaqUkL39iAigmT
Yo61Zs8liM2EuLE/pDkP2QKe6xJMlXzzawWpXhaDzLhn4ugTncxbgtNMs+1b/97l
c6wjOy0AvzVVdAlJ2ElYGn+SNuZRkg7zJn0cTRe8yexDJtC/QV9AqURE9JnnV4ee
UB9XVKg+/XRjL7FQZQnmWEIuQxpMtPAlR1n6BB6T1CZGSlCBst6+eLf8ZxXhyVeE
Hg9j1uliutZfVS7qXMYoCAQlObgOK6nyTJccBz8NUvXt7y+CDwIDAQABo0IwQDAd
BgNVHQ4EFgQUU3m/WqorSs9UgOHYm8Cd8rIDZsswDgYDVR0PAQH/BAQDAgEGMA8G
A1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQEMBQADggIBAFzUfA3P9wF9QZllDHPF
Up/L+M+ZBn8b2kMVn54CVVeWFPFSPCeHlCjtHzoBN6J2/FNQwISbxmtOuowhT6KO
VWKR82kV2LyI48SqC/3vqOlLVSoGIG1VeCkZ7l8wXEskEVX/JJpuXior7gtNn3/3
ATiUFJVDBwn7YKnuHKsSjKCaXqeYalltiz8I+8jRRa8YFWSQEg9zKC7F4iRO/Fjs
8PRF/iKz6y+O0tlFYQXBl2+odnKPi4w2r78NBc5xjeambx9spnFixdjQg3IM8WcR
iQycE0xyNN+81XHfqnHd4blsjDwSXWXavVcStkNr/+XeTWYRUc+ZruwXtuhxkYze
Sf7dNXGiFSeUHM9h4ya7b6NnJSFd5t0dCy5oGzuCr+yDZ4XUmFF0sbmZgIn/f3gZ
XHlKYC6SQK5MNyosycdiyA5d9zZbyuAlJQG03RoHnHcAP9Dc1ew91Pq7P8yF1m9/
qS3fuQL39ZeatTXaw2ewh0qpKJ4jjv9cJ2vhsE/zB+4ALtRZh8tSQZXq9EfX7mRB
VXyNWQKV3WKdwrnuWih0hKWbt5DHDAff9Yk2dDLWKMGwsAvgnEzDHNb842m1R0aB
L6KCq9NjRHDEjf8tM7qtj3u1cIiuPhnPQCjY/MiQu12ZIvVS5ljFH4gxQ+6IHdfG
jjxDah2nGN59PRbxYvnKkKj9
-----END CERTIFICATE-----
)CA_BUNDLE";

// ─── AUDIO DIGITALE I2S (ES8311) ─────────────────────────────────────────────
#include "es8311.h"
#include "driver/i2s.h"

#define I2S_MCK 4
#define I2S_BCK 5
#define I2S_DINT 6
#define I2S_DOUT 8
#define I2S_WS 7
#define AP_ENABLE 1

bool audioHwActive = false;

static i2s_config_t getI2SConfig() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = 16000;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 128;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = true;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(4, 4, 0)
  cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
#endif
  return cfg;
}

static i2s_pin_config_t getI2SPinConfig() {
  i2s_pin_config_t pin_cfg = {
      .mck_io_num = I2S_MCK,
      .bck_io_num = I2S_BCK,
      .ws_io_num = I2S_WS,
      .data_out_num = I2S_DOUT,
      .data_in_num = I2S_DINT
  };
  return pin_cfg;
}

void setupAudio() {
  pinMode(AP_ENABLE, OUTPUT);
  digitalWrite(AP_ENABLE, HIGH); // Spento a riposo (amplificatore disabilitato)
  pinMode(I2S_MCK, OUTPUT);
  digitalWrite(I2S_MCK, LOW);

  // L'I2C (Wire) deve già essere stato avviato in setup(): metti subito ES8311 in power-down
  if (es8311_codec_sleep() == ESP_OK) {
    DBG_PRINTLN("[AUDIO] ES8311 sleep OK!");
  } else {
    Serial.println("[AUDIO] ES8311 sleep failed!");
  }
  audioHwActive = false;
}

void startAlarmAudio() {
  if (audioHwActive) return;

  digitalWrite(AP_ENABLE, HIGH); // Tieni l'ampli spento durante l'inizializzazione (zero pop)

  i2s_config_t i2s_config = getI2SConfig();
  i2s_pin_config_t pin_config = getI2SPinConfig();
  if (i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL) == ESP_OK) {
    i2s_set_pin(I2S_NUM_0, &pin_config);
  }

  if (es8311_codec_wakeup() == ESP_OK) {
    es8311_set_voice_mute(false);
  } else {
    Serial.println("[AUDIO] ES8311 wakeup failed!");
  }

  delay(25); // Breve assestamento DAC prima di abilitare l'amplificatore
  digitalWrite(AP_ENABLE, LOW);
  audioHwActive = true;
}

void stopAlarmAudio() {
  if (!audioHwActive) return;

  digitalWrite(AP_ENABLE, HIGH); // Spegni prima l'amplificatore FM8002E (zero pop)
  delay(20);

  es8311_codec_sleep();
  i2s_driver_uninstall(I2S_NUM_0);
  pinMode(I2S_MCK, OUTPUT);
  digitalWrite(I2S_MCK, LOW);
  audioHwActive = false;
}

void playBeepChunk(unsigned long elapsedMs) {
  if (!audioHwActive) {
    startAlarmAudio();
  }
  int sampleRate = 16000;
  static float phase = 0;
  size_t bytesWritten;
  
  int numSamples = (sampleRate * 40) / 1000; // 640 campioni (40ms)
  
  // Assicuriamoci che l'amplificatore sia acceso!
  digitalWrite(AP_ENABLE, LOW);
  
  // Alloca un buffer per inviare i dati tutti insieme (evita stuttering)
  int32_t* buf = (int32_t*)malloc(numSamples * sizeof(int32_t));
  if (!buf) return;
  
  for(int i = 0; i < numSamples; i++) {
    int16_t sample = 0;
    float currentMs = elapsedMs + ((float)i * 1000.0f / sampleRate);
    
    float freq = 0;
    float env = 0; // Inviluppo per il volume (dissolvenza)
    
    // Suono "Din-Don" stile dispositivo medico di fascia alta
    if (currentMs < 200) {
      freq = 1046.50; // Nota Do6
      env = 1.0f - (currentMs / 200.0f); // Fade out
    } else if (currentMs >= 250 && currentMs < 600) {
      freq = 1318.51; // Nota Mi6
      env = 1.0f - ((currentMs - 250) / 350.0f); // Fade out
    }
    
    if (freq > 0) {
      // Onda sinusoidale morbida (niente più ronzio "square wave")
      sample = (int16_t)(sin(phase) * 15000.0f * env); 
      phase += (2.0f * PI * freq) / sampleRate;
      if (phase > 2.0f * PI) phase -= 2.0f * PI;
    } else {
      phase = 0; // Reset della fase durante i silenzi
    }
    
    // Formato Stereo (Destro e Sinistro)
    buf[i] = (sample << 16) | (sample & 0xffff);
  }
  
  i2s_write(I2S_NUM_0, buf, numSamples * 4, &bytesWritten, portMAX_DELAY);
  free(buf);
}

void drawSettingsMenu(); // Forward declaration

// ─── IMPOSTAZIONI WIFI E API ──────────────────────────────────────────────────
const char* SERVER_URL_BASE = "https://nightcout.j-ray-pro.com/api/v1/entries.json";

#ifndef TFT_ORANGE
#define TFT_ORANGE 0xFDA0
#endif

const unsigned long POLL_SYNC_INTERVAL_MS     = 310000UL; // 5 min + 10s dal momento di ricezione
const unsigned long POLL_RETRY_INTERVAL_MS    = 25000UL;  // 25s retry se date non ancora aggiornato
const unsigned long POLL_FALLBACK_INTERVAL_MS = 300000UL; // 5 min dopo 3 retry falliti
const int           POLL_MAX_RETRIES          = 3;
const int HTTP_TIMEOUT_MS = 10000;

// ─── PIN E HARDWARE ───────────────────────────────────────────────────────────
#define LEDS_COUNT 1
#define LEDS_PIN   42   // Pin del LED WS2812 sul Freenove 2.8"
#define ALARM_PIN  14   // Pin per un eventuale buzzer/vibrazione esterno (Cambiato da 25 perché sul S3 il 25 non esiste!)

#define I2C_SDA 16
#define I2C_SCL 15
#define RST_N_PIN 18
#define INT_N_PIN 17
FT6336U ft6336u(I2C_SDA, I2C_SCL, RST_N_PIN, INT_N_PIN);

volatile bool touchIrqFlag = false;
void IRAM_ATTR onTouchISR() {
  touchIrqFlag = true;
}

#ifndef TFT_BL
#define TFT_BL 38 
#endif
#define BACKLIGHT_CHAN 0
#define BAT_ADC_PIN     9     // Pin ADC batteria Freenove (partitore 0.5)
#define BAT_DIVIDER_CAL 2.00f // Fattore di calibrazione partitore (tarabile col multimetro)
#define POWER_DIAG_LOG  1     // Imposta a 0 dopo i test col multimetro

// Soglie glicemia e Impostazioni
int GLUCOSE_YELLOW_THRESHOLD = 180;
int GLUCOSE_RED_HIGH         = 250;
int GLUCOSE_RED_LOW          = 70;
bool AUDIO_ENABLED           = true;
int POWER_MODE               = 1; // 0=Always On, 1=3 Min, 2=Sleep
bool inSettingsMenu          = false;
Preferences settingsPref;

void loadSettingsFromFlash() {
  settingsPref.begin("sweetsync", false);
  GLUCOSE_YELLOW_THRESHOLD = settingsPref.getInt("thr_yel", 180);
  GLUCOSE_RED_HIGH         = settingsPref.getInt("thr_hi", 250);
  GLUCOSE_RED_LOW          = settingsPref.getInt("thr_lo", 70);
  AUDIO_ENABLED            = settingsPref.getBool("aud_on", true);
  POWER_MODE               = settingsPref.getInt("pwr_mod", 1);
  settingsPref.end();
}

void saveSettingsToFlash() {
  settingsPref.begin("sweetsync", false);
  settingsPref.putInt("thr_yel", GLUCOSE_YELLOW_THRESHOLD);
  settingsPref.putInt("thr_hi", GLUCOSE_RED_HIGH);
  settingsPref.putInt("thr_lo", GLUCOSE_RED_LOW);
  settingsPref.putBool("aud_on", AUDIO_ENABLED);
  settingsPref.putInt("pwr_mod", POWER_MODE);
  settingsPref.end();
}

// Istanze hardware
TFT_eSPI tft = TFT_eSPI();
TFT_eSprite topSpr = TFT_eSprite(&tft); // Sprite per la barra superiore
TFT_eSprite gSpr = TFT_eSprite(&tft);   // Sprite per il grafico
bool spritesCreated = false;
Adafruit_NeoPixel strip(LEDS_COUNT, LEDS_PIN, NEO_GRB + NEO_KHZ800);

// ─── VARIABILI DI STATO E BURN-IN ─────────────────────────────────────────────
unsigned long lastPollTime = 0;
bool          firstRun     = true;

bool          screenIsOn = true;
int           currentBrightness = 255;
unsigned long snoozeEndTime = 0;
bool          needFullRedraw = false;

void redrawUI(); // Forward declaration

// Prevenzione Burn-in (Pixel Shifting)
int pixelOffsetX = 0;
int pixelOffsetY = 0;
unsigned long lastPixelShiftTime = 0;
int shiftState = 0;

// Privacy & Timeouts
bool privacyMode = false;
unsigned long lastTapTime = 0;
unsigned long touchPressStart = 0;  // Per long press privacy

// Offline Cache
bool isOfflineMode = false;

// Variabili di stato polling sincronizzato e client TLS persistente
unsigned long nextPollTimeMs   = 0;
int           pollRetryCount   = 0;
long long     lastSyncedDateMs = 0;
WiFiClientSecure nsSecureClient;

// Gestione frequenza CPU dinamica (80 MHz idle / 160 MHz sotto carico)
extern bool lanOtaActive;
extern bool inAPMode;
int cpuBoostDepth = 0;

void setCpuFast() {
  if (getCpuFrequencyMhz() != 160) setCpuFrequencyMhz(160);
}

void setCpuSlow() {
  if (!lanOtaActive && !inAPMode && cpuBoostDepth == 0 && getCpuFrequencyMhz() != 80) {
    setCpuFrequencyMhz(80);
  }
}

struct CpuBoostGuard {
  CpuBoostGuard()  { cpuBoostDepth++; setCpuFast(); }
  ~CpuBoostGuard() { if (cpuBoostDepth > 0) cpuBoostDepth--; setCpuSlow(); }
};

// Batteria & Night Mode
float  batteryVoltage    = 0.0f;
float  batteryPercent    = 0.0f;
bool   lowBattery        = false;
bool   isUsbConnected    = false;
bool   batteryInitialized = false;
bool   nightModeActive   = false;
unsigned long lastBatteryCheck = 0;
unsigned long lastScreenOffMs  = 0;
unsigned long lastNightCheck   = 0;
const int NIGHT_BRIGHTNESS = 15;   // ~6% di 255
const int BAT_BRIGHTNESS   = 125;  // ~49% a batteria
const int USB_BRIGHTNESS   = 180;  // Max ~71% sotto USB per non saturare il TP4054

int getNormalBrightness() { return isUsbConnected ? USB_BRIGHTNESS : BAT_BRIGHTNESS; }

void checkBattery(bool forceImmediate = false);
void turnScreenOff();
void turnScreenOn(int targetBrightness, bool doRedraw = true);

void applyPixelShift() {
  unsigned long now = millis();
  if (now - lastPixelShiftTime >= 900000UL) { // 15 Minuti
    lastPixelShiftTime = now;
    shiftState = (shiftState + 1) % 4;
    switch (shiftState) {
      case 0: pixelOffsetX = 0; pixelOffsetY = 0; break;
      case 1: pixelOffsetX = 1; pixelOffsetY = 0; break;
      case 2: pixelOffsetX = 1; pixelOffsetY = 1; break;
      case 3: pixelOffsetX = 0; pixelOffsetY = 1; break;
    }
    if (screenIsOn) redrawUI(); // Forza ridisegno con nuovo offset
  }
}

long long     lastReadingTimestampMs = 0;
int           lastGlucose   = 0;
bool          isStale       = false;
unsigned long lastAlarmToggle = 0;
bool          alarmState    = false;
int           lastStaticLedGlucose = -1;

String        lastPayload = "";
unsigned long lastTouchTime = 0;
bool          alarmWakeOverride = false; // Schermo forzato ON da allarme critico

// ─── MODEM SLEEP & SECURITY STATE ─────────────────────────────────────────────
bool          modemSleepActive = false;     // true = WiFi disconnesso intenzionalmente
unsigned long modemSleepStartMs = 0;        // Quando siamo entrati in sleep
unsigned long lastTouchDebounce = 0;
String        savedWifiSSID = "";           // Credenziali Wi-Fi in RAM per riconnessione affidabile
String        savedWifiPass = "";
String        savedNsToken  = "";           // Token Nightscout read-only da NVS (mai hardcoded)
bool          useApiSecretHeader = false;   // Fallback automatico se l'utente usa API_SECRET invece di ?token=

// Captive Portal protetto con timeout
String        apTempPass    = "";
unsigned long apModeStartMs = 0;
const unsigned long AP_TIMEOUT_MS = 5UL * 60000UL; // 5 minuti
bool          authError401  = false;               // true se Nightscout risponde HTTP 401

// ArduinoOTA On-Demand (finestra temporanea 5 min con OTP casuale)
bool          lanOtaActive  = false;
unsigned long lanOtaStartMs = 0;
String        lanOtaPin     = "";
const unsigned long LAN_OTA_WINDOW_MS = 5UL * 60000UL; // 5 minuti

void startLanOtaWindow();
void stopLanOta(bool returnToSettings = true);
void drawLanOtaScreen();


enum TimeFrame { TF_2H = 24, TF_6H = 72, TF_12H = 144, TF_24H = 288 };
TimeFrame currentTimeFrame = TF_2H;

#define MAX_HISTORY_POINTS 288
struct GlucosePoint {
  long long timestamp;
  int sgv;
};
GlucosePoint glucoseHistory[MAX_HISTORY_POINTS];
int historyCount = 0;
String latestDirection = "Flat";
int latestDelta = 0;

std::vector<long long> historyStack;
long long historyEndTimestampMs = 0; 

#define MAX_PREDICT_POINTS 48 // Fino a 4 ore di punti da 5 min
struct PredictPoint {
  long long timestamp;
  int sgv;
};
PredictPoint predictHistory[MAX_PREDICT_POINTS];
int predictCount = 0;

Preferences preferences;
WebServer server(80);
DNSServer dnsServer;
bool inAPMode = false;

void fetchGlucoseData(bool isScheduledPoll = false);
void redrawUI();
void drawTimeFrameButtons();
void drawSetupScreen();
void startAPMode();
bool connectOrSetupWiFi();
void syncNTP();

// ─── GESTIONE LED WS2812 ──────────────────────────────────────────────────────
void ledSetColor(uint8_t r, uint8_t g, uint8_t b) {
  strip.setPixelColor(0, strip.Color(r, g, b));
  strip.show();
}

void ledSetGlucoseColor(int glucose) {
  if (glucose < GLUCOSE_RED_LOW || glucose > GLUCOSE_RED_HIGH) {
    ledSetColor(255, 0, 0);   // ROSSO
  } else if (glucose > GLUCOSE_YELLOW_THRESHOLD) {
    ledSetColor(255, 128, 0); // ARANCIONE/GIALLO
  } else {
    ledSetColor(0, 255, 0);   // VERDE
  }
}

// ─── HELPER GRAFICI TFT ───────────────────────────────────────────────────────
String directionToText(const char* dir) {
  if (!dir) return "->";
  if (strcmp(dir, "DoubleUp") == 0) return "^^";
  if (strcmp(dir, "SingleUp") == 0 || strcmp(dir, "FortyFiveUp") == 0) return "^";
  if (strcmp(dir, "DoubleDown") == 0) return "vv";
  if (strcmp(dir, "SingleDown") == 0 || strcmp(dir, "FortyFiveDown") == 0) return "v";
  return "->";
}

void displayMessage(const char* line1, const char* line2 = "", uint16_t color = TFT_WHITE) {
  needFullRedraw = true;
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawCentreString(line1, 160, 100, 4);
  if (strlen(line2) > 0) {
    tft.drawCentreString(line2, 160, 140, 2);
  }
}

const char* setup_html = R"=====(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1">
<title>SweetSync Setup</title>
<style>
body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background-color: #121212; color: #fff; text-align: center; margin: 0; padding: 20px; }
h1 { color: #00e5ff; margin-bottom: 5px; }
p { color: #aaa; font-size: 14px; margin-bottom: 20px; }
.net { background: #1e1e1e; margin: 8px auto; padding: 15px; border-radius: 8px; max-width: 320px; cursor: pointer; border: 1px solid #333; transition: 0.2s; font-weight: bold; }
.net:active { background: #333; border-color: #00e5ff; }
input { width: 100%; box-sizing: border-box; padding: 12px; margin: 10px 0; border-radius: 6px; border: 1px solid #444; background: #222; color: #fff; font-size: 16px; }
button { background: #00e5ff; color: #000; padding: 14px 20px; border: none; border-radius: 6px; font-size: 16px; font-weight: bold; width: 100%; cursor: pointer; margin-top: 10px; }
button:active { background: #00b3cc; }
#pw-section { display: none; margin-top: 20px; max-width: 320px; margin-left: auto; margin-right: auto; text-align: left; }
label { color:#00e5ff; font-weight:bold; font-size:13px; display:block; margin-top:8px; }
</style>
<script>
function sel(el) {
  var ssid = el.getAttribute('data-ssid') || '';
  document.getElementById('ssid-in').value = ssid;
  document.getElementById('pw-section').style.display = 'block';
  document.getElementById('list').style.display = 'none';
  window.scrollTo(0, 0);
}
</script>
</head><body>
<h1>SweetSync</h1>
<p>Seleziona la tua rete Wi-Fi</p>
<div id="list">
%NETWORKS%
<div style="margin:24px auto 0; max-width:320px; border-top:1px solid #333; padding-top:16px; text-align:left;">
%TOKEN_STATUS%
<form action="/save_token" method="POST">
<label>Oppure aggiorna solo Token Nightscout:</label>
<input type="password" name="ns_token" maxlength="128" placeholder="Read-Only Token oppure API_SECRET" required>
<button type="submit" style="background:#3cdc96;">Salva Solo Token</button>
</form>
</div>
</div>
<div id="pw-section">
<form action="/save" method="POST">
<label>Rete selezionata:</label>
<input type="text" id="ssid-in" name="ssid" maxlength="32" readonly>
<label>Password Wi-Fi:</label>
<input type="password" name="pass" maxlength="63" placeholder="Password Wi-Fi (8-63 car. o vuota se aperta)">
<label>Nightscout Token / API_SECRET (opzionale):</label>
<input type="password" name="ns_token" maxlength="128" placeholder="Lascia vuoto per mantenere il token attuale">
<button type="submit">Connetti</button>
<button type="button" onclick="location.reload()" style="background:#444; color:#fff;">Annulla</button>
</form>
</div>
</body></html>
)=====";

String htmlEscape(const String& input) {
  String out;
  out.reserve(input.length() + 16);
  for (size_t i = 0; i < input.length(); i++) {
    char c = input[i];
    switch (c) {
      case '&':  out += "&amp;";  break;
      case '<':  out += "&lt;";   break;
      case '>':  out += "&gt;";   break;
      case '"':  out += "&quot;"; break;
      case '\'': out += "&#39;";  break;
      default:   out += c;        break;
    }
  }
  return out;
}

String generateRandomPass(size_t len, bool numericOnly) {
  static const char ALNUM[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
  static const char DIGITS[] = "0123456789";
  const char* alphabet = numericOnly ? DIGITS : ALNUM;
  const size_t alphaLen = numericOnly ? 10 : (sizeof(ALNUM) - 1);
  String res;
  res.reserve(len);
  for (size_t i = 0; i < len; i++) {
    res += alphabet[esp_random() % alphaLen];
  }
  return res;
}

String sanitizeNsToken(String raw) {
  raw.trim();
  String lower = raw;
  lower.toLowerCase();
  // Se l'utente ha incollato un URL o "?token=..." / "&token=..." / "token=..."
  int idx = lower.indexOf("token=");
  if (idx >= 0) {
    raw = raw.substring(idx + 6);
    int amp = raw.indexOf('&');
    if (amp >= 0) raw = raw.substring(0, amp);
    raw.trim();
  }
  return raw;
}

String urlEncodeParam(const String& s) {
  static const char HEX_CHARS[] = "0123456789ABCDEF";
  String out;
  out.reserve(s.length() + 12);
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                      (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
    if (unreserved) {
      out += (char)c;
    } else {
      out += '%';
      out += HEX_CHARS[(c >> 4) & 0x0F];
      out += HEX_CHARS[c & 0x0F];
    }
  }
  return out;
}

String sha1HexLower(const String& input) {
  uint8_t hash[20];
  mbedtls_sha1_context ctx;
  mbedtls_sha1_init(&ctx);
  mbedtls_sha1_starts_ret(&ctx);
  mbedtls_sha1_update_ret(&ctx, (const unsigned char*)input.c_str(), input.length());
  mbedtls_sha1_finish_ret(&ctx, hash);
  mbedtls_sha1_free(&ctx);

  static const char HEX_LOWER[] = "0123456789abcdef";
  char hex[41];
  for (int i = 0; i < 20; i++) {
    hex[i * 2]     = HEX_LOWER[(hash[i] >> 4) & 0x0F];
    hex[i * 2 + 1] = HEX_LOWER[hash[i] & 0x0F];
  }
  hex[40] = '\0';
  return String(hex);
}

String appendNsToken(const String& url) {
  if (savedNsToken.length() == 0) return url;
  return url + (url.indexOf('?') >= 0 ? "&token=" : "?token=") + urlEncodeParam(savedNsToken);
}

void handleRoot() {
  esp_task_wdt_reset();
  int n = WiFi.scanNetworks();
  esp_task_wdt_reset();
  String nets = "";
  if (n <= 0) {
    nets = "<div style='color:#ff4444;'>Nessuna rete trovata. Ricarica la pagina.</div>";
  } else {
    for (int i = 0; i < n; ++i) {
      String escaped = htmlEscape(WiFi.SSID(i));
      nets += "<div class='net' data-ssid='" + escaped + "' onclick='sel(this)'>" + escaped + "</div>";
    }
  }
  WiFi.scanDelete();
  String tokenStatusHtml = savedNsToken.length() > 0
      ? ("<div style='font-size:13px;color:#3cdc96;margin-bottom:8px;'>Stato token: IMPOSTATO (" + String(savedNsToken.length()) + " car.)</div>")
      : "<div style='font-size:13px;color:#ffaa00;margin-bottom:8px;'>Stato token: NON IMPOSTATO</div>";
  String page = setup_html;
  page.replace("%NETWORKS%", nets);
  page.replace("%TOKEN_STATUS%", tokenStatusHtml);
  server.send(200, "text/html", page);
}

void handleSave() {
  String ssid    = server.arg("ssid");
  String pass    = server.arg("pass");
  String nsToken = sanitizeNsToken(server.arg("ns_token"));

  // Validazione rigorosa lunghezze input
  bool ssidValid  = (ssid.length() >= 1 && ssid.length() <= 32);
  bool passValid  = (pass.length() == 0 || (pass.length() >= 8 && pass.length() <= 63));
  bool tokenValid = (nsToken.length() <= 128);
  if (!ssidValid || !passValid || !tokenValid) {
    server.send(400, "text/plain", "Parametri non validi (SSID 1-32, pass 0 o 8-63, token max 128).");
    return;
  }

  preferences.begin("sweetsync", false);
  preferences.putString("ssid", ssid);
  preferences.putString("pass", pass);
  if (nsToken.length() > 0) {
    preferences.putString("ns_token", nsToken);
    savedNsToken = nsToken;
    useApiSecretHeader = false;
  }
  preferences.end();

  String resp = "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width, initial-scale=1'><style>body{background:#121212;color:#00e5ff;font-family:sans-serif;text-align:center;padding:50px;}</style></head><body><h2>Credenziali Salvate!</h2><p>SweetSync si sta riavviando...</p></body></html>";
  server.send(200, "text/html", resp);
  delay(2000);
  ESP.restart();
}

void handleSaveToken() {
  String nsToken = sanitizeNsToken(server.arg("ns_token"));
  if (nsToken.length() < 1 || nsToken.length() > 128) {
    server.send(400, "text/plain", "Token non valido (1-128 caratteri).");
    return;
  }

  preferences.begin("sweetsync", false);
  preferences.putString("ns_token", nsToken);
  savedNsToken = nsToken;
  useApiSecretHeader = false;
  preferences.end();

  String resp = "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width, initial-scale=1'><style>body{background:#121212;color:#3cdc96;font-family:sans-serif;text-align:center;padding:50px;}</style></head><body><h2>Token Salvato!</h2><p>SweetSync si sta riavviando...</p></body></html>";
  server.send(200, "text/html", resp);
  delay(2000);
  ESP.restart();
}

void drawSetupScreen() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString("Wi-Fi Assente", 160, 14, 4);

  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawCentreString("Rete Wi-Fi temporanea:", 160, 48, 2);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawCentreString("SweetSync-Setup", 160, 68, 4);

  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawCentreString("Password WPA2:", 160, 102, 2);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawCentreString(apTempPass.c_str(), 160, 122, 4);

  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawCentreString("Apri nel browser: 192.168.4.1", 160, 162, 2);

  tft.fillRoundRect(60, 200, 200, 30, 4, TFT_DARKGREY);
  tft.setTextColor(TFT_WHITE);
  tft.drawCentreString("Annulla / Riprova", 160, 208, 2);
}

void startAPMode() {
  setCpuFast();
  inAPMode = true;
  apModeStartMs = millis();
  apTempPass = generateRandomPass(8, false); // Password WPA2 casuale a 8 caratteri

  WiFi.mode(WIFI_AP);
  WiFi.softAP("SweetSync-Setup", apTempPass.c_str());

  dnsServer.start(53, "*", WiFi.softAPIP());

  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/save_token", HTTP_POST, handleSaveToken);
  server.onNotFound([]() {
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
  });
  server.begin();

  drawSetupScreen();
}

bool connectOrSetupWiFi() {
  preferences.begin("sweetsync", false);
  savedWifiSSID = preferences.getString("ssid", "");
  savedWifiPass = preferences.getString("pass", "");
  savedNsToken  = sanitizeNsToken(preferences.getString("ns_token", ""));
  preferences.end();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(WIFI_PS_MAX_MODEM); // Massimo risparmio energetico Wi-Fi tra i pacchetti
  WiFi.setTxPower(WIFI_POWER_15dBm); // Riduce consumi e picchi TX anti-brownout
  if (savedWifiSSID.length() > 0) {
    displayMessage("Connessione WiFi...", savedWifiSSID.c_str(), TFT_YELLOW);
    WiFi.begin(savedWifiSSID.c_str(), savedWifiPass.c_str());
  } else {
    displayMessage("Connessione WiFi...", "Ricerca reti note...", TFT_YELLOW);
    WiFi.begin();
  }

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000UL) {
    esp_task_wdt_reset();
    delay(500);
    DBG_PRINT(".");
  }
  DBG_PRINTLN("");

  if (WiFi.status() == WL_CONNECTED) {
    inAPMode = false;
    DBG_PRINTLN("[WiFi] Connesso!");
    return true;
  } else {
    startAPMode();
    return false;
  }
}

void syncNTP() {
  displayMessage("Sincronizzazione", "Orologio di sistema NTP...");
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();

  unsigned long t0 = millis();
  time_t nowTime = time(nullptr);
  while (nowTime < 1700000000L && (millis() - t0 < 20000UL)) {
    esp_task_wdt_reset();
    delay(500);
    nowTime = time(nullptr);
  }
}

// --- HELPER DISEGNO MODERNO ---
void drawGlucoseGraphSprite(TFT_eSprite* spr, uint16_t cardCol, uint16_t valCol, uint16_t dimCol) {
  if (historyCount == 0) return;

  const int X_MIN = 35;
  const int X_MAX = 300;
  const int Y_MIN = 15;
  const int Y_MAX = 95;
  const int VAL_MIN = 40;
  const int VAL_MAX = 300;

  // Griglia orizzontale minimale
  auto drawGridLine = [&](int val, const char* label) {
    int y = map(val, VAL_MIN, VAL_MAX, Y_MAX, Y_MIN);
    spr->setTextColor(dimCol);
    spr->drawRightString(label, X_MIN - 4, y - 6, 1);
    for (int x = X_MIN; x < X_MAX; x += 6) {
      spr->drawPixel(x, y, tft.color565(80, 80, 85)); // Tratteggio scuro
    }
  };

  drawGridLine(70, "70");
  drawGridLine(180, "180");
  drawGridLine(250, "250");

  long long oldestTs = glucoseHistory[historyCount - 1].timestamp;
  long long newestTs = glucoseHistory[0].timestamp;
  long long timeSpanMs = newestTs - oldestTs;
  if (timeSpanMs == 0) timeSpanMs = 1;

  int xNow = (historyEndTimestampMs == 0 && predictCount > 0) ? X_MIN + (X_MAX - X_MIN) * 0.72 : X_MAX;

  auto calcX = [&](long long ts) -> int {
    return X_MIN + (int)((float)(ts - oldestTs) / timeSpanMs * (xNow - X_MIN));
  };
  auto calcY = [&](int val) -> int {
    if (val < VAL_MIN) val = VAL_MIN;
    if (val > VAL_MAX) val = VAL_MAX;
    return map(val, VAL_MIN, VAL_MAX, Y_MAX, Y_MIN);
  };

  if (historyCount > 1) {
    int numLabels = (currentTimeFrame == TF_2H) ? 3 : ((currentTimeFrame == TF_6H) ? 4 : 5);
    for (int i = 0; i < numLabels; i++) {
      float fraction = (float)i / (numLabels - 1);
      long long ts = oldestTs + timeSpanMs * fraction;
      time_t t = ts / 1000;
      struct tm* tm_info = localtime(&t);
      char timeStr[6];
      sprintf(timeStr, "%02d:%02d", tm_info->tm_hour, tm_info->tm_min);
      spr->drawCentreString(timeStr, calcX(ts), Y_MAX + 5, 1);
    }
  }

  if (historyEndTimestampMs == 0 && predictCount > 0) {
     int fX1 = calcX(newestTs + 30 * 60000LL);
     if (fX1 <= X_MAX - 10) spr->drawCentreString("+30m", fX1, Y_MAX + 5, 1);
     int fX2 = calcX(newestTs + 60 * 60000LL);
     if (fX2 <= X_MAX - 10) spr->drawCentreString("+60m", fX2, Y_MAX + 5, 1);
  }

  int prevX = -1, prevY = -1;

  // Disegna dati storici con "Fill" gradiente-raster
  for (int i = historyCount - 1; i >= 0; i--) {
    int val = glucoseHistory[i].sgv;
    if (val == 0) continue;
    int x = calcX(glucoseHistory[i].timestamp);
    int y = calcY(val);

    uint16_t color = tft.color565(60, 220, 150); // Tiffany
    if (isStale) color = dimCol;
    else if (val < GLUCOSE_RED_LOW || val > GLUCOSE_RED_HIGH) color = tft.color565(255, 100, 100);
    else if (val > GLUCOSE_YELLOW_THRESHOLD) color = tft.color565(255, 170, 50);

    if (prevX != -1) {
      // Raster Gradient Fill
      uint16_t fillCol = (valCol == dimCol) ? tft.color565(40, 40, 45) : tft.color565(20, 60, 40); 
      for (int px = prevX; px <= x; px++) {
         float t = (x == prevX) ? 0 : (float)(px - prevX) / (x - prevX);
         int py = prevY + (y - prevY) * t;
         for (int fy = py + 1; fy < Y_MAX; fy += 2) {
             if (px % 2 == (fy/2) % 2) spr->drawPixel(px, fy, fillCol); // Effetto Mesh iOS
         }
      }

      spr->drawLine(prevX, prevY - 1, x, y - 1, color);
      spr->drawLine(prevX, prevY,     x, y,     color);
      spr->drawLine(prevX, prevY + 1, x, y + 1, color);
    }
    spr->fillCircle(x, y, 4, color);

    prevX = x;
    prevY = y;
  }

  // Dati predittivi
  if (historyEndTimestampMs == 0 && predictCount > 0) {
    for (int i = 0; i < predictCount; i++) {
      int val = predictHistory[i].sgv;
      if (val == 0) continue;
      int x = calcX(predictHistory[i].timestamp);
      if (x > X_MAX) break; 
      int y = calcY(val);

      if (prevX != -1) {
        int dx = x - prevX; int dy = y - prevY;
        int steps = max(abs(dx), abs(dy)) / 3;
        if (steps > 0) {
          float xInc = (float)dx / steps; float yInc = (float)dy / steps;
          float px = prevX, py = prevY;
          for (int j = 0; j <= steps; j++) {
            if (j % 2 == 0) spr->drawPixel(px, py, tft.color565(200, 100, 230));
            px += xInc; py += yInc;
          }
        }
      }
      spr->drawCircle(x, y, 3, tft.color565(200, 100, 230));
      prevX = x; prevY = y;
    }
  }
}

// ─── CLOUD OTA UPDATE (HTTPUpdate) ────────────────────────────────────────────
bool isTrustedOtaUrl(const String& url) {
  return url.startsWith("https://github.com/MauryDevIta/") ||
         url.startsWith("https://raw.githubusercontent.com/MauryDevIta/");
}

void checkForUpdates() {
  CpuBoostGuard cpuBoost;
  nsSecureClient.stop();

  if (WiFi.status() != WL_CONNECTED) {
    tft.fillScreen(TFT_RED);
    tft.setTextColor(TFT_WHITE);
    tft.drawCentreString("Wi-Fi Non Connesso!", 160, 100, 4);
    delay(2000);
    drawSettingsMenu();
    return;
  }

  // Assicura orario NTP valido per la verifica delle date TLS
  if (time(nullptr) < 1700000000L) {
    syncNTP();
  }
  esp_task_wdt_reset();

  tft.fillScreen(tft.color565(15, 15, 20));
  tft.setTextColor(TFT_WHITE);
  tft.drawCentreString("Verifica aggiornamenti...", 160, 100, 2);

  WiFiClientSecure client;
  client.setCACert(ROOT_CA_BUNDLE);
  HTTPClient http;

  http.begin(client, UPDATE_JSON_URL);
  http.setTimeout(15000);
  esp_task_wdt_reset();
  int httpCode = http.GET();
  esp_task_wdt_reset();

  if (httpCode == 200) {
    String payload = http.getString();
    http.end(); // Chiude la connessione JSON prima di avviare il binario
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload);

    if (!err) {
      float newVersion = doc["version"];
      String binUrl = doc["firmware_url"].as<String>();
      if (binUrl.length() == 0) {
        binUrl = doc["bin_url"].as<String>(); // Fallback se si chiama bin_url
      }
      binUrl.trim();

      if (newVersion > FIRMWARE_VERSION && binUrl.length() > 5) {
        if (!isTrustedOtaUrl(binUrl)) {
          tft.fillScreen(tft.color565(15, 15, 20));
          tft.setTextColor(TFT_RED);
          tft.drawCentreString("URL OTA NON FIDATO!", 160, 100, 4);
          Serial.println("[OTA] URL rifiutato: host o protocollo non consentito.");
          delay(3000);
          drawSettingsMenu();
          return;
        }

        tft.fillScreen(tft.color565(15, 15, 20));
        tft.setTextColor(TFT_GREEN);
        tft.drawCentreString("Update Trovato!", 160, 40, 4);

        char buf[30];
        sprintf(buf, "Versione: %.1f -> %.1f", FIRMWARE_VERSION, newVersion);
        tft.setTextColor(TFT_WHITE);
        tft.drawCentreString(buf, 160, 80, 2);
        tft.drawCentreString("Download in corso...", 160, 110, 2);
        tft.drawRect(28, 148, 264, 24, TFT_WHITE); // Cornice progress

        // Collega UI di download a HTTPUpdate (protetto da divisione per zero)
        httpUpdate.onProgress([](int current, int total) {
          int percentage = (total > 0) ? (int)((uint64_t)current * 100ULL / (uint64_t)total) : 0;
          percentage = constrain(percentage, 0, 100);
          int barWidth = (260 * percentage) / 100;
          tft.fillRect(30, 150, barWidth, 20, tft.color565(0, 220, 100));

          char pBuf[10];
          sprintf(pBuf, "%d%%", percentage);
          tft.fillRect(140, 180, 40, 20, tft.color565(15, 15, 20));
          tft.setTextColor(TFT_WHITE);
          tft.drawCentreString(pBuf, 160, 180, 2);
          esp_task_wdt_reset(); // Nutri il cane da guardia!
        });

        // Crea un nuovo client TLS verificato per l'OTA
        WiFiClientSecure otaClient;
        otaClient.setCACert(ROOT_CA_BUNDLE);

        // Esegue il download e l'aggiornamento (flash partizione app0/app1)
        esp_task_wdt_reset();
        httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        t_httpUpdate_return ret = httpUpdate.update(otaClient, binUrl);
        esp_task_wdt_reset();

        tft.fillScreen(tft.color565(15, 15, 20));
        if (ret == HTTP_UPDATE_FAILED) {
          tft.setTextColor(TFT_RED);
          tft.drawCentreString("ERRORE DOWNLOAD", 160, 100, 4);

          String errStr = "Codice: " + String(httpUpdate.getLastError()) + " - " + httpUpdate.getLastErrorString();
          tft.drawCentreString(errStr.c_str(), 160, 140, 2);
          Serial.printf("[OTA] Errore Download (%d)\n", httpUpdate.getLastError());
          delay(5000);
        } else if (ret == HTTP_UPDATE_NO_UPDATES) {
          tft.drawCentreString("Nessun update", 160, 100, 2);
          delay(2000);
        } // Se HTTP_UPDATE_OK l'ESP si riavvia in automatico
      } else {
        tft.fillScreen(tft.color565(15, 15, 20));
        tft.setTextColor(TFT_GREEN);
        tft.drawCentreString("Sei gia' aggiornato!", 160, 100, 4);
        delay(2000);
      }
    }
  } else {
    http.end();
    tft.fillScreen(tft.color565(15, 15, 20));
    tft.setTextColor(TFT_RED);
    tft.drawCentreString("Server Irraggiungibile!", 160, 100, 4);
    delay(2000);
  }

  drawSettingsMenu(); // Ritorna al menu al termine
}

void drawSettingsMenu() {
  CpuBoostGuard cpuBoost;
  uint16_t bgCol = tft.color565(15, 15, 15);
  uint16_t cardCol = tft.color565(32, 32, 32);
  uint16_t textCol = tft.color565(200, 200, 200);
  uint16_t accentCol = tft.color565(60, 220, 150);
  
  tft.fillScreen(bgCol);
  
  // Header
  tft.setTextColor(accentCol);
  tft.drawString("IMPOSTAZIONI", 10, 10, 2);

  // Tasto rapido Setup Wi-Fi / Token Nightscout
  tft.fillRoundRect(114, 6, 58, 22, 4, tft.color565(50, 90, 140));
  tft.setTextColor(TFT_WHITE);
  tft.drawCentreString("SETUP", 143, 9, 2);
  
  // Versione Firmware, Voltaggio Batteria e Temperatura Chip
  char verStr[48];
  sprintf(verStr, "v%.1f | %.2fV | %.0fC", FIRMWARE_VERSION, batteryVoltage, temperatureRead());
  tft.setTextColor(tft.color565(120, 120, 120));
  tft.drawRightString(verStr, 310, 10, 2);
  
  // --- Soglie ---
  tft.setTextColor(textCol);
  tft.drawString("Soglia Alta (Hyper):", 10, 40, 2);
  tft.fillRoundRect(220, 35, 40, 25, 4, cardCol);
  tft.fillRoundRect(270, 35, 40, 25, 4, cardCol);
  tft.drawCentreString("-", 240, 40, 2);
  tft.drawCentreString("+", 290, 40, 2);
  tft.setTextColor(accentCol);
  tft.drawRightString(String(GLUCOSE_RED_HIGH).c_str(), 200, 40, 2);

  tft.setTextColor(textCol);
  tft.drawString("Soglia Bassa (Hypo):", 10, 75, 2);
  tft.fillRoundRect(220, 70, 40, 25, 4, cardCol);
  tft.fillRoundRect(270, 70, 40, 25, 4, cardCol);
  tft.drawCentreString("-", 240, 75, 2);
  tft.drawCentreString("+", 290, 75, 2);
  tft.setTextColor(accentCol);
  tft.drawRightString(String(GLUCOSE_RED_LOW).c_str(), 200, 75, 2);

  // --- Audio ---
  tft.setTextColor(textCol);
  tft.drawString("Allarmi Acustici:", 10, 115, 2);
  tft.fillRoundRect(220, 110, 90, 25, 4, AUDIO_ENABLED ? accentCol : cardCol);
  tft.setTextColor(AUDIO_ENABLED ? tft.color565(0,0,0) : textCol);
  tft.drawCentreString(AUDIO_ENABLED ? "ON" : "OFF", 265, 115, 2);

  // --- Risparmio Energetico ---
  tft.setTextColor(textCol);
  tft.drawString("Schermo:", 10, 150, 2);
  tft.fillRoundRect(100, 145, 210, 25, 4, cardCol);
  tft.setTextColor(accentCol);
  String pmStr = (POWER_MODE == 0) ? "SEMPRE ACCESO" : ((POWER_MODE == 1) ? "SPEGNI 3 MIN" : "MODEM SLEEP (1 MIN)");
  tft.drawCentreString(pmStr.c_str(), 205, 150, 2);

  // --- Bottoni Inferiori ---
  // Cloud OTA
  tft.fillRoundRect(10, 190, 95, 40, 8, tft.color565(40, 100, 200));
  tft.setTextColor(TFT_WHITE);
  tft.drawCentreString("CLOUD OTA", 57, 202, 2);

  // LAN OTA On-Demand (5 min + OTP)
  tft.fillRoundRect(112, 190, 95, 40, 8, tft.color565(180, 110, 30));
  tft.setTextColor(TFT_WHITE);
  tft.drawCentreString("LAN OTA", 159, 202, 2);

  // Tasto Salva ed Esci
  tft.fillRoundRect(214, 190, 96, 40, 8, accentCol);
  tft.setTextColor(tft.color565(0,0,0));
  tft.drawCentreString("SALVA", 262, 202, 2);
}

void handleSettingsTouch(int x, int y) {
  auto inRect = [&](int tx, int ty, int rx, int ry, int rw, int rh) { return (tx >= rx && tx <= rx + rw && ty >= ry && ty <= ry + rh); };

  if (lanOtaActive) {
    if (inRect(x, y, 60, 195, 200, 35)) {
      stopLanOta(true);
    }
    return;
  }

  bool redraw = false;
  if (inRect(x, y, 114, 4, 62, 26)) { // Apri Captive Portal Wi-Fi / Token
    inSettingsMenu = false;
    startAPMode();
    return;
  }
  if (inRect(x, y, 220, 35, 40, 25)) { GLUCOSE_RED_HIGH -= 5; redraw = true; } // Hyper -
  if (inRect(x, y, 270, 35, 40, 25)) { GLUCOSE_RED_HIGH += 5; redraw = true; } // Hyper +
  if (inRect(x, y, 220, 70, 40, 25)) { GLUCOSE_RED_LOW -= 5; redraw = true; } // Hypo -
  if (inRect(x, y, 270, 70, 40, 25)) { GLUCOSE_RED_LOW += 5; redraw = true; } // Hypo +
  
  if (inRect(x, y, 220, 110, 90, 25)) { AUDIO_ENABLED = !AUDIO_ENABLED; redraw = true; } // Audio toggle
  
  if (inRect(x, y, 100, 145, 210, 25)) { POWER_MODE = (POWER_MODE + 1) % 3; redraw = true; } // Power toggle

  if (inRect(x, y, 10, 190, 95, 40)) { // Verifica OTA Cloud
    checkForUpdates();
    return;
  }

  if (inRect(x, y, 112, 190, 95, 40)) { // LAN OTA On-Demand (5 min + OTP)
    startLanOtaWindow();
    return;
  }

  if (inRect(x, y, 214, 190, 96, 40)) { // Salva ed esci
    saveSettingsToFlash();
    inSettingsMenu = false;
    tft.fillScreen(tft.color565(15, 15, 15));
    redrawUI();
    return;
  }

  if (redraw) drawSettingsMenu();
}

void drawTimeFrameButtons() {
  int by = 205 + pixelOffsetY, bw = 42, bh = 30, sp = 3;
  int bx = 5 + pixelOffsetX;
  uint16_t bgCol = tft.color565(15, 15, 15);
  uint16_t btnCol = tft.color565(40, 40, 45); 
  uint16_t activeCol = tft.color565(200, 200, 200); 
  uint16_t textCol = tft.color565(180, 180, 180);
  uint16_t liveCol = tft.color565(60, 220, 150);

  auto drawBtn = [&](int x, int w, const char* label, bool active, uint16_t color) {
    tft.fillRoundRect(x, by, w, bh, 8, active ? activeCol : btnCol); 
    tft.setTextColor(active ? tft.color565(20,20,20) : color);
    tft.drawCentreString(label, x + w / 2, by + 8, 2);
  };

  tft.fillRect(0, 200, 320, 40, bgCol); // Pulisce area bottoni senza fillScreen totale

  drawBtn(bx, bw, "<", false, textCol); bx += bw + sp;
  drawBtn(bx, bw, "2H", currentTimeFrame == TF_2H, textCol); bx += bw + sp;
  drawBtn(bx, bw, "6H", currentTimeFrame == TF_6H, textCol); bx += bw + sp;
  drawBtn(bx, bw, "12H", currentTimeFrame == TF_12H, textCol); bx += bw + sp;
  drawBtn(bx, bw, "24H", currentTimeFrame == TF_24H, textCol); bx += bw + sp;
  drawBtn(bx, 45, "LIVE", historyEndTimestampMs == 0, liveCol); bx += 45 + sp;
  drawBtn(bx, 38, ">", false, historyStack.empty() ? tft.color565(60,60,60) : textCol);
}

void redrawUI() {
  if (historyCount == 0) return;
  CpuBoostGuard cpuBoost;

  static bool firstDraw = true;
  uint16_t bgCol = tft.color565(15, 15, 15);
  uint16_t cardCol = tft.color565(32, 32, 32);
  uint16_t dimCol = tft.color565(130, 130, 130);
  
  if (firstDraw || needFullRedraw) {
    tft.fillScreen(bgCol);
    firstDraw = false;
    needFullRedraw = false;
  }

  bool isHigh  = lastGlucose > GLUCOSE_RED_HIGH;
  bool isLow   = lastGlucose < GLUCOSE_RED_LOW;
  
  uint16_t valueColor = tft.color565(60, 220, 150); // Tiffany
  if (isStale) valueColor = dimCol;
  else if (isHigh || isLow) valueColor = tft.color565(255, 100, 100); // Coral
  else if (lastGlucose > GLUCOSE_YELLOW_THRESHOLD) valueColor = tft.color565(255, 170, 50); // Orange

  // --- TOP CARD (Sprite) ---
  if (!spritesCreated) {
    topSpr.setColorDepth(8);
    gSpr.setColorDepth(8);
    if (topSpr.createSprite(310, 70) == nullptr) Serial.println("Fail topSpr");
    if (gSpr.createSprite(310, 120) == nullptr) Serial.println("Fail gSpr");
    spritesCreated = true;
  }

  topSpr.fillSprite(bgCol); 
  topSpr.fillRoundRect(0, 0, 310, 70, 12, cardCol);

  // Orario / Intestazione
  time_t nowTime; time(&nowTime);
  struct tm* tm_info = localtime(&nowTime);
  char timeStr[10];
  if (tm_info && nowTime > 100000) {
    sprintf(timeStr, "%02d:%02d", tm_info->tm_hour, tm_info->tm_min);
  } else {
    strcpy(timeStr, "--:--");
  }
  
  // TOP CARD: uguale in entrambe le modalità
  topSpr.setTextColor(dimCol);
  topSpr.drawCentreString(timeStr, 155, 5, 2);

  if (isOfflineMode) {
    topSpr.setTextColor(tft.color565(255, 80, 80));
    topSpr.drawString("OFFLINE MODE", 10, 45, 1);
  }
  
  // Valore Glicemia Grande
  String valStr = String(lastGlucose);
  topSpr.setTextColor(valueColor);
  topSpr.drawRightString(valStr.c_str(), 140, 22, 6); // Font 6 (48px)
  
  // mg/dL piccolo
  topSpr.setTextColor(dimCol);
  topSpr.drawString("mg/dL", 145, 30, 2);
  
  // Pillola Delta e Trend
  String deltaStr = (latestDelta >= 0 ? "+" : "") + String(latestDelta);
  String trendStr = directionToText(latestDirection.c_str());
  String pillText = deltaStr + "  " + trendStr;
  
  int pillW = 85;
  topSpr.fillRoundRect(205, 25, pillW, 30, 15, tft.color565(45, 45, 50)); 
  topSpr.setTextColor(valueColor);
  topSpr.drawCentreString(pillText.c_str(), 205 + pillW/2, 32, 2);

  if (privacyMode) {
    // In privacy mode: piccola scritta discreta sotto i valori
    topSpr.setTextColor(tft.color565(60, 60, 60));
    topSpr.drawCentreString("[ grafico nascosto ]", 155, 57, 1);
  } else {
    if (historyEndTimestampMs > 0) {
       topSpr.setTextColor(tft.color565(100, 200, 255));
       topSpr.drawString("MODO STORICO", 10, 60, 1);
    } else if (isStale) {
       topSpr.setTextColor(tft.color565(200, 100, 230));
       topSpr.drawString("! DATO VECCHIO !", 10, 60, 1);
    }
  }

  // Icona Impostazioni (Ingranaggio) in alto a destra
  topSpr.fillCircle(290, 20, 8, dimCol);
  topSpr.fillCircle(290, 20, 4, cardCol);

  // Icona Privacy (Occhio) in alto a sinistra - tap per toggleare
  uint16_t eyeCol = privacyMode ? tft.color565(255, 170, 50) : tft.color565(70, 70, 80);
  topSpr.fillCircle(20, 20, 8, eyeCol);
  topSpr.fillCircle(20, 20, 3, cardCol); // pupilla

  // Icona Batteria + Percentuale + Fulmine in carica (angolo in alto a destra)
  {
    int dispPct = constrain((int)roundf(batteryPercent), 0, 100);
    String pctStr = String(dispPct) + "%";

    uint16_t batCol;
    if (isUsbConnected) {
      batCol = tft.color565(60, 220, 130); // Verde brillante in carica
    } else if (lowBattery) {
      batCol = tft.color565(255, 60, 60);  // Rosso batteria scarica
    } else if (dispPct <= 25) {
      batCol = tft.color565(255, 180, 40); // Giallo/Ambra sotto il 25%
    } else {
      batCol = tft.color565(60, 200, 100); // Verde normale
    }

    // Corpo batteria 22x12 px a (252, 7) allineato verticalmente all'orologio
    topSpr.drawRoundRect(252, 7, 22, 12, 2, batCol);
    // Polo positivo
    topSpr.fillRect(274, 10, 3, 6, batCol);
    // Riempimento proporzionale alla carica reale
    int fillW = constrain((int)roundf(18.0f * dispPct / 100.0f), 0, 18);
    if (fillW > 0) {
      topSpr.fillRect(254, 9, fillW, 8, batCol);
    }

    if (isUsbConnected) {
      // Fulmine giallo nitido accanto alla batteria + percentuale di carica
      uint16_t boltCol = tft.color565(255, 215, 0);
      topSpr.fillTriangle(246, 6, 241, 13, 245, 13, boltCol);
      topSpr.fillTriangle(244, 12, 249, 12, 243, 19, boltCol);

      topSpr.setTextColor(batCol);
      topSpr.drawRightString(pctStr.c_str(), 238, 5, 2);
    } else {
      topSpr.setTextColor(batCol);
      topSpr.drawRightString(pctStr.c_str(), 248, 5, 2);
      if (lowBattery) {
        topSpr.drawCentreString("!", 263, 9, 1);
      }
    }
  }

  // Aggiungi offset del Pixel Shifting
  topSpr.pushSprite(5 + pixelOffsetX, 5 + pixelOffsetY); 

  // --- GRAPH CARD (Sprite) ---
  gSpr.fillSprite(bgCol);
  gSpr.fillRoundRect(0, 0, 310, 120, 12, cardCol);

  if (privacyMode) {
    // === PRIVACY SCREEN (GRAPH) ===
    // Sfondo card con bordo rosso se critico
    bool isCriticalPriv = (lastGlucose > 0) && (lastGlucose < GLUCOSE_RED_LOW || lastGlucose > GLUCOSE_RED_HIGH) && !isStale;
    if (isCriticalPriv) {
      gSpr.drawRoundRect(0, 0, 310, 120, 12, tft.color565(200, 50, 50));
      gSpr.drawRoundRect(1, 1, 308, 118, 11, tft.color565(200, 50, 50));
    }
    gSpr.setTextColor(tft.color565(70, 70, 75));
    gSpr.drawCentreString("- - -", 155, 38, 6);
    gSpr.setTextColor(tft.color565(60, 60, 60));
    gSpr.drawCentreString("Schermo protetto", 155, 95, 1);
  } else {
    drawGlucoseGraphSprite(&gSpr, cardCol, valueColor, dimCol);
  }
  
  gSpr.pushSprite(5 + pixelOffsetX, 80 + pixelOffsetY);

  // Bottoni Footer
  drawTimeFrameButtons();
  

}

void pageForward() {
  if (!historyStack.empty()) {
    historyEndTimestampMs = historyStack.back();
    historyStack.pop_back();
    if (screenIsOn) displayMessage("Sincronizzazione", "Caricamento...", TFT_CYAN);
    fetchGlucoseData();
  }
}

void pageBackward() {
  if (historyCount > 0) {
    if (historyEndTimestampMs == 0) historyStack.push_back(0);
    else historyStack.push_back(historyEndTimestampMs);
    historyEndTimestampMs = glucoseHistory[historyCount - 1].timestamp;
    if (screenIsOn) displayMessage("Sincronizzazione", "Storico precedente...", TFT_CYAN);
    fetchGlucoseData();
  }
}

void handleTouchButtons(int x, int y) {
  if (inAPMode) {
    if (y >= 200 && x >= 60 && x <= 260) {
      server.stop();
      dnsServer.stop();
      inAPMode = false;
      WiFi.softAPdisconnect(true);
      if (connectOrSetupWiFi()) {
        if (time(nullptr) < 1700000000L) syncNTP();
        redrawUI();
        setCpuSlow();
      }
    }
    return;
  }

  // Se bloccato su errore 401 senza dati, un tap apre subito il Captive Portal per inserire il Token
  if (authError401 && historyCount == 0) {
    authError401 = false;
    startAPMode();
    return;
  }

  bool isCritical = (lastGlucose > 0) && (lastGlucose < GLUCOSE_RED_LOW || lastGlucose > GLUCOSE_RED_HIGH) && !isStale;
  if (isCritical && millis() >= snoozeEndTime) {
    snoozeEndTime = millis() + 10 * 60000UL;
    tft.invertDisplay(true); 
    digitalWrite(ALARM_PIN, LOW); 
    stopAlarmAudio();
    alarmState = false;
    return;
  }

  if (y < 200) {
    return;
  }

  // Anche il touch è offsettato dal pixel shifting per mantenere assoluta precisione
  int by = 205 + pixelOffsetY, bw = 42, sp = 3;
  int bx = 5 + pixelOffsetX;
  auto inRect = [&](int tx, int rx, int rw) { return (tx >= rx && tx <= rx + rw); };

  bool tfChanged = false;
  if (inRect(x, bx, bw)) { pageBackward(); return; } bx += bw + sp;
  if (inRect(x, bx, bw)) { if(currentTimeFrame!=TF_2H){ currentTimeFrame=TF_2H; tfChanged=true; } } bx += bw + sp;
  if (inRect(x, bx, bw)) { if(currentTimeFrame!=TF_6H){ currentTimeFrame=TF_6H; tfChanged=true; } } bx += bw + sp;
  if (inRect(x, bx, bw)) { if(currentTimeFrame!=TF_12H){ currentTimeFrame=TF_12H; tfChanged=true; } } bx += bw + sp;
  if (inRect(x, bx, bw)) { if(currentTimeFrame!=TF_24H){ currentTimeFrame=TF_24H; tfChanged=true; } } bx += bw + sp;
  
  if (tfChanged) {
    historyEndTimestampMs = 0; 
    historyStack.clear(); 
    if (screenIsOn) displayMessage("Sincronizzazione", "Aggiornamento vista...", TFT_CYAN);
    fetchGlucoseData(); 
    return; 
  }
  
  if (inRect(x, bx, 45)) { 
    if (historyEndTimestampMs != 0) {
      historyEndTimestampMs = 0; 
      historyStack.clear(); 
      if (screenIsOn) displayMessage("Sincronizzazione", "Ritorno in diretta...", TFT_CYAN);
      fetchGlucoseData(); 
    }
    return; 
  } bx += 45 + sp;
  
  if (inRect(x, bx, 38)) { pageForward(); return; }
}

// ─── FETCH GLICEMIA E TOUCH ───────────────────────────────────────────────────
void handleTouch() {
  static bool wasTouched = false;
  static unsigned long lastHeldPollMs = 0;

  if (!screenIsOn) {
    if (!touchIrqFlag && digitalRead(INT_N_PIN) == HIGH) return;
    touchIrqFlag = false;
  } else {
    if (!wasTouched && !touchIrqFlag && digitalRead(INT_N_PIN) == HIGH) return;
    if (wasTouched && !touchIrqFlag && (millis() - lastHeldPollMs < 40UL)) return;
    lastHeldPollMs = millis();
    touchIrqFlag = false;
  }

  uint8_t touches = ft6336u.read_touch_number();

  if (touches == 0) {
    // Dito sollevato: resetta il timer del long press
    touchPressStart = 0;
    wasTouched = false;
    return;
  }

  // Prima volta che rileva il tocco: registra l'ora
  if (!wasTouched) {
    wasTouched = true;
    touchPressStart = millis();
  }
  
  // ─── LONG PRESS PRIVACY (800ms, zona orario in alto al centro) ─────────────
  // Funziona SOLO mentre il dito è tenuto premuto sull'area orario
  if (!inSettingsMenu && screenIsOn && touchPressStart > 0) {
    uint16_t rawX = ft6336u.read_touch1_x();
    uint16_t rawY = ft6336u.read_touch1_y();
    uint16_t touchX = rawY;
    uint16_t touchY = 240 - rawX;
    // Zona orario: circa centro-alto del display
    if (touchX > 60 && touchX < 260 && touchY < 80) {
      if (millis() - touchPressStart >= 800) {
        privacyMode = !privacyMode;
        touchPressStart = 0; // Consuma l'evento, non ripetere
        lastTouchTime = millis();
        if (historyCount > 0) {
          tft.fillScreen(tft.color565(15, 15, 15));
          redrawUI();
        }
        return;
      }
    }
  }

  if (millis() - lastTouchDebounce < 50) return;
  lastTouchDebounce = millis();
    
  // Mappatura tipica per ILI9341 in Landscape (Rotation 1)
  uint16_t rawX = ft6336u.read_touch1_x();
  uint16_t rawY = ft6336u.read_touch1_y();
  uint16_t touchX = rawY;
  uint16_t touchY = 240 - rawX;
    
  lastTouchTime = millis();
    
  if (inSettingsMenu) {
    handleSettingsTouch(touchX, touchY);
    return;
  }

  if (!screenIsOn) {
    int targetB = nightModeActive ? NIGHT_BRIGHTNESS : getNormalBrightness();
    turnScreenOn(targetB, true);
    lastTouchTime = millis();
    return;
  }

  // Controlla tap sull'icona impostazioni (ingranaggio in alto a destra)
  if (touchX >= 270 && touchY <= 50) {
    inSettingsMenu = true;
    drawSettingsMenu();
    return;
  }

  handleTouchButtons(touchX, touchY);
}

// ─── BATTERIA ────────────────────────────────────────────────────────────────
float readBatteryVoltageFiltered() {
  // Lettura a vuoto per stabilizzare il condensatore sample-and-hold sul partitore 200K/200K (GPIO 9)
  (void)analogReadMilliVolts(BAT_ADC_PIN);
  delay(1);

  const int N = 16;
  uint32_t samples[N];
  for (int i = 0; i < N; i++) {
    samples[i] = analogReadMilliVolts(BAT_ADC_PIN);
    delay(1);
  }
  // Ordina e fa la media degli 8 campioni centrali (scarta picchi di rumore ADC/Wi-Fi)
  for (int i = 1; i < N; i++) {
    uint32_t key = samples[i];
    int j = i - 1;
    while (j >= 0 && samples[j] > key) {
      samples[j + 1] = samples[j];
      j--;
    }
    samples[j + 1] = key;
  }
  uint32_t sumMv = 0;
  for (int i = 4; i < N - 4; i++) {
    sumMv += samples[i];
  }
  float avgMv = (float)sumMv / (float)(N - 8);
  // Partitore resistivo R14=200K / R15=200K sulla scheda Freenove 2.8" -> tarabile con BAT_DIVIDER_CAL
  return (avgMv * BAT_DIVIDER_CAL) / 1000.0f;
}

float voltageToLiPoPercent(float v) {
  struct BatPoint { float v; float pct; };
  // Curva reale di scarica Li-Po 3.7V sotto carico tipico ESP32-S3 + TFT (~140mA)
  static const BatPoint curve[] = {
    {3.30f,   0.0f},
    {3.45f,   5.0f},
    {3.55f,  10.0f},
    {3.62f,  20.0f},
    {3.67f,  30.0f},
    {3.71f,  40.0f},
    {3.75f,  50.0f},
    {3.80f,  60.0f},
    {3.87f,  70.0f},
    {3.95f,  80.0f},
    {4.04f,  90.0f},
    {4.12f, 100.0f}
  };
  const int numPts = sizeof(curve) / sizeof(curve[0]);
  if (v <= curve[0].v) return 0.0f;
  if (v >= curve[numPts - 1].v) return 100.0f;

  for (int i = 0; i < numPts - 1; i++) {
    if (v >= curve[i].v && v <= curve[i + 1].v) {
      float t = (v - curve[i].v) / (curve[i + 1].v - curve[i].v);
      return curve[i].pct + t * (curve[i + 1].pct - curve[i].pct);
    }
  }
  return 100.0f;
}

void checkBattery(bool forceImmediate) {
  unsigned long now = millis();
  if (!forceImmediate && batteryInitialized && (now - lastBatteryCheck < 3000UL)) return; // ogni 3 secondi
  // Evita di campionare subito dopo un burst HTTPS Wi-Fi (lascia 3s di assestamento)
  if (!forceImmediate && lastPollTime > 0 && (now - lastPollTime < 3000UL)) return;
  lastBatteryCheck = now;

  static float vSmooth      = 0.0f;
  static float vBase        = 0.0f;  // Baseline stabile a batteria (per evitare falsi positivi Wi-Fi)
  static bool  wallCharging = false;
  static bool  prevUsbHost  = false;
  static float vChargePeak  = 0.0f;
  static float chargeOffset = 0.20f; // Sovratensione tipica di carica TP4054 + cavi batteria (auto-calibrata)
  static unsigned long chargeStartMs    = 0;
  static bool          offsetCalibrated = false;
  static unsigned long lastPctRiseMs    = 0;
  static unsigned long lastPctDropMs    = 0;
  static int   highConfirm  = 0;
  static int   dropConfirm  = 0;
  static float plateauRefV  = 0.0f;
  static unsigned long plateauStartMs = 0;
  static float plateauDecay = 1.0f;

  float vRaw = readBatteryVoltageFiltered();

  if (!batteryInitialized) {
    vSmooth          = vRaw;
    vBase            = vRaw;
    wallCharging     = false;
    vChargePeak      = vRaw;
    chargeOffset     = 0.20f;
    chargeStartMs    = 0;
    offsetCalibrated = false;
    lastPctRiseMs    = now;
    lastPctDropMs    = now;
    highConfirm      = 0;
    dropConfirm      = 0;
    plateauRefV      = 0.0f;
    plateauStartMs   = 0;
    plateauDecay     = 1.0f;
  } else {
    // Filtro EMA forte: elimina completamente le oscillazioni da carico Wi-Fi/display
    vSmooth = vSmooth * 0.88f + vRaw * 0.12f;
  }
  batteryVoltage = vSmooth;

  // 1) Rilevamento diretto porta USB tramite periferiche USB-Serial-JTAG (PC / Hub)
  bool usbHost = false;
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  usbHost = Serial.isPlugged();
#endif

  // Se era collegato a PC e viene scollegato, azzera subito anche lo stato wallCharging
  if (prevUsbHost && !usbHost) {
    wallCharging = false;
    highConfirm = 0;
    dropConfirm = 0;
    vBase = vRaw;
  }
  prevUsbHost = usbHost;

  // 2) Rilevamento caricabatterie da muro (senza dati USB) con conferma multipla anti-falsi-positivi
  bool backlightJustTurnedOff = (lastScreenOffMs > 0) && (now - lastScreenOffMs < 10000UL);

  if (!usbHost) {
    if (!wallCharging) {
      // Un calo da Wi-Fi va GIU' e torna alla baseline: NON sale mai di +85mV sopra la baseline stabile!
      bool isSaturation = (vRaw >= 4.20f);
      bool isRealStepUp = (!backlightJustTurnedOff && batteryInitialized && (vRaw >= vBase + 0.085f));
      if (isSaturation || isRealStepUp) {
        highConfirm++;
        if (highConfirm >= 3) { // Confermato per ~9 secondi consecutivi
          wallCharging = true;
          vChargePeak = vRaw;
          dropConfirm = 0;
        }
      } else {
        highConfirm = 0;
        // La baseline segue lentamente verso il basso (o resta stabile), mai su picchi rapidi
        vBase = vBase * 0.96f + vRaw * 0.04f;
      }
    } else {
      if (vRaw > vChargePeak) vChargePeak = vRaw;
      // Tollera il normale rilassamento a fine carica CV del TP4054 senza sganciare prematuramente
      if ((vRaw <= vChargePeak - 0.120f) || (vChargePeak >= 4.14f && vRaw < 4.05f)) {
        dropConfirm++;
        if (dropConfirm >= 2) { // Scollegamento confermato per ~6 secondi
          wallCharging = false;
          highConfirm = 0;
          dropConfirm = 0;
          vBase = vRaw;
        }
      } else {
        dropConfirm = 0;
      }
    }
  } else {
    highConfirm = 0;
    dropConfirm = 0;
  }

  bool prevUsb     = isUsbConnected;
  bool prevLow     = lowBattery;
  int  prevDispPct = (int)roundf(batteryPercent);

  isUsbConnected = usbHost || wallCharging;

  // Transizione batteria -> in carica: avvia auto-calibrazione del salto di tensione di questa batteria
  if (isUsbConnected && !prevUsb) {
    chargeStartMs = now;
    offsetCalibrated = false;
    lastPctRiseMs = now;
    plateauRefV = 0.0f;
    plateauStartMs = 0;
    plateauDecay = 1.0f;
  }
  if (!isUsbConnected) {
    plateauRefV = 0.0f;
    plateauStartMs = 0;
    plateauDecay = 1.0f;
  }
  // Dopo ~15 secondi in carica, misura l'effettivo salto di tensione (vRaw - vBase)
  if (isUsbConnected && !offsetCalibrated && batteryInitialized && (now - chargeStartMs >= 15000UL)) {
    float measuredJump = vRaw - vBase;
    if (measuredJump >= 0.10f && measuredJump <= 0.35f) {
      chargeOffset = measuredJump;
    } else {
      chargeOffset = 0.20f;
    }
    offsetCalibrated = true;
  }

  // Rilevamento plateau a fine carica CV: se vSmooth >= 4.12V varia < 10mV per 15 minuti, azzera gradualmente l'offset
  if (isUsbConnected && batteryInitialized && vSmooth >= 4.12f) {
    if (plateauStartMs == 0 || fabsf(vSmooth - plateauRefV) >= 0.010f) {
      plateauRefV = vSmooth;
      plateauStartMs = now;
    } else if (now - plateauStartMs >= 15UL * 60000UL) {
      plateauDecay = max(0.0f, plateauDecay - 0.02f);
    }
  } else if (isUsbConnected) {
    plateauRefV = 0.0f;
    plateauStartMs = 0;
    plateauDecay = 1.0f;
  }

  // Compensazione sovratensione di carica TP4054 (auto-calibrata, decade fino a 0.00V verso 4.18V)
  float vEffective = vSmooth;
  if (isUsbConnected) {
    if (vSmooth >= 4.18f) {
      vEffective = 4.12f; // 100% reale a fine carica CV
    } else {
      float offset = chargeOffset;
      if (vSmooth > 4.10f) {
        // In fase CV (4.10V -> 4.18V) la corrente di carica cala e l'offset decade fino a 0.00V
        float t = (vSmooth - 4.10f) / (4.18f - 4.10f);
        offset = chargeOffset * (1.0f - t);
      }
      offset *= plateauDecay;
      vEffective = vSmooth - offset;
    }
  }

  float targetPct = voltageToLiPoPercent(vEffective);
  if (!batteryInitialized) {
    batteryPercent = targetPct;
    batteryInitialized = true;
  } else if (isUsbConnected) {
    // Tarato su batteria 1100mAh con TP4054 a ~290mA; consente il passaggio finale fino al 100%
    unsigned long riseIntervalMs = (vSmooth >= 4.15f) ? 120000UL : 130000UL;
    bool canStepUp = (targetPct >= batteryPercent + 1.5f) ||
                     (targetPct >= 99.5f && batteryPercent < 100.0f);
    if (canStepUp && (now - lastPctRiseMs >= riseIntervalMs)) {
      batteryPercent = min(100.0f, batteryPercent + 1.0f);
      lastPctRiseMs = now;
    }
  } else {
    // A batteria: scende solo gradualmente (al max -1% ogni 20s, mai rimbalzi verso l'alto)
    if (targetPct <= batteryPercent - 1.5f && (now - lastPctDropMs >= 20000UL)) {
      batteryPercent = max(0.0f, batteryPercent - 1.0f);
      lastPctDropMs = now;
    }
  }
  batteryPercent = constrain(batteryPercent, 0.0f, 100.0f);
  lowBattery = (batteryPercent < 15.0f && !isUsbConnected);

  int newDispPct = (int)roundf(batteryPercent);
  static unsigned long lastBatLogMs = 0;
  if (forceImmediate || prevUsb != isUsbConnected || (now - lastBatLogMs >= 30000UL)) {
    lastBatLogMs = now;
    DBG_PRINTF("[BAT] raw=%.3fV smooth=%.3fV base=%.3fV -> %d%%%s\n",
               vRaw, vSmooth, vBase, newDispPct,
               isUsbConnected ? " [IN CARICA]" : (lowBattery ? " [LOW!]" : ""));
  }

  // Aggiorna subito la barra superiore se cambia percentuale o stato carica
  if (!forceImmediate && (newDispPct != prevDispPct || prevUsb != isUsbConnected || prevLow != lowBattery)) {
    if (screenIsOn && !inSettingsMenu && !inAPMode && historyCount > 0) {
      redrawUI();
    }
  }
}

void printPowerDiag() {
#if POWER_DIAG_LOG
  static unsigned long lastDiagMs = 0;
  unsigned long now = millis();
  if (now - lastDiagMs < 5000UL) return;
  lastDiagMs = now;

  uint16_t adcRaw = analogRead(BAT_ADC_PIN);
  uint32_t adcMv  = analogReadMilliVolts(BAT_ADC_PIN);
  float vCalc     = (adcMv * BAT_DIVIDER_CAL) / 1000.0f;

  bool usbHost = false;
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  usbHost = Serial.isPlugged();
#endif

  long nextPollSec = (long)(nextPollTimeMs - now) / 1000L;
  Serial.printf(
    "[DIAG] rawADC=%u | pinMv=%umV | vCalc=%.3fV | vSmooth=%.3fV | pct=%.1f%% | "
    "chg=%d(usbHost=%d) | mode=%d | scr=%d(BL=%d) | wifi=%d(rssi=%d,mslp=%d) | "
    "cpu=%uMHz | ap=%d | stale=%d | heap=%u | nextPoll=%lds(r=%d)\n",
    adcRaw, adcMv, vCalc, batteryVoltage, batteryPercent,
    isUsbConnected, usbHost, POWER_MODE, screenIsOn, currentBrightness,
    (int)WiFi.status(), (WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0),
    modemSleepActive, getCpuFrequencyMhz(), inAPMode, isStale,
    ESP.getFreeHeap(), nextPollSec, pollRetryCount
  );
#endif
}

// ─── NIGHT MODE ───────────────────────────────────────────────────────────────
void updateNightMode() {
  if (millis() - lastNightCheck < 60000UL) return; // ogni minuto
  lastNightCheck = millis();

  time_t nowT = time(nullptr);
  if (nowT < 86400) return; // NTP non ancora sincronizzato
  struct tm* t = localtime(&nowT);
  int hhmm = t->tm_hour * 100 + t->tm_min;

  bool inNight = (hhmm >= 2330 || hhmm < 700); // 23:30 → 07:00
  if (inNight != nightModeActive) {
    nightModeActive = inNight;
    DBG_PRINTF("[NIGHT] %s\n", nightModeActive ? "ON" : "OFF");
    // Applica luminosità immediata solo se lo schermo è acceso
    if (screenIsOn) {
      int targetB = nightModeActive ? NIGHT_BRIGHTNESS : getNormalBrightness();
      ledcWrite(BACKLIGHT_CHAN, targetB);
      currentBrightness = targetB;
    }
  }
}

void turnScreenOff() {
  for (int b = currentBrightness; b >= 0; b -= 5) {
    ledcWrite(BACKLIGHT_CHAN, b);
    delay(10);
  }
  ledcWrite(BACKLIGHT_CHAN, 0);
  currentBrightness = 0;

  tft.writecommand(ILI9341_DISPOFF);
  tft.writecommand(ILI9341_SLPIN);

  screenIsOn = false;
  lastScreenOffMs = millis();

  bool isCritical = (lastGlucose > 0) && (lastGlucose < GLUCOSE_RED_LOW || lastGlucose > GLUCOSE_RED_HIGH) && !isStale;
  bool isSnoozed  = (millis() < snoozeEndTime);
  if (!isCritical || isSnoozed) {
    ledSetColor(0, 0, 0);
    lastStaticLedGlucose = -99;
  }
}

void turnScreenOn(int targetBrightness, bool doRedraw) {
  if (!screenIsOn) {
    tft.writecommand(ILI9341_SLPOUT);
    delay(120);
    tft.writecommand(ILI9341_DISPON);
    screenIsOn = true;
    lastStaticLedGlucose = -1;
    if (doRedraw && historyCount > 0 && !inSettingsMenu && !inAPMode && !lanOtaActive) {
      needFullRedraw = true;
      redrawUI();
    }
  }
  currentBrightness = targetBrightness;
  ledcWrite(BACKLIGHT_CHAN, targetBrightness);
}

void handleBacklight() {
  unsigned long now = millis();
  bool isCritical = (lastGlucose > 0) && (lastGlucose < GLUCOSE_RED_LOW || lastGlucose > GLUCOSE_RED_HIGH) && !isStale;
  bool isSnoozed  = (now < snoozeEndTime);
  bool isNormal   = (lastGlucose >= GLUCOSE_RED_LOW && lastGlucose <= GLUCOSE_YELLOW_THRESHOLD) && !isStale;
  
  if (isCritical && !isSnoozed) {
    if (!screenIsOn) {
      turnScreenOn(255, true); // Sempre a piena luminosità in emergenza
      lastTouchTime = now;     // Reset timer così il fade non parte subito
    }
    alarmWakeOverride = true; // Blocca lo spegnimento finché l'utente non fa Snooze
  } else {
    alarmWakeOverride = false; // Allarme rientrato o in snooze, riabilita il timer normale
    // Il timeout scatta per QUALSIASI stato non critico: verde, giallo, stale, o snoozed
    if (screenIsOn) {
      // Adatta la luminosità diurna automaticamente tra batteria e USB
      if (!nightModeActive) {
        int desiredB = getNormalBrightness();
        if (currentBrightness != desiredB) {
          ledcWrite(BACKLIGHT_CHAN, desiredB);
          currentBrightness = desiredB;
        }
      }
      // Night Mode: abbassa luminosità solo se glicemia nella norma
      if (isNormal && nightModeActive && currentBrightness > NIGHT_BRIGHTNESS) {
        for (int b = currentBrightness; b >= NIGHT_BRIGHTNESS; b -= 5) {
          ledcWrite(BACKLIGHT_CHAN, b);
          delay(8);
        }
        ledcWrite(BACKLIGHT_CHAN, NIGHT_BRIGHTNESS);
        currentBrightness = NIGHT_BRIGHTNESS;
      } else if (POWER_MODE == 1) {
        // Mode 1: spegni schermo dopo 3 minuti ma tieni il WiFi connesso
        unsigned long timeoutMs = 180000UL;
        if (!alarmWakeOverride && (now - lastTouchTime > timeoutMs)) {
          turnScreenOff();
        }
      } else if (POWER_MODE == 2) {
        // Mode 2: MODEM SLEEP
        // Step 1 — spegni schermo dopo 1 minuto di inattività
        if (!alarmWakeOverride && (now - lastTouchTime > 60000UL)) {
          if (screenIsOn) {
            turnScreenOff();
          }
          // Step 2 — disconnetti il WiFi (senza cancellare le credenziali STA) per risparmiare energia
          if (!modemSleepActive && !screenIsOn) {
            DBG_PRINTLN("[POWER] Modem Sleep: disconnessione WiFi per risparmio energia");
            WiFi.disconnect(false);
            WiFi.mode(WIFI_OFF);
            modemSleepActive = true;
            modemSleepStartMs = now;
          }
        }
      }
    }
  }
}

// ─── FETCH GLICEMIA (SOLO RAM, TLS VERIFICATO, TOKEN NVS) ──────────────────────
void fetchGlucoseData(bool isScheduledPoll) {
  if (inSettingsMenu || lanOtaActive) {
    esp_task_wdt_reset(); // Evita riavvii nel menu settings / OTA
    return;
  }

  CpuBoostGuard cpuBoost;
  struct TlsCleanupGuard {
    WiFiClientSecure& cli;
    ~TlsCleanupGuard() { cli.stop(); }
  } tlsCleanup{nsSecureClient};

  auto scheduleRetryOrFallback = [&]() {
    if (!isScheduledPoll) return;
    if (pollRetryCount < POLL_MAX_RETRIES) {
      pollRetryCount++;
      nextPollTimeMs = millis() + POLL_RETRY_INTERVAL_MS;
    } else {
      pollRetryCount = 0;
      nextPollTimeMs = millis() + POLL_FALLBACK_INTERVAL_MS;
    }
  };

  // Previene lo schermo bloccato sul colore chiaro (invertito) durante l'attesa del fetch
  tft.invertDisplay(true);
  esp_task_wdt_reset(); // Feed WDT a inizio chiamata lungo

  DBG_PRINTF("\n[DEBUG] === INIZIO FETCH GLUCOSE ===\n");
  DBG_PRINTF("[DEBUG] Free Heap: %u | Max Alloc: %u\n", ESP.getFreeHeap(), ESP.getMaxAllocHeap());

  if (inAPMode) {
    DBG_PRINTLN("[DEBUG] inAPMode attivo, esco da fetchGlucoseData.");
    return;
  }

  auto handleOfflineRamFallback = [&](const char* errTitle, const char* errSub) {
    isOfflineMode = true;
    isStale = true;
    if (historyCount > 0) {
      if (screenIsOn) redrawUI();
    } else if (screenIsOn) {
      displayMessage(errTitle, errSub, TFT_RED);
    }
  };

  if (WiFi.status() != WL_CONNECTED) {
    DBG_PRINTLN("[DEBUG] WiFi non connesso.");
    WiFi.reconnect(); // tenta riconnessione non bloccante
    scheduleRetryOrFallback();
    handleOfflineRamFallback("Nessuna Connessione", "In attesa della rete...");
    return;
  }

  // Assicura orario NTP valido prima dell'handshake TLS (validazione date certificati)
  if (time(nullptr) < 1700000000L) {
    syncNTP();
    esp_task_wdt_reset();
  }

  if (screenIsOn) ledSetColor(0, 0, 255); // BLU durante il caricamento solo a schermo acceso
  if (screenIsOn && historyCount == 0) displayMessage("Sincronizzazione", "Download storico...", TFT_CYAN);

  auto performNsGet = [&](const String& baseUrl, int timeoutMs, bool sendAsApiSecret, String& outPayload) -> int {
    HTTPClient h;
    h.setReuse(true);
    String reqUrl = (savedNsToken.length() > 0 && !sendAsApiSecret)
                        ? appendNsToken(baseUrl)
                        : baseUrl;
    h.begin(nsSecureClient, reqUrl);
    h.setTimeout(timeoutMs);
    if (savedNsToken.length() > 0 && sendAsApiSecret) {
      h.addHeader("api-secret", sha1HexLower(savedNsToken));
    }
    esp_task_wdt_reset();
    int code = h.GET();
    esp_task_wdt_reset();
    if (code == 200) {
      outPayload = h.getString();
    } else {
      nsSecureClient.stop();
    }
    h.end();
    return code;
  };

  { // --- BLOCCO SCOPE MEMORIA STORICO ---
    String baseUrl = String(SERVER_URL_BASE) + "?count=" + String(currentTimeFrame);
    if (historyEndTimestampMs > 0) {
      baseUrl += "&find[date][$lt]=" + String(historyEndTimestampMs);
    }

    String payload;
    DBG_PRINTLN("[DEBUG] HTTP GET Storico (TLS verificato)");
    int httpCode = performNsGet(baseUrl, 15000, useApiSecretHeader, payload);
    if (httpCode == 401 && savedNsToken.length() > 0) {
      // Fallback automatico tra Read-Only Token (?token=...) e API_SECRET (header api-secret SHA-1)
      bool altMode = !useApiSecretHeader;
      DBG_PRINTLN("[DEBUG] 401 ricevuto, ritento con modalita auth alternativa...");
      httpCode = performNsGet(baseUrl, 15000, altMode, payload);
      if (httpCode == 200) {
        useApiSecretHeader = altMode;
      }
    }
    DBG_PRINTF("[DEBUG] HTTP Code Storico: %d\n", httpCode);

    if (httpCode != 200) {
      Serial.printf("[HTTP] Errore storico: %d (token %s)\n",
                    httpCode, savedNsToken.length() > 0 ? "impostato" : "vuoto");
      scheduleRetryOrFallback();
      if (httpCode == 401) {
        authError401 = true;
        if (savedNsToken.length() == 0) {
          handleOfflineRamFallback("Token Non Impostato", "Tocca per Setup (401)");
        } else {
          handleOfflineRamFallback("Token Rifiutato (401)", "Tocca per cambiare Token");
        }
      } else {
        handleOfflineRamFallback("Errore di Rete", String("HTTP " + String(httpCode)).c_str());
      }
      return;
    }
    authError401 = false;

    DBG_PRINTF("[DEBUG] Payload scaricato: %u bytes\n", payload.length());

    // Ottimizzazione Memoria: Filtra l'albero JSON al volo
    JsonDocument filter;
    filter[0]["sgv"] = true;
    filter[0]["date"] = true;
    filter[0]["direction"] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload, DeserializationOption::Filter(filter));

    if (err) {
      Serial.printf("[JSON] Errore storico: %s\n", err.c_str());
      scheduleRetryOrFallback();
      handleOfflineRamFallback("Errore JSON", "Formato non valido");
      return;
    }

    JsonArray array = doc.as<JsonArray>();
    int newCount = array.size();

    if (newCount == 0) {
      DBG_PRINTLN("[DEBUG] Nessun dato dallo storico (array vuoto).");
      if (historyEndTimestampMs != 0) {
        if (screenIsOn) displayMessage("Fine Storico", "Nessun dato precedente", TFT_ORANGE);
        delay(1500);
        if (!historyStack.empty()) {
          historyEndTimestampMs = historyStack.back();
          historyStack.pop_back();
        } else {
          historyEndTimestampMs = 0;
        }
        fetchGlucoseData(false);
      } else {
        scheduleRetryOrFallback();
        if (screenIsOn) redrawUI();
      }
      return;
    }

    historyCount = newCount;

    for (int i = 0; i < historyCount && i < MAX_HISTORY_POINTS; i++) {
      glucoseHistory[i].sgv = array[i]["sgv"].as<int>();
      glucoseHistory[i].timestamp = array[i]["date"].as<long long>();
    }

    if (historyEndTimestampMs == 0 && historyCount > 0) {
      lastGlucose = glucoseHistory[0].sgv;
      lastReadingTimestampMs = glucoseHistory[0].timestamp;
      latestDirection = array[0]["direction"] | "Flat";
      int glucose2 = historyCount > 1 ? glucoseHistory[1].sgv : lastGlucose;
      latestDelta = lastGlucose - glucose2;

      time_t nowTime; time(&nowTime);
      long long currentMs = (long long)nowTime * 1000LL;
      int ageMins = (currentMs - lastReadingTimestampMs) / 60000LL;
      isStale = (ageMins > 10);
      isOfflineMode = false;

      if (lastReadingTimestampMs != lastSyncedDateMs) {
        lastSyncedDateMs = lastReadingTimestampMs;
        pollRetryCount = 0;
        nextPollTimeMs = millis() + POLL_SYNC_INTERVAL_MS;
      } else if (isScheduledPoll) {
        scheduleRetryOrFallback();
      }
    }
  } // --- FINE BLOCCO SCOPE

  DBG_PRINTF("[DEBUG] Scope Storico Chiuso. Free Heap: %u\n", ESP.getFreeHeap());

  // Acquisizione Dati Predittivi SOLO quando lo schermo è acceso
  predictCount = 0;
  if (historyEndTimestampMs == 0 && screenIsOn) {
    String urlPred = String(SERVER_URL_BASE);
    urlPred.replace("v1/entries.json", "v2/properties");
    int qIdx = urlPred.indexOf('?');
    if (qIdx > 0) urlPred = urlPred.substring(0, qIdx);

    String payloadPred;
    DBG_PRINTLN("[DEBUG] HTTP GET Predittivo (TLS verificato)");
    int httpCodePred = performNsGet(urlPred, 10000, useApiSecretHeader, payloadPred);
    DBG_PRINTF("[DEBUG] HTTP Code Predittivo: %d\n", httpCodePred);

    if (httpCodePred == 200) {
      { // --- BLOCCO SCOPE MEMORIA PREDIZIONI ---
        DBG_PRINTF("[DEBUG] Payload predittivo: %u bytes\n", payloadPred.length());

        JsonDocument filterPred;
        filterPred["ar2"]["forecast"]["predictBGs"][0]["mills"] = true;
        filterPred["ar2"]["forecast"]["predictBGs"][0]["mgdl"] = true;

        JsonDocument docPred;
        DeserializationError errPred = deserializeJson(docPred, payloadPred, DeserializationOption::Filter(filterPred));

        if (!errPred) {
          JsonArray predVals = docPred["ar2"]["forecast"]["predictBGs"];
          predictCount = 0;
          for (int i = 0; i < predVals.size() && i < MAX_PREDICT_POINTS; i++) {
            predictHistory[i].sgv = predVals[i]["mgdl"].as<int>();
            predictHistory[i].timestamp = predVals[i]["mills"].as<long long>();
            predictCount++;
          }
          DBG_PRINTF("[DEBUG] Punti predittivi estratti: %d\n", predictCount);
        } else {
          DBG_PRINTF("[DEBUG] ERRORE JSON PREDITTIVO: %s\n", errPred.c_str());
        }
      } // --- FINE BLOCCO ---
    }
  }

  DBG_PRINTLN("[DEBUG] === FINE FETCH. Chiamo redrawUI() ===");
  if (screenIsOn) redrawUI();
  lastStaticLedGlucose = -1; // Forza l'aggiornamento del LED nel loop
}

// ─── DIAGNOSTICA E WATCHDOG ───────────────────────────────────────────────────
void initWatchdog() {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  esp_task_wdt_config_t wdt_config = {
      .timeout_ms = 30000,
      .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
      .trigger_panic = true,
  };
  esp_task_wdt_init(&wdt_config);
#else
  esp_task_wdt_init(30, true);
#endif
  esp_task_wdt_add(NULL); // Aggiunge il loop corrente al WDT
  DBG_PRINTLN("[WDT] Watchdog hardware inizializzato a 30 secondi.");
}

void checkPreviousCrash() {
  if (!LittleFS.begin(true)) {
    Serial.println("[LOG] Impossibile montare LittleFS");
    return;
  }

  // Zero dati glicemici su Flash: rimuove eventuali residui di vecchie cache
  if (LittleFS.exists("/history_cache.json")) {
    LittleFS.remove("/history_cache.json");
  }

  esp_reset_reason_t reason = esp_reset_reason();

  // Stampa log precedenti solo in modalità debug
  if (LittleFS.exists("/crash_log.txt")) {
    fs::File logFile = LittleFS.open("/crash_log.txt", "r");
    if (logFile) {
#if DEBUG_LOGS
      Serial.println("\n[LOG] --- PREVIOUS CRASH LOGS ---");
      while (logFile.available()) {
        Serial.write(logFile.read());
      }
      Serial.println("[LOG] ---------------------------\n");
#endif
      size_t sz = logFile.size();
      logFile.close();
      if (sz > 4096) {
        LittleFS.remove("/crash_log.txt");
        DBG_PRINTLN("[LOG] File log pulito (limite superato).");
      }
    }
  }

  // Se è stato un crash o timeout WDT, scrivi sul log
  if (reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT) {
    fs::File logFile = LittleFS.open("/crash_log.txt", "a");
    if (logFile) {
      String reasonStr = "Sconosciuto";
      if (reason == ESP_RST_PANIC) reasonStr = "Eccezione/Panic";
      else if (reason == ESP_RST_INT_WDT) reasonStr = "Interrupt WDT";
      else if (reason == ESP_RST_TASK_WDT) reasonStr = "Task WDT";
      else if (reason == ESP_RST_WDT) reasonStr = "Other WDT";

      logFile.printf("CRASH RILEVATO alla ripartenza! Motivo: %s - Free Heap: %u\n", reasonStr.c_str(), ESP.getFreeHeap());
      logFile.close();
      DBG_PRINTLN("[LOG] Info di crash salvate in LittleFS.");
    }
  } else {
    DBG_PRINTF("[LOG] Avvio normale. Reset reason: %d\n", reason);
  }
}

// ─── AGGIORNAMENTI OTA LAN ON-DEMAND (FINESTRA 5 MIN + OTP) ──────────────────
void drawLanOtaScreen() {
  tft.fillScreen(tft.color565(15, 15, 20));
  tft.setTextColor(tft.color565(60, 220, 150));
  tft.drawCentreString("OTA LAN ATTIVO (5m)", 160, 16, 4);

  String ipLine = "IP: " + WiFi.localIP().toString();
  tft.setTextColor(TFT_WHITE);
  tft.drawCentreString(ipLine.c_str(), 160, 56, 2);
  tft.setTextColor(tft.color565(160, 160, 160));
  tft.drawCentreString("Host: SweetSync-Monitor", 160, 78, 2);

  tft.setTextColor(TFT_CYAN);
  tft.drawCentreString("Password OTP (6 cifre):", 160, 110, 2);
  tft.setTextColor(TFT_YELLOW);
  tft.drawCentreString(lanOtaPin.c_str(), 160, 134, 4);

  tft.fillRoundRect(60, 195, 200, 35, 8, tft.color565(180, 50, 50));
  tft.setTextColor(TFT_WHITE);
  tft.drawCentreString("CHIUDI OTA", 160, 204, 2);
}

void stopLanOta(bool returnToSettings) {
  if (lanOtaActive) {
    ArduinoOTA.end();
    lanOtaActive = false;
    lanOtaPin = "";
    DBG_PRINTLN("[OTA] Finestra LAN OTA chiusa.");
  }
  setCpuSlow();
  if (returnToSettings && inSettingsMenu) {
    lastTouchTime = millis();
    drawSettingsMenu();
  }
}

void startLanOtaWindow() {
  if (WiFi.status() != WL_CONNECTED) {
    tft.fillScreen(TFT_RED);
    tft.setTextColor(TFT_WHITE);
    tft.drawCentreString("Wi-Fi Non Connesso!", 160, 100, 4);
    delay(2000);
    drawSettingsMenu();
    return;
  }

  setCpuFast();
  lanOtaPin = generateRandomPass(6, true); // OTP numerico casuale a 6 cifre (mai stampato su Serial!)
  ArduinoOTA.setHostname("SweetSync-Monitor");
  ArduinoOTA.setPassword(lanOtaPin.c_str());

  ArduinoOTA.onStart([]() {
    String type = (ArduinoOTA.getCommand() == U_FLASH) ? "Sketch" : "Filesystem";

    turnScreenOn(255, false);

    tft.fillScreen(tft.color565(15, 15, 20));
    tft.setTextColor(TFT_WHITE);
    tft.drawCentreString("AGGIORNAMENTO OTA", 160, 40, 4);
    tft.drawCentreString(type.c_str(), 160, 70, 2);
    tft.drawRect(28, 118, 264, 24, TFT_WHITE);
    esp_task_wdt_reset();
  });

  ArduinoOTA.onEnd([]() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_GREEN);
    tft.drawCentreString("COMPLETATO!", 160, 100, 4);
    tft.drawCentreString("Riavvio...", 160, 140, 2);
  });

  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    int percentage = (total > 0) ? (int)((uint64_t)progress * 100ULL / (uint64_t)total) : 0;
    percentage = constrain(percentage, 0, 100);
    int barWidth = (260 * percentage) / 100;

    tft.fillRect(30, 120, barWidth, 20, tft.color565(0, 220, 100));

    char buf[10];
    sprintf(buf, "%d%%", percentage);
    tft.fillRect(140, 150, 40, 20, tft.color565(15, 15, 20));
    tft.setTextColor(TFT_WHITE);
    tft.drawCentreString(buf, 160, 150, 2);

    esp_task_wdt_reset(); // Previene il reset hardware durante il flash
  });

  ArduinoOTA.onError([](ota_error_t error) {
    tft.fillScreen(TFT_RED);
    tft.setTextColor(TFT_WHITE);
    tft.drawCentreString("ERRORE OTA!", 160, 100, 4);
    if (error == OTA_AUTH_ERROR) tft.drawCentreString("Password Errata", 160, 140, 2);
    else if (error == OTA_BEGIN_ERROR) tft.drawCentreString("Errore Inizio", 160, 140, 2);
    else if (error == OTA_CONNECT_ERROR) tft.drawCentreString("Errore Connessione", 160, 140, 2);
    else if (error == OTA_RECEIVE_ERROR) tft.drawCentreString("Errore Ricezione", 160, 140, 2);
    else if (error == OTA_END_ERROR) tft.drawCentreString("Errore Fine", 160, 140, 2);
    delay(2000);
    drawLanOtaScreen();
  });

  ArduinoOTA.begin();
  lanOtaActive = true;
  lanOtaStartMs = millis();
  lastTouchTime = millis();
  drawLanOtaScreen();
  DBG_PRINTLN("[OTA] Finestra LAN OTA avviata (5 min).");
}

// ─── SETUP E LOOP ─────────────────────────────────────────────────────────────
void setup() {
  setCpuFrequencyMhz(160); // 160MHz all'avvio per inizializzazione, Wi-Fi e TLS rapidi
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);

  // Configura il client TLS persistente una sola volta
  nsSecureClient.setCACert(ROOT_CA_BUNDLE);
  nsSecureClient.setTimeout(15);

  // Logger e Watchdog vanno prima del resto, così logghiamo eventuali instabilità precoci
  checkPreviousCrash();
  initWatchdog();

  loadSettingsFromFlash();

  // Setup TFT e Backlight
  tft.init();
  tft.setRotation(1); // Landscape
  
  ledcSetup(BACKLIGHT_CHAN, 5000, 8);
  ledcAttachPin(TFT_BL, BACKLIGHT_CHAN);
  currentBrightness = BAT_BRIGHTNESS;
  ledcWrite(BACKLIGHT_CHAN, currentBrightness);

  // Setup Touch con interrupt + Monitor Mode e Audio (Wire condiviso)
  Wire.begin(I2C_SDA, I2C_SCL);
  ft6336u.begin();
  pinMode(INT_N_PIN, INPUT_PULLUP);
  ft6336u.write_ctrl_mode(switch_to_monitor_mode);
  attachInterrupt(digitalPinToInterrupt(INT_N_PIN), onTouchISR, FALLING);
  setupAudio();
  
  // Setup LED WS2812 con Adafruit NeoPixel (luminosità 45: ben visibile, risparmia ~20-30mA)
  strip.begin();
  strip.setBrightness(45);
  
  // Animazione iniziale SweetSync
  displayMessage("SweetSync", "Avvio sistema...", TFT_CYAN);
  for(int i = 0; i <= 255; i += 10) {
    ledSetColor(0, 0, i);
    delay(15);
  }
  ledSetColor(0, 0, 0);

  pinMode(ALARM_PIN, OUTPUT);
  digitalWrite(ALARM_PIN, LOW);

  // Prima lettura reale della batteria subito all'avvio (dopo stabilizzazione USB e alimentazione)
  checkBattery(true);

  // Setup Rete e Tempo (ArduinoOTA NON parte in automatico: solo on-demand da Impostazioni)
  if (connectOrSetupWiFi()) {
    syncNTP();
    // Ricalibra la lettura iniziale batteria sotto carico reale Wi-Fi attivo
    batteryInitialized = false;
    checkBattery(true);
    setCpuSlow();
  }
}

void checkUiTimeout() {
  if (inSettingsMenu && !lanOtaActive && (millis() - lastTouchTime > 60000UL)) {
    inSettingsMenu = false;
    saveSettingsToFlash();
    tft.fillScreen(tft.color565(15, 15, 15));
    redrawUI();
  }
}

void loop() {
  esp_task_wdt_reset(); // === FEED WATCHDOG COSTANTE ===

  // Gestione ArduinoOTA SOLO quando attivato on-demand dall'utente (finestra 5 min)
  if (lanOtaActive) {
    if (WiFi.status() == WL_CONNECTED) {
      ArduinoOTA.handle();
    }
    handleTouch(); // Permette di premere "CHIUDI OTA"
    if (millis() - lanOtaStartMs >= LAN_OTA_WINDOW_MS) {
      stopLanOta(true);
    }
    delay(10);
    return;
  }

  // LOGICA DI ROLLBACK (Anti-Brick Validation)
  // Confermiamo il firmware come valido solo se si è connesso e ha girato stabilmente per 30 secondi.
  // Altrimenti, in caso di crash/bootloop, l'ESP32 tornerà alla vecchia partizione al prossimo riavvio.
  static bool appValidMarked = false;
  if (!appValidMarked && WiFi.status() == WL_CONNECTED && millis() > 30000UL) {
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state;
    if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK) {
      if (ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
        DBG_PRINTLN("[OTA] Firmware stabile! Rollback automatico cancellato. App convalidata.");
      }
    }
    appValidMarked = true; // Controllo effettuato, non ripeterlo
  }

  if (inAPMode) {
    dnsServer.processNextRequest();
    server.handleClient();
    handleTouch(); // Permette di cliccare "Annulla / Riprova"
    // Timeout automatico 5 minuti: chiude AP e riprova Wi-Fi (es. router riavviato)
    if (millis() - apModeStartMs >= AP_TIMEOUT_MS) {
      server.stop();
      dnsServer.stop();
      inAPMode = false;
      WiFi.softAPdisconnect(true);
      if (connectOrSetupWiFi()) {
        if (time(nullptr) < 1700000000L) syncNTP();
        redrawUI();
        setCpuSlow();
      }
    }
    delay(10);
    return;
  }

  unsigned long now = millis();

  checkBattery();
  printPowerDiag();
  updateNightMode();
  checkUiTimeout();
  applyPixelShift();
  handleTouch();
  handleBacklight();

  // ─── MODEM SLEEP RECONNECT CYCLE ─────────────────────────────────────────────
  // 1) Se l'utente tocca lo schermo (o un allarme sveglia il display), esci SUBITO dal modem sleep!
  if (modemSleepActive && (screenIsOn || alarmWakeOverride || POWER_MODE != 2)) {
    DBG_PRINTLN("[POWER] Modem Sleep interrotto: riattivo WiFi.");
    modemSleepActive = false;
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(WIFI_PS_MAX_MODEM);
    WiFi.setTxPower(WIFI_POWER_15dBm);
    if (savedWifiSSID.length() > 0) WiFi.begin(savedWifiSSID.c_str(), savedWifiPass.c_str());
    else WiFi.reconnect();
  }

  // 2) In POWER_MODE 2 con schermo spento: si sveglia su nextPollTimeMs (sync 5 min / retry 25s).
  if (POWER_MODE == 2 && modemSleepActive && !alarmWakeOverride) {
    if ((long)(now - nextPollTimeMs) >= 0) {
      DBG_PRINTLN("[POWER] Modem Sleep: risveglio per fetch dati...");
      if (WiFi.status() != WL_CONNECTED) {
        WiFi.mode(WIFI_STA);
        WiFi.setSleep(WIFI_PS_MAX_MODEM);
        WiFi.setTxPower(WIFI_POWER_15dBm);
        if (savedWifiSSID.length() > 0) WiFi.begin(savedWifiSSID.c_str(), savedWifiPass.c_str());
        else WiFi.reconnect();
        // Attendi connessione max 10s (alimenta watchdog mentre aspetta)
        unsigned long wifiWaitStart = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - wifiWaitStart < 10000UL) {
          esp_task_wdt_reset();
          delay(200);
        }
      }
      if (WiFi.status() == WL_CONNECTED) {
        DBG_PRINTLN("[POWER] WiFi riconnesso! Scarico dati...");
        fetchGlucoseData(true);
        lastPollTime = millis();
      } else {
        DBG_PRINTLN("[POWER] Timeout WiFi, schedulo retry/fallback.");
        if (pollRetryCount < POLL_MAX_RETRIES) {
          pollRetryCount++;
          nextPollTimeMs = millis() + POLL_RETRY_INTERVAL_MS;
        } else {
          pollRetryCount = 0;
          nextPollTimeMs = millis() + POLL_FALLBACK_INTERVAL_MS;
        }
      }
      // Se il nuovo dato è critico, NON spegnere il WiFi: lascia svegliare l'allarme!
      bool newlyCritical = (lastGlucose > 0) && (lastGlucose < GLUCOSE_RED_LOW || lastGlucose > GLUCOSE_RED_HIGH) && !isStale && (millis() >= snoozeEndTime);
      if (newlyCritical) {
        modemSleepActive = false;
      } else if (pollRetryCount == 0) {
        WiFi.disconnect(false);
        WiFi.mode(WIFI_OFF);
        modemSleepStartMs = millis();
      }
    }
    // Salta il fetch normale perché ci pensa il ciclo sopra
    if (modemSleepActive) goto skip_normal_fetch;
  }
  // ─────────────────────────────────────────────────────────────────────────────

  if (firstRun || (long)(now - nextPollTimeMs) >= 0) {
    fetchGlucoseData(true);
    lastPollTime = millis();
    firstRun     = false;
  }

  skip_normal_fetch:;

  // Controllo dinamico dello staleness
  time_t nowTime;
  time(&nowTime);
  if (lastReadingTimestampMs > 0) {
    long long currentMs = (long long)nowTime * 1000LL;
    int ageMins = (currentMs - lastReadingTimestampMs) / 60000LL;
    
    bool currentlyStale = (ageMins > 10); // Staleness a 10 minuti
    if (currentlyStale != isStale) {
      isStale = currentlyStale;
      if (screenIsOn) redrawUI(); 
    }
  }

  bool isCritical = (lastGlucose > 0) && (lastGlucose < GLUCOSE_RED_LOW || lastGlucose > GLUCOSE_RED_HIGH) && !isStale;
  bool isSnoozed = (now < snoozeEndTime);

  // Allarme Hardware e Inversione Visiva Schermo
  static bool wasCritical = false;
  if (isCritical && !isSnoozed) {
    // ─── AUTO-WAKEUP SU ALLARME CRITICO ──────────────────────────────────────
    if (!screenIsOn) {
      DBG_PRINTLN("[ALARM] Schermo spento ma allarme critico! Risveglio forzato.");
      turnScreenOn(255, true); // Full brightness in emergenza
    }
    // Mantieni lo schermo al 100% finché l'allarme è attivo (sovrascrive night mode)
    if (currentBrightness < 255) {
      ledcWrite(BACKLIGHT_CHAN, 255);
      currentBrightness = 255;
    }
    // ─────────────────────────────────────────────────────────────────────────

    if (now - lastAlarmToggle >= 1000) {
      lastAlarmToggle = now;
      alarmState = !alarmState;
      if (screenIsOn) tft.invertDisplay(alarmState);
    }
    
    // Se l'allarme è abilitato e siamo nel semiperiodo ON (alarmState = true), suona!
    if (AUDIO_ENABLED && alarmState) {
      playBeepChunk(now - lastAlarmToggle);
    } else if (!AUDIO_ENABLED && audioHwActive) {
      stopAlarmAudio();
    } else if (audioHwActive) {
      digitalWrite(AP_ENABLE, HIGH); // Silenzio tra i beep: spegni subito l'ampli
    }
    wasCritical = true;
  } else {
    // Spegni l'allarme e resetta lo schermo una sola volta per evitare il flood di comandi
    if (wasCritical || alarmState || audioHwActive) { 
      alarmState = false;
      alarmWakeOverride = false; // Sblocca il timer di standby normale
      stopAlarmAudio();          // Spegne AP_ENABLE -> attende 20ms -> ES8311 sleep -> uninstall I2S
      tft.invertDisplay(true);   // FORZA LO SCHERMO ALLA NORMALITA' (DARK MODE)
      wasCritical = false;
    }
  }

  // Animazione LED WS2812 (spenta quando screenIsOn == false e non in allarme attivo)
  if (!screenIsOn && !(isCritical && !isSnoozed)) {
    if (lastStaticLedGlucose != -99) {
      ledSetColor(0, 0, 0);
      lastStaticLedGlucose = -99;
    }
  } else if (isStale) {
    static unsigned long lastStaleLedMs = 0;
    if (now - lastStaleLedMs >= 50UL) {
      lastStaleLedMs = now;
      float wave = (sin(now / 300.0) + 1.0) / 2.0; 
      int brightness = (int)(wave * 255.0);
      ledSetColor(brightness, 0, brightness); // Viola
      lastStaticLedGlucose = -1;
    }
  } else if (isCritical) {
    if (isSnoozed) {
      if (lastStaticLedGlucose != -2) { // Usa -2 per indicare lo stato "rosso fisso"
        ledSetColor(255, 0, 0); // Rosso fisso
        lastStaticLedGlucose = -2;
      }
    } else {
      float wave = (sin(now / 150.0) + 1.0) / 2.0; // Lampeggio rosso veloce
      int brightness = (int)(wave * 255.0);
      ledSetColor(brightness, 0, 0); 
      lastStaticLedGlucose = -1;
    }
  } else if (lastGlucose > 0) {
    // Eseguiamo il set del LED solo se il valore cambia, evitando di stressare la CPU e il driver WS2812
    if (lastGlucose != lastStaticLedGlucose) {
      ledSetGlucoseColor(lastGlucose);
      lastStaticLedGlucose = lastGlucose;
    }
  }

  delay(screenIsOn ? 10 : 25);
}