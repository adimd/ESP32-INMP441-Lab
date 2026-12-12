# udp_receiver.py - receives program 13's readings and checks them.
# Checks: signature (HMAC), lost packets (sequence gaps), replays (old sequence numbers).
# usage: python udp_receiver.py [PORT]      default port 5005
import sys, socket, hmac, hashlib

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 5005
SECRET = b"lab-secret-change-me"               # must match the sketch

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind(("", PORT))
print(f"Listening on UDP port {PORT}. Ctrl+C to stop.")
last_seq, received, lost, bad, unsigned = None, 0, 0, 0, 0

try:
    while True:
        data, addr = sock.recvfrom(256)
        line = data.decode(errors="replace").strip()
        received += 1
        body, sep, sig = line.partition(",sig=")
        parts = body.split(",")
        if len(parts) != 3:
            print(f"MALFORMED  {line}")
            continue
        seq, ms, level = int(parts[0]), int(parts[1]), float(parts[2])

        if not sep:
            status = "UNSIGNED (cannot tell if altered)"
            unsigned += 1
        else:
            expected = hmac.new(SECRET, body.encode(), hashlib.sha256).hexdigest()[:16]
            if hmac.compare_digest(expected, sig):
                status = "ok, signature valid"
            else:
                status = "INVALID SIGNATURE - altered in transit!"
                bad += 1

        if last_seq is not None:
            if seq <= last_seq:
                status += " | REPLAY or reordered (old sequence number)"
            elif seq > last_seq + 1:
                lost += seq - last_seq - 1
                status += f" | {seq - last_seq - 1} packet(s) lost"
        last_seq = max(seq, last_seq) if last_seq is not None else seq

        print(f"from {addr[0]}  seq {seq:6d}  level {level:6.1f} dBFS  {status}")
except KeyboardInterrupt:
    print(f"\nreceived {received}, lost {lost}, invalid {bad}, unsigned {unsigned}")
