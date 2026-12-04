#!/usr/bin/env python3
"""HeySticky Helper: reads this Mac's Claude Code, Codex and Gemini plan limits and serves them to one paired Sticky.

    heysticky_helper.py pair     # once, over the USB cable: the Sticky shows "Pair with this Mac?" and you tap Pair
    heysticky_helper.py run      # the background service (launchd starts it at login)
    heysticky_helper.py check    # print what it reads now
    heysticky_helper.py unpair   # forget the Sticky

Links: the USB cable by default. While running, the helper asks the Sticky over the cable every few seconds whether
it wants a reading, and sends it signed with the pairing key (HMAC-SHA256; the key itself never crosses again).
With "Read over Wi-Fi" on in the Sticky's Web setup, the Sticky reads over Wi-Fi instead (no fallback between them).

Security (ROADMAP "AI Usage"): the key and this helper's certificate fingerprint go to the Sticky over the cable only.
On Wi-Fi the Sticky connects over TLS, accepts only that certificate, and sends the key; anything without the key
gets nothing. Nothing is announced on the network. Only percentages, reset times and plan names leave the Mac:
never a sign-in token. Standard library only (macOS ships Python 3.9).

How the limits are read (the same calls as vorssaint-utils and Agent Jam, written fresh here):
  Claude: Claude Code's control request `get_usage`; if that has no plan, `claude -p /usage` and the figures it
          saves in ~/.claude.json (cachedUsageUtilization).
  Codex:  `codex app-server`, `account/rateLimits/read`.
  Gemini: `~/.gemini/oauth_creds.json` -> `cloudcode-pa.googleapis.com/v1internal:retrieveUserQuota`.
"""
from __future__ import annotations

import base64, fcntl, glob, hashlib, hmac, http.server, json, os, re, secrets, select, shutil, socket, ssl, struct
import subprocess, sys, termios, threading, time, urllib.error, urllib.request

HOME = os.path.expanduser("~")
DIR = os.path.join(HOME, ".heysticky")
CONFIG, CERT, KEY = (os.path.join(DIR, n) for n in ("config.json", "cert.pem", "key.pem"))
PORT = 8767
FRESH_S = 55          # a reading this old is read again when the Sticky asks
CLI_TIMEOUT_S = 25
USAGE_CMD_EVERY_S = 300  # `claude -p /usage` (the fallback) at most this often
CH343 = (6790, 21971)    # 1A86:55D3, the Sticky's USB-serial chip
USB_POLL_S = 5           # calibration knob: how often the cable link asks the Sticky whether it wants a reading
BIN_DIRS = [os.path.join(HOME, ".local/bin"), os.path.join(HOME, ".claude/local"), "/opt/homebrew/bin", "/usr/local/bin",
            os.path.join(HOME, ".npm-global/bin"), os.path.join(HOME, ".bun/bin"), os.path.join(HOME, ".volta/bin")]


def log(msg: str) -> None:
    print(time.strftime("%Y-%m-%d %H:%M:%S"), msg, flush=True)


def find_exe(name: str) -> str | None:
    return shutil.which(name) or next((p for d in BIN_DIRS if os.access(p := os.path.join(d, name), os.X_OK)), None)


def cli_env() -> dict:
    """The person's environment minus another agent's routing and tokens, so the CLI uses its own sign-in."""
    keep = {"DISABLE_TELEMETRY", "DISABLE_ERROR_REPORTING", "CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC"}
    env = {k: v for k, v in os.environ.items() if k in keep or not k.startswith(("CLAUDE", "ANTHROPIC"))}
    env["DISABLE_AUTOUPDATER"] = "1"
    env["PATH"] = ":".join(BIN_DIRS + [env.get("PATH", "/usr/bin:/bin")])
    return env


def converse(cmd: list[str], messages: list[dict], done) -> dict | None:
    """Writes JSON lines to a CLI and returns the first reply line done() accepts, or None."""
    try:
        p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                             env=cli_env(), text=True)
    except OSError:
        return None
    try:
        for m in messages:
            p.stdin.write(json.dumps(m) + "\n")
        p.stdin.flush()
        end = time.time() + CLI_TIMEOUT_S
        while time.time() < end:
            if not select.select([p.stdout], [], [], 1)[0]:
                continue
            line = p.stdout.readline()
            if not line:
                break
            try:
                reply = json.loads(line)
            except ValueError:
                continue
            if done(reply):
                return reply
    finally:
        p.kill()
        p.wait()
    return None


def epoch(stamp) -> int:
    if isinstance(stamp, (int, float)):
        return int(stamp)
    try:
        from datetime import datetime
        return int(datetime.fromisoformat(str(stamp).replace("Z", "+00:00")).timestamp())
    except ValueError:
        return 0


def claude_windows(limits: dict) -> list[list[int]]:
    """five_hour / seven_day as [minutes, percent used, reset epoch (0 = not started)]."""
    out = []
    for key, mins in (("five_hour", 300), ("seven_day", 10080)):
        w = limits.get(key) if isinstance(limits, dict) else None
        if isinstance(w, dict) and isinstance(w.get("utilization"), (int, float)):
            out.append([mins, round(min(100, max(0, w["utilization"]))), epoch(w.get("resets_at")) if w.get("resets_at") else 0])
    return out


def claude_account() -> dict:
    """Only the plan and the cached figures from ~/.claude.json; the rest of the file (tokens included) is ignored."""
    try:
        with open(os.path.join(HOME, ".claude.json")) as f:
            state = json.load(f)
    except (OSError, ValueError):
        return {}
    org = (state.get("oauthAccount") or {}).get("organizationType") or ""
    cached = state.get("cachedUsageUtilization") or {}
    return {"plan": org.replace("claude_", "").title() if org.startswith("claude_") else "",
            "fetched": (cached.get("fetchedAtMs") or 0) / 1000, "limits": cached.get("utilization") or {}}


_last_usage_cmd = 0.0


def read_claude() -> dict:
    global _last_usage_cmd
    exe = find_exe("claude")
    if not exe:
        return {"state": "missing"}
    reply = converse([exe, "--print", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose",
                      "--no-session-persistence", "--tools", "", "--strict-mcp-config", "--mcp-config", '{"mcpServers":{}}',
                      "--setting-sources", "", "--settings", '{"disableAllHooks":true}'],
                     [{"type": "control_request", "request_id": "init", "request": {"subtype": "initialize"}},
                      {"type": "control_request", "request_id": "usage", "request": {"subtype": "get_usage", "skip_behaviors": True}}],
                     lambda r: r.get("type") == "control_response" and (r.get("response") or {}).get("request_id") == "usage")
    res = ((reply or {}).get("response") or {}).get("response") or {}
    acct = claude_account()
    plan = (res.get("subscription_type") or acct.get("plan") or "").title()
    if res.get("rate_limits_available") and (w := claude_windows(res.get("rate_limits") or {})):
        return {"state": "ok", "plan": plan, "w": w}
    # Fallback (Agent Jam): `claude -p /usage` saves the figures in ~/.claude.json.
    if time.time() - _last_usage_cmd > USAGE_CMD_EVERY_S:
        _last_usage_cmd = time.time()
        try:
            subprocess.run([exe, "-p", "/usage", "--settings", '{"disableAllHooks":true}', "--no-session-persistence"],
                           stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                           env=cli_env(), timeout=60)
        except (OSError, subprocess.TimeoutExpired):
            pass
        acct = claude_account()
    if time.time() - acct.get("fetched", 0) < 600 and (w := claude_windows(acct.get("limits"))):
        return {"state": "ok", "plan": plan, "w": w}
    return {"state": "signin", "plan": plan}


def read_codex() -> dict:
    exe = find_exe("codex")
    if not exe:
        return {"state": "missing"}
    reply = converse([exe, "-c", "features.plugins=false", "app-server"],
                     [{"id": 1, "method": "initialize", "params": {"clientInfo": {"name": "heysticky", "version": "1"}}},
                      {"method": "initialized"}, {"id": 2, "method": "account/rateLimits/read", "params": {}}],
                     lambda r: r.get("id") == 2)
    if not reply:
        return {"state": "error"}
    if "error" in reply:
        text = json.dumps(reply["error"]).lower()
        return {"state": "signin" if any(k in text for k in ("auth", "login", "sign")) else "error"}
    rl = (reply.get("result") or {}).get("rateLimits") or {}
    w = [[int(x.get("windowDurationMins") or 0), round(min(100, max(0, x.get("usedPercent") or 0))), int(x.get("resetsAt") or 0)]
         for x in (rl.get("primary"), rl.get("secondary")) if isinstance(x, dict)]
    return {"state": "ok" if w else "signin", "plan": str(rl.get("planType") or "").title(), "w": w}


def gemini_post(path: str, token: str, payload: dict) -> tuple[int, dict]:
    req = urllib.request.Request(
        f"https://cloudcode-pa.googleapis.com/v1internal:{path}",
        data=json.dumps(payload).encode(),
        headers={"Authorization": f"Bearer {token}", "Content-Type": "application/json"},
    )
    try:
        with urllib.request.urlopen(req, timeout=CLI_TIMEOUT_S) as resp:
            return resp.status, json.loads(resp.read().decode("utf-8", "replace"))
    except urllib.error.HTTPError as e:
        return e.code, {}
    except (OSError, ValueError):
        return 0, {}


def gemini_plan(info: dict) -> str:
    tier = (info.get("paidTier") or info.get("currentTier") or {})
    raw = str(tier.get("name") or tier.get("id") or "").lower()
    for word in ("ultra", "pro", "standard", "free"):
        if word in raw:
            return word.title()
    return ""


def gemini_group_windows(buckets: list[dict], now: float) -> list[list[int]]:
    """Collapse model quota buckets into up to 2 windows [mins, pct_used, reset_epoch], worst-case per window."""
    by_mins: dict[int, list[int]] = {}
    for b in buckets:
        rem = b.get("remainingFraction")
        if not isinstance(rem, (int, float)):
            continue
        pct = round(min(100, max(0, (1.0 - float(rem)) * 100)))
        rst = epoch(b.get("resetTime")) if b.get("resetTime") else 0
        delta = rst - now if rst > now else 0
        mins = 300 if 0 < delta <= 6 * 3600 else 1440 if 0 < delta <= 36 * 3600 else 10080 if delta > 36 * 3600 else 1440
        prev = by_mins.get(mins)
        if not prev or pct > prev[1]:
            by_mins[mins] = [mins, pct, rst]
    return [by_mins[k] for k in sorted(by_mins)][:2]


def read_gemini() -> dict:
    # ponytail: uses cached ~/.gemini/oauth_creds.json access_token; if expired returns signin until gemini refreshes it
    creds_path = os.path.join(HOME, ".gemini", "oauth_creds.json")
    if not find_exe("gemini") and not os.path.exists(creds_path):
        return {"state": "missing"}
    try:
        with open(creds_path) as f:
            creds = json.load(f)
    except (OSError, ValueError):
        return {"state": "signin"}
    token = creds.get("access_token") or ""
    expiry = creds.get("expiry_date") or 0
    if not token or (isinstance(expiry, (int, float)) and expiry > 0 and expiry / 1000 < time.time() - 30):
        return {"state": "signin"}
    code, info = gemini_post("loadCodeAssist", token, {"metadata": {"ideType": "IDE_UNSPECIFIED", "platform": "PLATFORM_UNSPECIFIED", "pluginType": "GEMINI"}})
    if code in (401, 403):
        return {"state": "signin"}
    plan = gemini_plan(info) if code == 200 else ""
    project = info.get("cloudaicompanionProject") if isinstance(info, dict) else None
    code, quota = gemini_post("retrieveUserQuota", token, {"project": project} if project else {})
    if code in (401, 403):
        return {"state": "signin"}
    if code != 200:
        return {"state": "error", "plan": plan}
    buckets = quota.get("buckets") or []
    now = time.time()
    gem_b = [b for b in buckets if "gemini" in str(b.get("modelId") or "").lower()]
    cg_b = [b for b in buckets if any(k in str(b.get("modelId") or "").lower() for k in ("claude", "gpt"))]
    w = gemini_group_windows(gem_b or buckets, now)
    w2 = gemini_group_windows(cg_b, now)
    return {"state": "ok" if (w or w2) else "signin", "plan": plan, "w": w, "w2": w2}


def mac_name() -> str:
    try:
        return subprocess.run(["scutil", "--get", "ComputerName"], capture_output=True, text=True).stdout.strip() or "Mac"
    except OSError:
        return "Mac"


def read_all() -> dict:
    out = {}
    threads = [threading.Thread(target=lambda k=k, f=f: out.__setitem__(k, f()))
               for k, f in (("claude", read_claude), ("codex", read_codex), ("gemini", read_gemini))]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    return {"v": 1, "at": int(time.time()), "mac": mac_name(), **out}


# ---------- config, certificate ----------
def load_config() -> dict:
    try:
        with open(CONFIG) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def save_config(cfg: dict) -> None:
    os.makedirs(DIR, mode=0o700, exist_ok=True)
    fd = os.open(CONFIG, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w") as f:
        json.dump(cfg, f)


def ensure_cert() -> str:
    """A self-signed P-256 certificate for this helper; returns its SHA-256 fingerprint (hex)."""
    if not (os.path.exists(CERT) and os.path.exists(KEY)):
        os.makedirs(DIR, mode=0o700, exist_ok=True)
        openssl = "/usr/bin/openssl" if os.access("/usr/bin/openssl", os.X_OK) else (shutil.which("openssl") or "openssl")
        # The curve by name: macOS's LibreSSL writes it out in full with -pkeyopt, and then no handshake works.
        quiet = {"check": True, "stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL}
        old = os.umask(0o077)
        try:
            subprocess.run([openssl, "ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", KEY], **quiet)
        finally:
            os.umask(old)
        subprocess.run([openssl, "req", "-new", "-x509", "-key", KEY, "-days", "3650", "-subj", "/CN=heysticky-helper",
                        "-out", CERT], **quiet)
    with open(CERT) as f:
        return hashlib.sha256(ssl.PEM_cert_to_DER_cert(f.read())).hexdigest()


# ---------- the server ----------
class Cache:
    def __init__(self):
        self.data, self.at, self.lock, self.busy = None, 0.0, threading.Lock(), False

    def refresh(self) -> None:
        try:
            data = read_all()
            with self.lock:
                self.data, self.at = data, time.time()
        finally:
            self.busy = False

    def get(self) -> dict | None:
        """The last reading; starts a new one when it is old. Only waits when there is none yet."""
        with self.lock:
            stale, busy = time.time() - self.at > FRESH_S, self.busy
            if stale and not busy:
                self.busy = True
                threading.Thread(target=self.refresh, daemon=True).start()
        end = time.time() + CLI_TIMEOUT_S + 5
        while self.data is None and time.time() < end:
            time.sleep(0.2)
        return self.data


class Handler(http.server.BaseHTTPRequestHandler):
    cache = Cache()

    def authorised(self) -> bool:
        key = load_config().get("key", "")
        given = self.headers.get("Authorization", "").removeprefix("Bearer ").strip()
        return bool(key) and hmac.compare_digest(given.encode(), key.encode())

    def reply(self, code: int, body: bytes = b"") -> None:
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path != "/usage" or not self.authorised():
            return self.reply(404)
        data = self.cache.get()
        self.reply(200 if data else 503, json.dumps(data or {}).encode())

    def do_POST(self):
        if self.path != "/unpair" or not self.authorised():
            return self.reply(404)
        cfg = load_config()
        cfg.pop("key", None)
        save_config(cfg)
        log("unpaired by the Sticky")
        self.reply(200)

    def log_message(self, fmt, *args):  # one line per request, no headers
        log(f"{self.client_address[0]} {fmt % args}")


def serve() -> None:
    ensure_cert()
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_2
    ctx.load_cert_chain(CERT, KEY)
    ctx.set_ecdh_curve("prime256v1")  # macOS's LibreSSL 2.8 picks no curve by itself, and the handshake fails
    class Server(http.server.ThreadingHTTPServer):
        daemon_threads = True

        # The TLS handshake runs here, in each connection's own thread, with a timeout. Wrapping the listening socket
        # instead ran it inside accept(): one client that stalled mid-handshake (a Sticky that rebooted or switched
        # Wi-Fi mode) blocked the helper for everyone, and the Sticky showed "Computer not found" for minutes.
        def finish_request(self, request, client_address):
            request.settimeout(15)
            with ctx.wrap_socket(request, server_side=True) as conn:
                self.RequestHandlerClass(conn, client_address, self)

        def handle_error(self, request, client_address):  # a failed handshake: one line, not a traceback
            log(f"{client_address[0]} connection failed: {sys.exc_info()[1]!r}")

    threading.Thread(target=usb_loop, args=(Handler.cache,), daemon=True).start()
    srv = Server(("0.0.0.0", PORT), Handler)
    log(f"serving on port {PORT}" + ("" if load_config().get("key") else " (not paired: run pair)"))
    srv.serve_forever()


# ---------- pairing over the USB cable ----------
def sticky_ports() -> list[str]:
    """Serial ports of USB devices with the Sticky's chip ID, from ioreg (no port is opened here)."""
    out = subprocess.run(["ioreg", "-r", "-c", "IOUSBHostDevice", "-l", "-w0"], capture_output=True, text=True).stdout
    ports, vid, pid = [], None, None
    for line in out.splitlines():
        if m := re.search(r'"idVendor" = (\d+)', line):
            vid = int(m.group(1))
        elif m := re.search(r'"idProduct" = (\d+)', line):
            pid = int(m.group(1))
        elif (m := re.search(r'"IOCalloutDevice" = "([^"]+)"', line)) and (vid, pid) == CH343 and m.group(1) not in ports:
            ports.append(m.group(1))
    return ports


class Port:
    """The Sticky's serial port at 115200, standard library only. Opening it does not restart the Sticky.
    Locked like esptool locks it, so a flash, `pair` and the cable link never talk over each other."""

    def __init__(self, path: str):
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            fcntl.flock(self.fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            a = termios.tcgetattr(self.fd)
            a[0] = a[1] = a[3] = 0
            a[2] = (a[2] & ~(termios.CSIZE | termios.PARENB | termios.CSTOPB | termios.HUPCL)) | termios.CS8 | termios.CREAD | termios.CLOCAL
            a[4] = a[5] = termios.B115200
            termios.tcsetattr(self.fd, termios.TCSANOW, a)
        except (OSError, termios.error):
            os.close(self.fd)  # never keep the lock on a port we couldn't set up
            raise
        self.buf = b""

    def send(self, line: str) -> None:
        """All of it, then wait until it has left: closing a non-blocking port right after a write can drop the rest
        (a reading arrived cut short and failed its signature check)."""
        data = (line + "\n").encode()
        while data:
            select.select([], [self.fd], [], 1)
            try:
                data = data[os.write(self.fd, data):]
            except BlockingIOError:
                pass
        termios.tcdrain(self.fd)

    def wait(self, prefix: str, secs: float) -> str | None:
        """The first line starting with prefix within secs (the Sticky's own log lines are skipped)."""
        end = time.time() + secs
        while time.time() < end:
            if select.select([self.fd], [], [], 0.2)[0]:
                try:
                    self.buf += os.read(self.fd, 4096)
                except BlockingIOError:
                    pass
            while b"\n" in self.buf:
                line, self.buf = self.buf.split(b"\n", 1)
                text = line.decode("utf-8", "replace").strip()
                if text.startswith(prefix):
                    return text
        return None

    def close(self) -> None:
        os.close(self.fd)


def lan_ip() -> str:
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("192.0.2.1", 9))  # no packet is sent: this only picks the interface
        return s.getsockname()[0]
    except OSError:
        return ""
    finally:
        s.close()


def wifi_hw(ip: str) -> str:
    """The hardware address of the interface that holds ip (on macOS, the private Wi-Fi address when that is on).
    The Sticky pins it in Wi-Fi mode, for networks that drop the Mac's ARP replies."""
    if not ip:
        return ""
    out = subprocess.run(["ifconfig"], capture_output=True, text=True).stdout
    for block in re.split(r"\n(?=\S)", out):
        if re.search(rf"\binet {re.escape(ip)}\b", block) and (m := re.search(r"\bether ((?:[0-9a-f]{1,2}:){5}[0-9a-f]{1,2})\b", block)):
            return ":".join(b.zfill(2) for b in m.group(1).split(":"))
    return ""


def sign(key: str, text: str) -> str:
    return hmac.new(key.encode(), text.encode(), hashlib.sha256).hexdigest()


def usb_loop(cache: Cache) -> None:
    """The cable link: every few seconds ask each Sticky on USB whether it wants a reading; send it signed."""
    while True:
        time.sleep(USB_POLL_S)
        key = load_config().get("key")
        ports = sticky_ports() if key else []
        if not ports:
            continue
        ip = lan_ip()
        addr = f"{ip or '-'} {wifi_hw(ip) or '-'}"
        for path in ports:
            try:
                p = Port(path)
            except (OSError, termios.error):
                continue  # busy (a flash, `pair` or a serial monitor that locks it) or just unplugged
            try:
                p.send(f"HEYSTICKY WANT? {addr} {sign(key, addr)}")
                if p.wait("HEYSTICKY WANT", 2) == "HEYSTICKY WANT 1" and (data := cache.get()):
                    body = json.dumps(data, separators=(",", ":"))  # ASCII, one line
                    p.send(f"HEYSTICKY USAGE {sign(key, body)} {body}")
                    # Hold the port until the Sticky has it: the driver drops what hasn't left when the port closes.
                    ack = p.wait("HEYSTICKY GOT", 3) or p.wait("HEYSTICKY BAD", 0) or "no answer"
                    log(f"usb {os.path.basename(path)} reading sent: {ack.removeprefix('HEYSTICKY ').lower()}")
            except (OSError, termios.error):
                pass  # unplugged mid-way
            finally:
                p.close()


def pair() -> int:
    fp = ensure_cert()
    key = secrets.token_hex(32)
    host = subprocess.run(["scutil", "--get", "LocalHostName"], capture_output=True, text=True).stdout.strip()
    name = base64.b64encode(mac_name().encode()).decode()
    print("Looking for the Sticky on USB…", flush=True)
    end, said = time.time() + 180, set()
    while time.time() < end:
        ports = sticky_ports()
        if not ports:
            if "cable" not in said:
                said.add("cable")
                print("No Sticky found over USB. Plug it into this Mac. If it is plugged in, the cable is probably "
                      "charge-only: try another USB-C cable.", flush=True)
            time.sleep(2)
            continue
        for path in ports:
            try:
                p = Port(path)
            except (OSError, termios.error) as e:
                print(f"Can't open {path}: {e.args[-1]}. Close any serial monitor using it.", flush=True)
                time.sleep(2)
                continue
            try:
                p.send("HEYSTICKY?")
                if not p.wait("HEYSTICKY HELLO", 2):
                    if "open" not in said:
                        said.add("open")
                        print("Found it. On the Sticky, open Apps › AI Usage (it has to be awake).", flush=True)
                    continue
                ip = lan_ip()
                p.send(f"HEYSTICKY PAIR {key} {fp} {PORT} {host}.local {ip or '-'} {name} {wifi_hw(ip) or '-'}")
                answer = p.wait("HEYSTICKY ", 2) or ""
                if answer == "HEYSTICKY NOTOPEN":  # not on AI Usage yet: keep asking until it is
                    if "open" not in said:
                        said.add("open")
                        print("Found it. On the Sticky, open Apps › AI Usage.", flush=True)
                    continue
                if not answer:  # 10e is up: the Sticky answers when Pair or Cancel is tapped
                    print("Tap Pair on the Sticky.", flush=True)
                    answer = p.wait("HEYSTICKY ", 90) or ""
                if answer == "HEYSTICKY PAIRED":
                    cfg = load_config()
                    cfg["key"] = key
                    save_config(cfg)
                    print("Paired. The Sticky now shows your limits.", flush=True)
                    return 0
                print("Cancelled on the Sticky." if answer == "HEYSTICKY CANCELLED" else "No answer from the Sticky.", flush=True)
                return 1
            finally:
                p.close()
        time.sleep(2)
    print("Gave up after 3 minutes.", flush=True)
    return 1


def main(argv: list[str]) -> int:
    cmd = argv[1] if len(argv) > 1 else ""
    if cmd == "run":
        serve()
    elif cmd == "pair":
        return pair()
    elif cmd == "check":
        print(json.dumps(read_all(), indent=1))
    elif cmd == "unpair":
        cfg = load_config()
        cfg.pop("key", None)
        save_config(cfg)
        print("Unpaired.")
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
