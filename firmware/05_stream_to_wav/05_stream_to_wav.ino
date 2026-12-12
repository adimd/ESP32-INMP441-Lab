// ===================================================================
// 05 STREAM TO WAV                     Module 3 · Part B · Session 2
// Concepts: link-bound pipelines, message framing, sequence numbers.
//
// Sends audio to the PC as binary frames:  A5 5A seq | 256 x int16 (little-endian)
// Record on the PC with:   python receive.py <PORT> 5 <BAUD>
// (Close the Serial Monitor first - only one program can own the port.)
//
// Experiment: set BAUD to 921600 here AND in the receive.py command -> ~16000 Hz arrives.
//             Change BOTH to 115200 -> only ~5700 Hz arrives, yet "sequence gaps: 0".
//             Why? Blocks are lost on the ESP32 before they get a sequence number.
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const uint32_t BAUD = 921600;        // <-- Experiment: try 115200 (and pass 115200 to receive.py)
const int N = 256;

I2SClass i2s;
int32_t raw[N];
int16_t out[N];
uint8_t seq = 0;

void setup() {
  Serial.begin(BAUD);
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void loop() {
  size_t n = i2s.readBytes((char*)raw, sizeof(raw)) / sizeof(int32_t);
  if (n != (size_t)N) return;                        // only send whole blocks
  for (int i = 0; i < N; i++) out[i] = constrain(raw[i] >> 14, -32768, 32767);   // 24 -> 16 bit, x4 gain
  uint8_t hdr[3] = {0xA5, 0x5A, seq++};
  Serial.write(hdr, 3);
  Serial.write((uint8_t*)out, N * 2);
}
