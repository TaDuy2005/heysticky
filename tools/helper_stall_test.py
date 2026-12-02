"""Check: a client that connects and never finishes the TLS handshake must not block the helper for others.
usage: /usr/bin/python3 -I tools/helper_stall_test.py [host] [port]   (default 127.0.0.1 8767; run outside the sandbox)"""
import socket, ssl, sys, time

host = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
port = int(sys.argv[2]) if len(sys.argv) > 2 else 8767

stall = socket.create_connection((host, port), timeout=5)  # opens, then says nothing (like a Sticky that rebooted mid-connect)
time.sleep(0.5)
ctx = ssl.create_default_context()
ctx.check_hostname, ctx.verify_mode = False, ssl.CERT_NONE  # the pinned fingerprint is the Sticky's job; here only the handshake matters
t0 = time.time()
try:
    with socket.create_connection((host, port), timeout=5) as raw, ctx.wrap_socket(raw) as s:
        s.sendall(b"GET /usage HTTP/1.0\r\n\r\n")  # no key: the helper answers 404
        status = s.recv(64).split(b"\r\n")[0].decode()
    print(f"PASS: {status!r} in {time.time() - t0:.1f} s with a stalled client open")
    ok = True
except OSError as e:
    print(f"FAIL: second client got {e!r} after {time.time() - t0:.1f} s")
    ok = False
stall.close()
sys.exit(0 if ok else 1)
