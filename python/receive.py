# receive.py - records program 05 to rec.wav
# usage: python receive.py <PORT> <SECONDS> [BAUD]
#   e.g. python receive.py COM5 5            (Windows)
#        python receive.py /dev/ttyUSB0 5 115200   (Linux/Mac, slow-link experiment)
# BAUD must match the sketch. Close the Arduino Serial Monitor first.
import sys, time, wave
import numpy as np
import serial

PORT, SECS = sys.argv[1], float(sys.argv[2])
BAUD = int(sys.argv[3]) if len(sys.argv) > 3 else 921600
FS, N = 16000, 256                       # must match the sketch

ser = serial.Serial(PORT, BAUD, timeout=1)
time.sleep(2); ser.reset_input_buffer()  # opening the port resets the ESP32; skip boot text
chunks, last, gaps = [], None, 0
t0 = time.time()
while time.time() - t0 < SECS:
    if ser.read(1) != b'\xA5' or ser.read(1) != b'\x5A':
        continue                         # hunt for the frame header
    s = ser.read(1)
    block = ser.read(2 * N)
    if not s or len(block) < 2 * N:
        continue
    if last is not None and s[0] != (last + 1) % 256:
        gaps += 1                        # a block went missing in transport
    last = s[0]
    chunks.append(np.frombuffer(block, dtype='<i2'))
elapsed = time.time() - t0

if not chunks:
    sys.exit("No frames received: check the port, the baud rate, and that program 05 is running.")
x = np.concatenate(chunks)
print(f"{len(x)} samples in {elapsed:.1f} s -> effective rate {len(x)/elapsed:.0f} Hz (expected {FS})")
print(f"sequence gaps: {gaps}")
out = "rec.wav"
with wave.open(out, "wb") as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(FS)
    w.writeframes(x.astype('<i2').tobytes())
print(f"saved {out}: {len(x)/FS:.2f} s of audio at {FS} Hz for {elapsed:.1f} s of wall-clock time")
