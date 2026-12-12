// ===================================================================
// 04 FFT AND ALIASING                  Module 3 · Part A · Session 1
// Concepts: Nyquist, aliasing, anti-alias filtering, and the "known
//           input" debugging check (play a tone, the peak must match).
//
// The mic runs at 16 kHz. This program keeps only every D-th sample
// (decimation), which lowers the effective sampling rate to 16000/D.
// Without a filter first, tones above the new Nyquist fold back down.
//
// Serial Monitor, baud 921600. Play a steady tone from a phone app.
// Commands:
//   d N   keep every Nth sample (1..8). d 4 -> 4000 Hz, Nyquist 2000 Hz
//   a     toggle the anti-alias low-pass filter (127-tap FIR) on/off
// Try: 3000 Hz tone, d 1 -> 3000 Hz. d 4, filter off -> about 1000 Hz (alias!)
//      d 4, filter on -> the tone mostly disappears instead of lying.
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const int NFFT = 1024;
const int TAPS = 127;
const int MAXD = 8;

I2SClass i2s;
int32_t buf[256];
static float raw[NFFT * MAXD + TAPS];
static float re[NFFT], im[NFFT];
float fir[TAPS];
int D = 1;
bool useFilter = false;

void designFilter(int d) {                       // windowed-sinc low-pass filter
  float fc = 0.4f / d;                           // cutoff at 80% of the new Nyquist (0.5/d), in cycles per raw sample
  float sum = 0;
  for (int n = 0; n < TAPS; n++) {
    int m = n - (TAPS - 1) / 2;
    float sinc = (m == 0) ? 2 * fc : sinf(2 * PI * fc * m) / (PI * m);
    float w = 0.54f - 0.46f * cosf(2 * PI * n / (TAPS - 1));   // Hamming window
    fir[n] = sinc * w;
    sum += fir[n];
  }
  for (int n = 0; n < TAPS; n++) fir[n] /= sum;  // unity gain at 0 Hz
}

void fft(float *xr, float *xi, int n) {           // in-place iterative radix-2 FFT
  for (int i = 1, j = 0; i < n; i++) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { float t = xr[i]; xr[i] = xr[j]; xr[j] = t; t = xi[i]; xi[i] = xi[j]; xi[j] = t; }
  }
  for (int len = 2; len <= n; len <<= 1) {
    float ang = -2 * PI / len, wr = cosf(ang), wi = sinf(ang);
    for (int i = 0; i < n; i += len) {
      float cr = 1, ci = 0;
      for (int k = 0; k < len / 2; k++) {
        int a = i + k, b = i + k + len / 2;
        float tr = xr[b] * cr - xi[b] * ci, ti = xr[b] * ci + xi[b] * cr;
        xr[b] = xr[a] - tr; xi[b] = xi[a] - ti;
        xr[a] += tr;        xi[a] += ti;
        float ncr = cr * wr - ci * wi;
        ci = cr * wi + ci * wr;
        cr = ncr;
      }
    }
  }
}

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  long v = s.substring(1).toInt();
  if (s[0] == 'd' && v >= 1 && v <= MAXD) { D = v; designFilter(D); }
  else if (s[0] == 'a') useFilter = !useFilter;
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("04 FFT and aliasing. Commands: d N (1..8), a (filter on/off)");
  designFilter(D);
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void loop() {
  handleCommand();
  // 1. collect enough raw samples for NFFT outputs after decimation
  int need = NFFT * D + TAPS;
  int have = 0;
  while (have < need) {
    size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
    for (size_t i = 0; i < n && have < need; i++) raw[have++] = (buf[i] >> 8) / 8388608.0f;
  }
  float mean = 0;
  for (int i = 0; i < need; i++) mean += raw[i];
  mean /= need;

  // 2. decimate: keep every D-th sample, optionally low-pass filtered first
  for (int k = 0; k < NFFT; k++) {
    int idx = k * D + TAPS - 1;
    float v;
    if (useFilter && D > 1) {
      v = 0;
      for (int t = 0; t < TAPS; t++) v += fir[t] * (raw[idx - t] - mean);
    } else {
      v = raw[idx] - mean;
    }
    float w = 0.5f - 0.5f * cosf(2 * PI * k / (NFFT - 1));      // Hann window
    re[k] = v * w;
    im[k] = 0;
  }

  // 3. spectrum and the two strongest peaks
  fft(re, im, NFFT);
  float fsEff = (float)FS / D;
  int p1 = 3, p2 = -1;
  float m1 = 0, m2 = 0;
  for (int k = 3; k < NFFT / 2; k++) {
    float m = re[k] * re[k] + im[k] * im[k];
    if (m > m1) { m1 = m; p1 = k; }
  }
  for (int k = 3; k < NFFT / 2; k++) {
    if (abs(k - p1) < 6) continue;
    float m = re[k] * re[k] + im[k] * im[k];
    if (m > m2) { m2 = m; p2 = k; }
  }
  // parabolic interpolation for a finer frequency estimate
  float a = sqrtf(re[p1 - 1] * re[p1 - 1] + im[p1 - 1] * im[p1 - 1]);
  float b = sqrtf(m1);
  float c = sqrtf(re[p1 + 1] * re[p1 + 1] + im[p1 + 1] * im[p1 + 1]);
  float denom = a - 2 * b + c;
  float delta = (denom != 0) ? 0.5f * (a - c) / denom : 0;
  float f1 = (p1 + delta) * fsEff / NFFT;
  float db1 = 20 * log10f(4 * b / NFFT + 1e-9f);
  float f2 = p2 * fsEff / NFFT;
  float db2 = 20 * log10f(4 * sqrtf(m2) / NFFT + 1e-9f);

  Serial.printf("fs_eff %5.0f Hz | Nyquist %5.0f Hz | filter %-3s | peak %6.0f Hz (%5.1f dBFS) | next %6.0f Hz (%5.1f dBFS)\n",
                fsEff, fsEff / 2, (useFilter && D > 1) ? "on" : "off", f1, db1, f2, db2);
}
