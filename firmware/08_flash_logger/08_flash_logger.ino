// ===================================================================
// 08 FLASH LOGGER                      Module 3 · Part B · Session 2
// Concepts: local logging (store first, send later), CSV vs binary size,
//           what happens to data and time across a power cut.
//
// Logs one sound-level reading per second to the ESP32's own flash
// (LittleFS), so it works with no SD card and no network.
// Serial Monitor, baud 921600.
// Commands:
//   d     dump the log as CSV (copy it into a spreadsheet)
//   s     stats: records, file sizes, bytes per record
//   c     clear the log
// Experiment: log for a minute, unplug the USB cable, plug it back in, type d.
//   - Is the data still there?   - What happened to the time column?
// ===================================================================
#include <ESP_I2S.h>
#include <LittleFS.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const char *CSV = "/log.csv";
const char *BIN = "/log.bin";

struct Record { uint32_t boot; uint32_t ms; float dbfs; };   // 12 bytes in binary

I2SClass i2s;
int32_t buf[256];
uint32_t bootNo = 0, samples = 0, lastLog = 0;
double dc = 0, sumSq = 0;

uint32_t nextBootNumber() {
  uint32_t n = 0;
  File f = LittleFS.open("/boot.txt", "r");
  if (f) { n = f.parseInt(); f.close(); }
  n++;
  f = LittleFS.open("/boot.txt", "w");
  if (f) { f.print((unsigned long)n); f.close(); }
  return n;
}

void appendRecord(float dbfs) {
  Record r = {bootNo, millis(), dbfs};
  File f = LittleFS.open(CSV, "a");            // open, append, close = flushed every time
  if (f) { f.printf("%lu,%lu,%.1f\n", (unsigned long)r.boot, (unsigned long)r.ms, r.dbfs); f.close(); }
  f = LittleFS.open(BIN, "a");
  if (f) { f.write((const uint8_t*)&r, sizeof(r)); f.close(); }
}

void dump() {
  File f = LittleFS.open(CSV, "r");
  Serial.println("boot,ms_since_boot,level_dBFS");
  if (!f) { Serial.println("(no log yet)"); return; }
  while (f.available()) Serial.write(f.read());
  f.close();
}

void stats() {
  File c = LittleFS.open(CSV, "r"), b = LittleFS.open(BIN, "r");
  size_t cs = c ? c.size() : 0, bs = b ? b.size() : 0;
  if (c) c.close();
  if (b) b.close();
  size_t recs = bs / sizeof(Record);
  Serial.printf("records %u | CSV %u bytes (%.1f per record) | binary %u bytes (%u per record) | flash used %u of %u bytes\n",
                (unsigned)recs, (unsigned)cs, recs ? (double)cs / recs : 0.0, (unsigned)bs,
                (unsigned)sizeof(Record), (unsigned)LittleFS.usedBytes(), (unsigned)LittleFS.totalBytes());
}

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  if (s[0] == 'd') dump();
  else if (s[0] == 's') stats();
  else if (s[0] == 'c') { LittleFS.remove(CSV); LittleFS.remove(BIN); Serial.println("log cleared"); }
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  if (!LittleFS.begin(true)) { Serial.println("LittleFS mount failed"); }
  bootNo = nextBootNumber();
  Serial.printf("08 Flash logger. Boot number %lu. Commands: d, s, c\n", (unsigned long)bootNo);
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void loop() {
  handleCommand();
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  for (size_t i = 0; i < n; i++) {
    double s = (buf[i] >> 8) / 8388608.0;
    dc += 0.0005 * (s - dc);
    sumSq += (s - dc) * (s - dc);
  }
  samples += n;
  if (millis() - lastLog >= 1000 && samples > 0) {
    float dbfs = 10 * log10(sumSq / samples + 1e-20);
    appendRecord(dbfs);
    Serial.printf("logged: boot %lu, %lu ms, %.1f dBFS\n", (unsigned long)bootNo, (unsigned long)millis(), dbfs);
    sumSq = 0;
    samples = 0;
    lastLog = millis();
  }
}
