# analyse.py - quantisation, aliasing and noise floor from a recording
# usage: python analyse.py rec.wav
# Writes q16bit.wav ... q4bit.wav, naive_fs4.wav, clean_fs4.wav and analysis.png
import sys
import numpy as np
import matplotlib.pyplot as plt
from scipy.io import wavfile
from scipy.signal import decimate

fs, x = wavfile.read(sys.argv[1])
x = x.astype(float) / 32768
x -= x.mean()                                   # remove DC offset

def dbfs(v):
    return 20 * np.log10(np.sqrt(np.mean(v ** 2)) + 1e-12)

def requant(v, bits):                           # re-quantise to fewer bits
    step = 2.0 ** (1 - bits)
    return np.clip(np.round(v / step) * step, -1, 1 - step)

def save(name, v, rate):
    wavfile.write(name, rate, (np.clip(v, -1, 1) * 32767).astype(np.int16))

# 1. Quantisation: hear it and measure it
print("signal level:", round(dbfs(x), 1), "dBFS")
for b in [16, 12, 8, 6, 4]:
    q = requant(x, b)
    print(f"{b:2d} bits  SQNR = {dbfs(x) - dbfs(q - x):5.1f} dB   (rule of thumb {6.02*b+1.76:.0f} dB at full scale)")
    save(f"q{b}bit.wav", q, fs)

# 2. Sampling: drop to fs/4 with and without an anti-alias filter
naive = x[::4]                                  # no filter -> aliasing
clean = decimate(x, 4)                          # low-pass, then keep every 4th
save("naive_fs4.wav", naive, fs // 4)
save("clean_fs4.wav", clean, fs // 4)

# 3. Noise floor: quietest 10% of 50 ms frames
frame = int(0.05 * fs)
levels = np.array([dbfs(x[i:i + frame]) for i in range(0, len(x) - frame, frame)])
floor = np.percentile(levels, 10)
print(f"noise floor ~ {floor:.1f} dBFS, loudest frame {levels.max():.1f} dBFS, SNR ~ {levels.max() - floor:.1f} dB")

fig, ax = plt.subplots(4, 1, figsize=(9, 10))
ax[0].plot(np.arange(len(x)) / fs, x, lw=0.5); ax[0].set(title="Waveform", xlabel="s")
ax[1].plot(np.arange(len(levels)) * 0.05, levels); ax[1].axhline(floor, ls="--")
ax[1].set(title="Level per 50 ms frame (dashed = noise floor)", ylabel="dBFS", xlabel="s")
ax[2].specgram(naive, Fs=fs // 4); ax[2].set(title=f"Naive {fs//4} Hz: aliased", ylabel="Hz")
ax[3].specgram(clean, Fs=fs // 4); ax[3].set(title=f"Filtered {fs//4} Hz", ylabel="Hz")
plt.tight_layout(); plt.savefig("analysis.png", dpi=120); plt.show()
