// ===================================================================
// 14 DUTY CYCLING                      Module 3 · Part C · Session 3
// Concepts: power budgets, deep sleep, and gaps in the data BY DESIGN.
//
// Wakes up, listens for AWAKE_MS, logs one level reading into RTC memory
// (which survives deep sleep), prints the history, then sleeps SLEEP_S.
// Serial Monitor, baud 921600. Leave it running for a few cycles.
// Questions:
//   - Which part of each cycle has data? What would a plot of this look like?
//   - Battery estimate below uses rough currents. What else is still drawing
//     power while the ESP32 sleeps? (Hint: the microphone's VDD is still on.)
// ===================================================================
#include <ESP_I2S.h>
#include "esp_sleep.h"

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const uint32_t AWAKE_MS = 2000;               // listen for 2 s
const uint32_t SLEEP_S = 15;                  // then sleep 15 s
const float AWAKE_MA = 50.0f;                 // rough: ESP32 running, no Wi-Fi
const float SLEEP_MA = 0.15f;                 // rough: bare module in deep sleep
const float MIC_MA = 1.4f;                    // INMP441 supply current (datasheet, typical)
const float BATTERY_MAH = 2000.0f;
const int HISTORY = 20;

RTC_DATA_ATTR uint32_t wakeCount = 0;         // RTC memory: kept through deep sleep
RTC_DATA_ATTR uint32_t elapsedS = 0;
RTC_DATA_ATTR float levels[HISTORY];

I2SClass i2s;
int32_t buf[256];

void setup() {
  Serial.begin(921600);
  delay(300);
  uint32_t awakeStart = millis();
  wakeCount++;
  Serial.printf("\n14 Duty cycling. Wake #%lu, about %lu s since first boot. Wake reason: %s\n",
                (unsigned long)wakeCount, (unsigned long)elapsedS,
                esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER ? "timer" : "power-on/reset");

  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    Serial.println("I2S init failed: check wiring");
  } else {
    double dc = 0, sumSq = 0;
    uint32_t count = 0;
    while (millis() - awakeStart < AWAKE_MS) {
      size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
      for (size_t i = 0; i < n; i++) {
        double s = (buf[i] >> 8) / 8388608.0;
        dc += 0.002 * (s - dc);
        if (count > 4000) sumSq += (s - dc) * (s - dc);   // skip the first 0.25 s while the mic settles
        count++;
      }
    }
    float dbfs = count > 4000 ? 10 * log10(sumSq / (count - 4000) + 1e-20) : -999;
    levels[(wakeCount - 1) % HISTORY] = dbfs;
    Serial.printf("This wake: level %.1f dBFS\n", dbfs);
  }

  Serial.println("History (oldest first):");
  uint32_t first = wakeCount > HISTORY ? wakeCount - HISTORY + 1 : 1;
  for (uint32_t w = first; w <= wakeCount; w++)
    Serial.printf("  wake %3lu  t~%5lu s  level %6.1f dBFS\n", (unsigned long)w,
                  (unsigned long)((w - 1) * (AWAKE_MS / 1000 + SLEEP_S)), levels[(w - 1) % HISTORY]);

  float period = AWAKE_MS / 1000.0f + SLEEP_S;
  float avgMa = (AWAKE_MS / 1000.0f * AWAKE_MA + SLEEP_S * SLEEP_MA) / period + MIC_MA;
  Serial.printf("Data coverage: %.0f%% of the time. Average current ~%.2f mA (incl. mic %.1f mA) -> ~%.0f days on %.0f mAh\n",
                100.0f * (AWAKE_MS / 1000.0f) / period, avgMa, MIC_MA, BATTERY_MAH / avgMa / 24, BATTERY_MAH);
  Serial.printf("Sleeping %lu s...\n", (unsigned long)SLEEP_S);
  Serial.flush();

  elapsedS += (millis() - awakeStart) / 1000 + SLEEP_S;
  i2s.end();
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_S * 1000000ULL);
  esp_deep_sleep_start();
}

void loop() {}
