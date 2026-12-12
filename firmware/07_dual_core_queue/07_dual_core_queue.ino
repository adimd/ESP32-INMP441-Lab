// ===================================================================
// 07 DUAL-CORE QUEUE                   Module 3 · Part B · Session 2
// Concepts: producer-consumer, buffers, the difference between a slow
//           moment (a buffer absorbs it) and a slow average (nothing does).
//
// Core 0: PRODUCER reads I2S blocks and puts them in a queue (never waits).
// Core 1: CONSUMER takes blocks out and "processes" them (takes W ms each).
// If the queue is full when a block arrives, that block is DROPPED.
//
// Serial Monitor, baud 921600.
// Commands:
//   w N   processing time per block in ms (block period is 16 ms)
//   c N   queue capacity in blocks (1..32)
//   b     toggle bursts: every 10th block takes 3x longer
//   r     reset counters
// Try: w 12, c 2, b on -> drops.  Same with c 8 -> no drops.  Then w 20 -> drops at any c.
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const int N = 256;                       // 16 ms per block
const int QMAX = 32;

struct Block { uint32_t seq; int16_t s[N]; };

I2SClass i2s;
QueueHandle_t queue;
volatile int workMs = 10, capacity = 4;
volatile bool burst = false;
volatile uint32_t produced = 0, consumed = 0, dropped = 0, highWater = 0;

void producerTask(void *arg) {
  static int32_t raw[N];
  static Block blk;
  for (;;) {
    size_t n = i2s.readBytes((char*)raw, sizeof(raw)) / sizeof(int32_t);
    if (n != (size_t)N) continue;
    for (int i = 0; i < N; i++) blk.s[i] = constrain(raw[i] >> 14, -32768, 32767);
    blk.seq = produced++;
    uint32_t waiting = uxQueueMessagesWaiting(queue);
    if ((int)waiting >= capacity || xQueueSend(queue, &blk, 0) != pdTRUE) dropped++;
    else if (waiting + 1 > highWater) highWater = waiting + 1;
  }
}

void consumerTask(void *arg) {
  static Block blk;
  for (;;) {
    if (xQueueReceive(queue, &blk, portMAX_DELAY) == pdTRUE) {
      int ms = workMs * ((burst && blk.seq % 10 == 0) ? 3 : 1);
      vTaskDelay(pdMS_TO_TICKS(ms));     // stands in for real processing time
      consumed++;
    }
  }
}

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  long v = s.substring(1).toInt();
  if (s[0] == 'w' && v >= 0 && v <= 200) workMs = v;
  else if (s[0] == 'c' && v >= 1 && v <= QMAX) capacity = v;
  else if (s[0] == 'b') burst = !burst;
  produced = consumed = dropped = highWater = 0;
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("07 Dual-core queue. Commands: w N, c N, b, r");
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
  queue = xQueueCreate(QMAX, sizeof(Block));
  xTaskCreatePinnedToCore(producerTask, "producer", 4096, NULL, 5, NULL, 0);
  xTaskCreatePinnedToCore(consumerTask, "consumer", 4096, NULL, 2, NULL, 1);
}

void loop() {
  handleCommand();
  static uint32_t last = 0;
  if (millis() - last >= 1000) {
    last = millis();
    uint32_t p = produced, d = dropped;
    Serial.printf("work %3d ms%s | capacity %2d | queue now %2u | max used %2lu | produced %6lu | dropped %5lu (%4.1f%%)\n",
                  workMs, burst ? " +burst" : "", capacity, (unsigned)uxQueueMessagesWaiting(queue),
                  (unsigned long)highWater, (unsigned long)p, (unsigned long)d, p ? 100.0 * d / p : 0.0);
  }
  delay(10);
}
