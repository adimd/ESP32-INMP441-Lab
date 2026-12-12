# live_plot.py - live plot of any program that prints "label:value" lines
# (programs 10, 11, 12 in plot mode). Saves everything it saw to live_log.csv.
# usage: python live_plot.py <PORT> [SECONDS_SHOWN]
#   e.g. python live_plot.py COM5 30
# Close the Arduino Serial Monitor / Plotter first.
import sys, time, csv, collections
import serial
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation

PORT = sys.argv[1]
WINDOW = float(sys.argv[2]) if len(sys.argv) > 2 else 30.0
ser = serial.Serial(PORT, 921600, timeout=0.05)
t0 = time.time()
series = collections.OrderedDict()            # label -> deque of (t, value)
log = open("live_log.csv", "w", newline="")
writer = csv.writer(log)
writer.writerow(["t_s", "label", "value"])

fig, ax = plt.subplots(figsize=(10, 5))
lines = {}

def read_serial():
    while ser.in_waiting:
        raw = ser.readline().decode(errors="ignore").strip()
        t = time.time() - t0
        for part in raw.replace("\t", " ").split():
            if ":" not in part:
                continue
            label, _, val = part.partition(":")
            try:
                v = float(val)
            except ValueError:
                continue
            series.setdefault(label, collections.deque()).append((t, v))
            writer.writerow([f"{t:.3f}", label, v])

def update(_):
    read_serial()
    now = time.time() - t0
    for label, d in series.items():
        while d and d[0][0] < now - WINDOW:
            d.popleft()
        if label not in lines:
            (lines[label],) = ax.plot([], [], label=label)
            ax.legend(loc="upper left")
        lines[label].set_data([p[0] for p in d], [p[1] for p in d])
    ax.set_xlim(max(0, now - WINDOW), max(WINDOW, now))
    ax.relim()
    ax.autoscale_view(scalex=False)
    return list(lines.values())

ax.set_xlabel("seconds since start")
ax.set_title(f"Live from {PORT} (last {WINDOW:.0f} s) - logging to live_log.csv")
ani = FuncAnimation(fig, update, interval=100, cache_frame_data=False)
try:
    plt.show()
finally:
    log.close()
    ser.close()
