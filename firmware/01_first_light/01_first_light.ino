// ===================================================================
// 01 FIRST LIGHT                       Module 3 · Part A · Session 1
// Concept: a sensor turns a physical quantity into a number.
//          See the INMP441's raw 24-bit samples and its DC offset.
//
// Open Tools > Serial Plotter, baud 921600.
// Commands (type in the plotter/monitor input box, then Enter):
//   p N   plot every Nth sample (default 16). Try p 1: what happens?
//   l     read the LEFT I2S slot  (correct when L/R pin is on GND)
//   r     read the RIGHT I2S slot (wrong slot -> flat line: a debugging lesson)
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;   // INMP441 wiring
const uint32_t FS = 16000;                          // samples per second

I2SClass i2s;
int32_t buf[256];
int every = 16;
bool leftSlot = true;
double dc = 0;                                      // running mean = DC offset

bool startMic() {
  i2s.end();
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);         // bclk, ws, dout, din
  return i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO,
                   leftSlot ? I2S_STD_SLOT_LEFT : I2S_STD_SLOT_RIGHT);
}

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  char c = s[0];
  long v = s.substring(1).toInt();
  if (c == 'p' && v >= 1) every = v;
  else if (c == 'l' || c == 'r') {
    leftSlot = (c == 'l');
    if (!startMic()) Serial.println("I2S restart failed");
  }
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("01 First light. Commands: p N, l, r");
  if (!startMic()) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void loop() {
  handleCommand();
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  for (size_t i = 0; i < n; i++) {
    int32_t s = buf[i] >> 8;                        // 24-bit sample, left-aligned in 32 bits
    dc += 0.0005 * (s - dc);                        // slow average = DC offset
    if (i % every == 0) {
      Serial.print("raw:");
      Serial.print(s);
      Serial.print("\tdc_offset:");
      Serial.println((long)dc);
    }
  }
}
