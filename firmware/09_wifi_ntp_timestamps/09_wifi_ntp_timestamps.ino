// ===================================================================
// 09 WI-FI + NTP TIMESTAMPS            Module 3 · Part B · Session 2
// Concepts: sample clock vs wall clock; timestamp each BLOCK, then
//           sample time = t0 + i / fs.  Needs a 2.4 GHz Wi-Fi hotspot.
//
// Set WIFI_SSID and WIFI_PASS below. Serial Monitor, baud 921600.
// What you see:
//   1. Before NTP sync, the board thinks it is 1970 - it has no idea of the date.
//   2. After sync, each line shows the wall-clock time of one block's first sample.
// Clap test: two groups run this at the same time; everyone claps once.
//   Compare the timestamps of the loudest block on both boards.
//   How close are they? What limits the agreement?
// Command:  t   print the time of a single sample inside the last block (i = 100)
// ===================================================================
#include <ESP_I2S.h>
#include <WiFi.h>
#include <time.h>
#include <sys/time.h>

const char *WIFI_SSID = "lab-hotspot";        // <-- change
const char *WIFI_PASS = "password";           // <-- change
const long IST_OFFSET_S = 19800;              // UTC+05:30

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const int N = 2000;                           // 2000 samples = 125 ms per block

I2SClass i2s;
int32_t buf[N];
int64_t lastBlockUs = 0;

int64_t nowUs() {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (int64_t)tv.tv_sec * 1000000LL + tv.tv_usec;
}

void printTime(int64_t us) {
  time_t secs = us / 1000000LL;
  struct tm t;
  localtime_r(&secs, &t);
  char s[32];
  strftime(s, sizeof(s), "%Y-%m-%d %H:%M:%S", &t);
  Serial.printf("%s.%03lld", s, (long long)((us / 1000) % 1000));
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.print("09 Wi-Fi + NTP. Time before sync: ");
  printTime(nowUs());
  Serial.println();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to Wi-Fi");
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { delay(250); Serial.print("."); }
  Serial.println(WiFi.status() == WL_CONNECTED ? " connected" : " FAILED (continuing without wall clock)");
  configTime(IST_OFFSET_S, 0, "pool.ntp.org", "time.google.com");
  struct tm t;
  if (getLocalTime(&t, 8000)) Serial.println("NTP sync done.");
  else Serial.println("NTP sync FAILED - timestamps will be wrong.");
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void loop() {
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  // The block has just finished arriving, so its first sample was taken N/FS seconds ago.
  int64_t t0 = nowUs() - (int64_t)n * 1000000LL / FS;
  lastBlockUs = t0;
  double sumSq = 0, mean = 0;
  for (size_t i = 0; i < n; i++) mean += (buf[i] >> 8);
  mean /= (n ? n : 1);
  for (size_t i = 0; i < n; i++) { double s = ((buf[i] >> 8) - mean) / 8388608.0; sumSq += s * s; }
  float dbfs = 10 * log10(sumSq / (n ? n : 1) + 1e-20);
  printTime(t0);
  Serial.printf("  block start | level %6.1f dBFS %s\n", dbfs, dbfs > -30 ? "<-- LOUD" : "");

  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    s.trim();
    if (s.length() && s[0] == 't') {
      int i = 100;
      Serial.print("sample i=100 of that block was taken at  ");
      printTime(lastBlockUs + (int64_t)i * 1000000LL / FS);
      Serial.println("   (t0 + i / fs)");
    }
  }
}
