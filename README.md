# ESP32 + INMP441 Sound Lab

**Data and Storytelling · Module 3 — Sensor Data Collection and Logging**

14 short ESP32 programs and 5 Python scripts. Each program makes one idea about sensor data
visible or audible — sampling, quantisation, aliasing, buffers, transmission, logging,
calibration, noise, anomalies, security and power — using one I2S microphone.

> **The question for the whole lab:** *what can our microphone hear, and what can't it?*

---

## 1. Get the code

**Option A — download:** click the green **Code** button above → **Download ZIP** → unzip.

**Option B — git:**

```bash
git clone https://github.com/<your-username>/esp32-inmp441-sound-lab.git
cd esp32-inmp441-sound-lab
```

Open the folder in **VS Code** (File → Open Folder) or open individual sketches in the **Arduino IDE**.

```text
esp32-inmp441-sound-lab/
├── firmware/            14 Arduino sketches, one folder each (01_first_light … 14_duty_cycle)
├── python/              PC-side scripts + requirements.txt
├── docs/wiring.svg      wiring diagram (also wiring.png)
└── .vscode/             optional VS Code tasks (compile, upload, monitor)
```

---

## 2. Wire the microphone

![INMP441 to ESP32 wiring](docs/wiring.svg)

| INMP441 pin | ESP32 pin | Wire colour (suggested) | What it does |
|---|---|---|---|
| **VDD** | **3V3** | red | Power — **3.3 V only, never 5 V** |
| **GND** | **GND** | black | Ground |
| **L/R** | **GND** | black | Selects the left I2S slot (the code reads the left slot) |
| **WS** | **GPIO 25** | orange | Word select (left/right clock) |
| **SCK** | **GPIO 26** | blue | Bit clock |
| **SD** | **GPIO 33** | green | Serial data from the microphone |

Steps:

1. **Unplug the USB cable** before wiring.
2. Put the ESP32 and the INMP441 on the breadboard (the ESP32 straddling the centre gap).
3. Connect the six wires above. Two wires go to GND: the mic's **GND** and its **L/R** pin.
4. Check twice: VDD must go to **3V3**, not 5V/VIN.
5. Plug in the USB cable.

> Pin *positions* differ between ESP32 board makers — always follow the **labels printed on your board**.
> The same wiring is used by every program in this repo.

---

## 3. Install the software

### Arduino IDE (recommended for uploading)

1. Install **Arduino IDE 2.x** from <https://www.arduino.cc/en/software>.
2. **Tools → Board → Boards Manager**, search **esp32**, install **"esp32 by Espressif Systems" version 3.x**.
   If it isn't listed, first add this URL in **File → Preferences → Additional boards manager URLs**:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   ⚠️ Version 2.x will **not** compile these programs (they use the new `ESP_I2S.h` library).
3. **Tools → Board → esp32 → ESP32 Dev Module**.
4. Install the USB driver for your board's USB chip if no port appears: **CP210x** (Silicon Labs) or **CH340** (WCH).

### Python (for the PC-side scripts)

```bash
cd python
pip install -r requirements.txt
```

### VS Code (optional)

The repo includes VS Code tasks that use **arduino-cli** to compile, upload and open a serial monitor.

1. Install [arduino-cli](https://arduino.github.io/arduino-cli/latest/installation/) and make sure it is on your PATH.
2. In VS Code: **Terminal → Run Task → "ESP32: install board package (once)"**.
3. Then **Run Task → "ESP32: compile + upload"** — pick the program and type your port (e.g. `COM5` or `/dev/ttyUSB0`).
4. **Run Task → "ESP32: serial monitor (921600)"** to see the output.

Or from any terminal:

```bash
arduino-cli compile --upload -p COM5 --fqbn esp32:esp32:esp32 firmware/01_first_light
arduino-cli monitor -p COM5 -c baudrate=921600
```

---

## 4. The programs

**Every program uses 921600 baud.** Set it in the Serial Monitor / Plotter drop-down.
Type commands in the monitor/plotter input box and press Enter — each program prints its commands when it starts.

| # | Program | Idea | Open | Commands |
|---|---|---|---|---|
| 01 | `01_first_light` | Raw sensor output, DC offset, I2S slots | Plotter | `p N` plot every Nth sample · `l` / `r` left/right slot |
| 02 | `02_bit_depth` | Quantisation, SQNR | Plotter / Monitor | `b N` bits (1–24) · `m` plot/stats · `p N` |
| 03 | `03_sample_rate_check` | Nominal vs measured sampling rate | Monitor | `f N` sample rate, e.g. `f 44100` |
| 04 | `04_fft_aliasing` | Nyquist, aliasing, anti-alias filter | Monitor | `d N` keep every Nth sample (1–8) · `a` filter on/off |
| 05 | `05_stream_to_wav` | Link-bound pipelines, packets, sequence numbers | `receive.py` | edit `BAUD` in the code |
| 06 | `06_compute_bound` | Real-time deadline | Monitor | `w N` ms of work per block · `b` bursts |
| 07 | `07_dual_core_queue` | Producer–consumer buffers on two cores | Monitor | `w N` · `c N` capacity · `b` · `r` reset |
| 08 | `08_flash_logger` | Local logging, CSV vs binary, power cuts | Monitor | `d` dump · `s` stats · `c` clear |
| 09 | `09_wifi_ntp_timestamps` | Wall-clock timestamps (needs Wi-Fi) | Monitor | `t` time of one sample |
| 10 | `10_sound_meter` | dBFS vs dB SPL, calibration, clipping | Plotter / Monitor | `k N` calibration dB · `m` plot/text |
| 11 | `11_filters` | Moving average vs median | Plotter | `w N` window |
| 12 | `12_anomaly_zscore` | Rolling z-score anomaly detection | Plotter / Monitor | `w N` · `k X` threshold · `m` |
| 13 | `13_udp_signed` | Wi-Fi features, tampering, HMAC signatures (needs Wi-Fi) | `udp_receiver.py` | `s` signing on/off |
| 14 | `14_duty_cycle` | Deep sleep, gaps by design, battery life | Monitor | edit constants in the code |

**Wi-Fi programs (09, 13):** set `WIFI_SSID` and `WIFI_PASS` at the top of the sketch (2.4 GHz networks only).
For 13, also set `PC_IP` to your laptop's IP address.

---

## 5. Python scripts

Run them from the `python` folder. **Close the Arduino Serial Monitor/Plotter first** — only one program can use the USB port.

| Script | Use with | Command |
|---|---|---|
| `receive.py` | 05 | `python receive.py COM5 5` — records 5 s to `rec.wav` (add `115200` as a 3rd argument for the slow-link experiment) |
| `analyse.py` | a recording | `python analyse.py rec.wav` — quantisation, aliasing and noise floor; writes WAVs and `analysis.png` |
| `live_plot.py` | 10, 11, 12 | `python live_plot.py COM5 30` — live plot of the last 30 s, saved to `live_log.csv` |
| `udp_receiver.py` | 13 | `python udp_receiver.py` — checks signatures, lost and replayed packets |
| `mitm_relay.py` | 13 | `python mitm_relay.py` — classroom "attacker" that alters readings (set `PC_PORT = 5006` in 13) |

Port names: Windows `COM3`, `COM5`… (Device Manager → Ports) · Linux `/dev/ttyUSB0` · macOS `/dev/cu.usbserial-…`

---

## 6. Troubleshooting

| Problem | Fix |
|---|---|
| `ESP_I2S.h: No such file or directory` | Install esp32 board package **3.x** (not 2.x) |
| No port in Tools → Port | Use a **data** USB cable; install the CP210x or CH340 driver |
| Upload stuck at "Connecting…" | Hold the **BOOT** button on the ESP32 until uploading starts |
| Garbage characters | Set the monitor to **921600** baud |
| Flat line / no signal | L/R must go to GND and the program must read the left slot (`l` in program 01); check the SD wire on GPIO 33 |
| Python: "could not open port" | Close the Serial Monitor/Plotter |
| "Brownout detector was triggered" | Try another USB port or cable |
| Wi-Fi never connects | ESP32 needs a **2.4 GHz** network; check name and password |

---

## 7. Safety and ethics

- Unplug USB before rewiring. VDD to **3V3 only**.
- Keep test tones at a moderate volume.
- The microphones can record voices: keep recordings within the course and delete the ones you don't submit.
- Run `mitm_relay.py` and any packet capture **only on a network and devices you own**.

---

*Course: Data and Storytelling — Module 3 (Unit III): Sensor Data Collection and Logging.*
