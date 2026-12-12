// ===================================================================
// 13 UDP + SIGNATURES                  Module 3 · Part C · Sessions 2-3
// Concepts: wireless transmission of FEATURES (not raw audio), packet
//           loss, man-in-the-middle tampering, and message authentication.
//
// Sends one line per 125 ms over Wi-Fi UDP:   seq,ms,level_dBFS[,sig=<hmac>]
// On the laptop:  python udp_receiver.py            (listens on port 5005)
// MITM demo:      python mitm_relay.py              (listens on 5006, ALTERS
//                 the level by +20 dB and forwards to 5005). Point PC_PORT at
//                 5006 to send through the "attacker".
// Commands (Serial Monitor, 921600):
//   s     toggle HMAC-SHA256 signing on/off
// Only ever run the relay and any packet capture on a network you own.
// ===================================================================
#include <ESP_I2S.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include "mbedtls/md.h"

const char *WIFI_SSID = "lab-hotspot";        // <-- change
const char *WIFI_PASS = "password";           // <-- change
const char *PC_IP = "192.168.43.10";          // <-- your laptop's IP on the hotspot
const uint16_t PC_PORT = 5005;                // 5005 = receiver directly, 5006 = via mitm_relay.py
const char *SECRET = "lab-secret-change-me";  // must match udp_receiver.py

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const int READING = 2000;                     // 125 ms

I2SClass i2s;
WiFiUDP udp;
int32_t buf[256];
bool signing = true;
uint32_t seq = 0, count = 0;
double dc = 0, sumSq = 0;

void hmacHex(const char *msg, char *out17) {  // first 8 bytes of HMAC-SHA256, as 16 hex chars
  uint8_t mac[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
  mbedtls_md_hmac_starts(&ctx, (const unsigned char*)SECRET, strlen(SECRET));
  mbedtls_md_hmac_update(&ctx, (const unsigned char*)msg, strlen(msg));
  mbedtls_md_hmac_finish(&ctx, mac);
  mbedtls_md_free(&ctx);
  for (int i = 0; i < 8; i++) sprintf(out17 + 2 * i, "%02x", mac[i]);
  out17[16] = 0;
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("13 UDP + signatures. Command: s (signing on/off)");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) { delay(250); Serial.print("."); }
  Serial.print(" connected, my IP is ");
  Serial.println(WiFi.localIP());
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void loop() {
  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    s.trim();
    if (s.length() && s[0] == 's') { signing = !signing; Serial.printf("signing %s\n", signing ? "ON" : "OFF"); }
  }
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  for (size_t i = 0; i < n; i++) {
    double x = (buf[i] >> 8) / 8388608.0;
    dc += 0.0005 * (x - dc);
    sumSq += (x - dc) * (x - dc);
    if (++count == READING) {
      float dbfs = 10 * log10(sumSq / READING + 1e-20);
      char msg[96];
      snprintf(msg, sizeof(msg), "%lu,%lu,%.1f", (unsigned long)seq++, (unsigned long)millis(), dbfs);
      char line[128];
      if (signing) {
        char sig[17];
        hmacHex(msg, sig);
        snprintf(line, sizeof(line), "%s,sig=%s", msg, sig);
      } else {
        snprintf(line, sizeof(line), "%s", msg);
      }
      udp.beginPacket(PC_IP, PC_PORT);
      udp.print(line);
      udp.endPacket();
      Serial.println(line);
      sumSq = 0;
      count = 0;
    }
  }
}
