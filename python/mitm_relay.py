# mitm_relay.py - a classroom "man in the middle", entirely on your own laptop.
# Receives program 13's packets on port 5006, ADDS 20 dB to the level (a fake
# noise-pollution spike), and forwards the altered packet to udp_receiver.py on 5005.
# The signature is passed through unchanged - so a signed packet fails the check.
#
# usage: python mitm_relay.py
# In program 13, set PC_PORT = 5006 (the relay) instead of 5005.
# Run this only on a network and devices you own.
import socket

LISTEN_PORT, FORWARD = 5006, ("127.0.0.1", 5005)
FAKE_DB = 20.0

rx = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
rx.bind(("", LISTEN_PORT))
tx = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
print(f"Relay listening on {LISTEN_PORT}, forwarding to {FORWARD[0]}:{FORWARD[1]} with +{FAKE_DB:.0f} dB")

while True:
    data, addr = rx.recvfrom(256)
    line = data.decode(errors="replace").strip()
    body, sep, sig = line.partition(",sig=")
    parts = body.split(",")
    if len(parts) == 3:
        parts[2] = f"{float(parts[2]) + FAKE_DB:.1f}"     # tamper with the reading
        line = ",".join(parts) + (sep + sig if sep else "")
    tx.sendto(line.encode(), FORWARD)
    print(f"altered -> {line}")
