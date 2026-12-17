#!/usr/bin/env python3
"""Pixlpal PC Monitor: your computer's CPU, memory, disk, network and busiest apps, live on a Pixlpal L2.

1. Open LED Matrix on your Pixlpal. The phone app (or a click of the knob) shows its address.
2. On your computer:
       pip install psutil
       python3 pixlpal_pc_monitor.py 192.168.1.50
   Ctrl+C stops it and clears the screen.

No Pixlpal yet? `python3 pixlpal_pc_monitor.py --demo --png preview.png` saves one picture with sample values.

How it works: the script draws a 256 x 128 picture in memory (3 bytes, red green blue, per pixel, row by row from the
top left) and sends it to LED Matrix over DDP (UDP port 4048) a few times a second. Change draw() to show anything.
An NVIDIA graphics card is shown too when nvidia-smi is installed.

Windows, macOS and Linux, Python 3.8 or newer. MIT licence. Copyright (c) 2026 Meterbit.
"""
import argparse, math, os, platform, random, shutil, socket, struct, subprocess, time, zlib
from collections import deque

W, H = 256, 128

# ---- A small pixel font (5 x 7) -------------------------------------------------------------------------------------
_GLYPHS = """
0 .###. #...# #..## #.#.# ##..# #...# .###.
1 ..#.. .##.. ..#.. ..#.. ..#.. ..#.. .###.
2 .###. #...# ....# ...#. ..#.. .#... #####
3 ####. ....# ....# .###. ....# ....# ####.
4 ...#. ..##. .#.#. #..#. ##### ...#. ...#.
5 ##### #.... ####. ....# ....# #...# .###.
6 ..##. .#... #.... ####. #...# #...# .###.
7 ##### ....# ...#. ..#.. .#... .#... .#...
8 .###. #...# #...# .###. #...# #...# .###.
9 .###. #...# #...# .#### ....# ...#. .##..
A .###. #...# #...# ##### #...# #...# #...#
B ####. #...# #...# ####. #...# #...# ####.
C .###. #...# #.... #.... #.... #...# .###.
D ####. #...# #...# #...# #...# #...# ####.
E ##### #.... #.... ####. #.... #.... #####
F ##### #.... #.... ####. #.... #.... #....
G .###. #...# #.... #.### #...# #...# .####
H #...# #...# #...# ##### #...# #...# #...#
I ###.. .#... .#... .#... .#... .#... ###..
J ..### ...#. ...#. ...#. ...#. #..#. .##..
K #...# #..#. #.#.. ##... #.#.. #..#. #...#
L #.... #.... #.... #.... #.... #.... #####
M #...# ##.## #.#.# #.#.# #...# #...# #...#
N #...# #...# ##..# #.#.# #..## #...# #...#
O .###. #...# #...# #...# #...# #...# .###.
P ####. #...# #...# ####. #.... #.... #....
Q .###. #...# #...# #...# #.#.# #..#. .##.#
R ####. #...# #...# ####. #.#.. #..#. #...#
S .#### #.... #.... .###. ....# ....# ####.
T ##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..
U #...# #...# #...# #...# #...# #...# .###.
V #...# #...# #...# #...# #...# .#.#. ..#..
W #...# #...# #...# #.#.# #.#.# #.#.# .#.#.
X #...# #...# .#.#. ..#.. .#.#. #...# #...#
Y #...# #...# .#.#. ..#.. ..#.. ..#.. ..#..
Z ##### ....# ...#. ..#.. .#... #.... #####
% ##... ##..# ...#. ..#.. .#... #..## ...##
. ..... ..... ..... ..... ..... ##... ##...
, ..... ..... ..... ..... ##... .#... #....
: ..... ##... ##... ..... ##... ##... .....
/ ....# ....# ...#. ..#.. .#... #.... #....
- ..... ..... ..... ###.. ..... ..... .....
+ ..... ..#.. ..#.. ##### ..#.. ..#.. .....
( .#... #.... #.... #.... #.... #.... .#...
) #.... .#... .#... .#... .#... .#... #....
' #.... #.... ..... ..... ..... ..... .....
_ ..... ..... ..... ..... ..... ..... #####
? .###. #...# ....# ...#. ..#.. ..... ..#..
! #.... #.... #.... #.... #.... ..... #....
° .#... #.#.. .#... ..... ..... ..... .....
↓ ..#.. ..#.. ..#.. ..#.. #.#.# .###. ..#..
↑ ..#.. .###. #.#.# ..#.. ..#.. ..#.. ..#..
⚡ ...#. ..#.. .#... ####. ..#.. .#... #....
"""
FONT = {" ": (3, [])}
for _line in _GLYPHS.strip().splitlines():
    _ch, *_rows = _line.split()
    _pix = [(x, y) for y, r in enumerate(_rows) for x, v in enumerate(r) if v == "#"]
    _w = 5 if _ch.isdigit() else max(x for x, _ in _pix) + 1      # digits keep one width, so numbers don't jump
    FONT[_ch] = (_w, _pix)

def text_width(t, scale=1):
    return max(0, sum((FONT.get(c, FONT["?"])[0] + 1) * scale for c in t.upper()) - scale)

# ---- Drawing --------------------------------------------------------------------------------------------------------
class Canvas:
    def __init__(self):
        self.buf = bytearray(W * H * 3)

    def clear(self):
        self.buf[:] = bytes(W * H * 3)

    def rect(self, x, y, w, h, c):
        x0, y0, x1, y1 = max(0, x), max(0, y), min(W, x + w), min(H, y + h)
        if x1 <= x0 or y1 <= y0:
            return
        row = bytes(c) * (x1 - x0)
        for yy in range(y0, y1):
            o = (yy * W + x0) * 3
            self.buf[o:o + len(row)] = row

    def text(self, x, y, t, c, scale=1, align="left"):
        t = t.upper()
        w = text_width(t, scale)
        if align == "right":
            x -= w
        elif align == "center":
            x -= w // 2
        for ch in t:
            gw, pix = FONT.get(ch, FONT["?"])
            for gx, gy in pix:
                self.rect(x + gx * scale, y + gy * scale, scale, scale, c)
            x += (gw + 1) * scale
        return w

WHITE, GREY, DIM = (235, 235, 235), (130, 150, 160), (22, 32, 38)
TEAL, ORANGE, GREEN, PINK = (0, 200, 210), (255, 130, 20), (40, 220, 90), (230, 80, 200)

def load_colour(pct):
    """Green when quiet, yellow when busy, red when flat out."""
    p = max(0.0, min(1.0, pct / 100))
    if p < 0.6:
        k = p / 0.6
        return (int(40 + 215 * k), int(220 - 20 * k), int(90 - 90 * k))
    k = (p - 0.6) / 0.4
    return (255, int(200 - 150 * k), int(40 * k))

def dim(c, k=0.35):
    return tuple(int(v * k) for v in c)

def bar(cv, x, y, w, h, pct, c=None):
    cv.rect(x, y, w, h, DIM)
    cv.rect(x, y, round(w * max(0, min(100, pct)) / 100), h, c or load_colour(pct))

def graph(cv, x, y, w, h, values, top, colour_of):
    """Newest value on the right; one column per sample."""
    for k in (1, 2, 3):
        cv.rect(x, y + h * k // 4, w, 1, (14, 22, 26))
    vals = list(values)[-w:]
    for i, v in enumerate(vals):
        hh = round(h * min(v, top) / top) if top else 0
        if hh:
            cx, c = x + w - len(vals) + i, colour_of(v)
            cv.rect(cx, y + h - hh, 1, hh, dim(c))
            cv.rect(cx, y + h - hh, 1, 1, c)

def line(cv, x, y, w, h, values, top, c):
    vals = list(values)[-w:]
    prev = None
    for i, v in enumerate(vals):
        yy = y + h - 1 - round((h - 1) * min(v, top) / top) if top else y + h - 1
        cx = x + w - len(vals) + i
        a, b = (yy, yy) if prev is None else (min(prev, yy), max(prev, yy))
        cv.rect(cx, a, 1, b - a + 1, c)
        prev = yy

def gb(n):
    return f"{n / 1e9:.1f}" if n < 100e9 else f"{n / 1e9:.0f}"

def rate(n):
    for unit, k in (("GB/S", 1e9), ("MB/S", 1e6), ("KB/S", 1e3)):
        if n >= k:
            return f"{n / k:.1f} {unit}" if n < 100 * k else f"{n / k:.0f} {unit}"
    return f"{n:.0f} B/S"

def uptime(s):
    d, h, m = int(s // 86400), int(s % 86400 // 3600), int(s % 3600 // 60)
    return f"{d}D {h}H" if d else f"{h}H {m:02d}M"

def draw(cv, st):
    cv.clear()
    # Header: computer name, system, clock
    cv.rect(0, 0, W, 11, (0, 46, 58))
    cv.text(3, 2, st.host, WHITE)
    cv.text(W // 2 + 8, 2, st.system, (120, 200, 210), align="center")
    cv.text(W - 3, 2, time.strftime("%H:%M:%S"), WHITE, align="right")
    cv.rect(127, 14, 1, H - 16, (16, 26, 30))

    # CPU: total, each core, the last two minutes
    cv.text(3, 15, "CPU", TEAL)
    extra = []
    if st.temp is not None:
        extra.append(f"{st.temp:.0f}°C")
    if st.ghz:
        extra.append(f"{st.ghz:.1f} GHZ")
    cv.text(124, 15, "  ".join(extra) or f"{len(st.cores)} CORES", GREY, align="right")
    cv.text(3, 26, f"{st.cpu:.0f}%", load_colour(st.cpu), scale=3)
    cores = st.cores
    if len(cores) > 24:                                     # many cores: average them in groups
        g = math.ceil(len(cores) / 24)
        cores = [sum(cores[i:i + g]) / len(cores[i:i + g]) for i in range(0, len(cores), g)]
    bw = max(1, (46 - (len(cores) - 1)) // len(cores))
    bx = 124 - (bw + 1) * len(cores) + 1
    for i, v in enumerate(cores):
        hh = max(1, round(21 * v / 100))
        cv.rect(bx + i * (bw + 1), 26, bw, 21, DIM)
        cv.rect(bx + i * (bw + 1), 47 - hh, bw, hh, load_colour(v))
    graph(cv, 3, 52, 121, 28, st.cpu_hist, 100, load_colour)
    cv.text(3, 84, f"{st.procs} PROCS", GREY)
    cv.text(124, 84, "UP " + uptime(st.up), GREY, align="right")

    # Busiest apps
    cv.text(3, 94, "BUSIEST", TEAL)
    for i, (name, pct) in enumerate(st.top[:3]):
        y = 103 + i * 9
        cv.text(3, y, name[:15], WHITE)
        cv.text(124, y, f"{pct:.1f}%" if pct < 10 else f"{pct:.0f}%", load_colour(pct), align="right")

    # Memory and disk
    cv.text(131, 15, "MEMORY", TEAL)
    cv.text(252, 15, f"{gb(st.mem_used)}/{gb(st.mem_total)} GB", GREY, align="right")
    bar(cv, 131, 24, 122, 6, 100 * st.mem_used / st.mem_total)
    cv.text(131, 35, "DISK", TEAL)
    cv.text(252, 35, f"{gb(st.disk_used)}/{gb(st.disk_total)} GB", GREY, align="right")
    bar(cv, 131, 44, 122, 6, 100 * st.disk_used / st.disk_total)

    # Network: download filled, upload as a line, scaled to the busiest moment on screen
    cv.text(131, 55, "NETWORK", TEAL)
    cv.text(131, 64, "↓ " + rate(st.down), GREEN)
    cv.text(252, 64, "↑ " + rate(st.up_rate), ORANGE, align="right")
    top = max(max(st.down_hist), max(st.up_hist), 50e3)
    graph(cv, 131, 74, 122, 28, st.down_hist, top, lambda v: GREEN)
    line(cv, 131, 74, 122, 28, st.up_hist, top, ORANGE)

    # Graphics card, else battery, else the time it took to fill the graph
    if st.gpu:
        u, t, mu, mt = st.gpu
        cv.text(131, 108, "GPU", PINK)
        cv.text(252, 108, f"{t:.0f}°C  {mu / 1024:.1f}/{mt / 1024:.0f} GB", GREY, align="right")
        bar(cv, 131, 117, 122, 6, u)
    elif st.battery:
        pct, plugged = st.battery
        cv.text(131, 108, "BATTERY" + (" ⚡" if plugged else ""), TEAL)
        cv.text(252, 108, f"{pct:.0f}%", load_colour(100 - pct), align="right")
        bar(cv, 131, 117, 122, 6, pct, load_colour(100 - pct))
    else:
        cv.text(131, 108, "PEAK", TEAL)
        cv.text(252, 108, "↓ " + rate(max(st.down_hist)), GREY, align="right")
        cv.text(252, 117, "↑ " + rate(max(st.up_hist)), GREY, align="right")

# ---- The numbers ----------------------------------------------------------------------------------------------------
class Stats:
    HISTORY = 122                                           # one sample a second: two minutes of graph

    def __init__(self, demo):
        self.demo = demo
        self.host = (platform.node().split(".")[0] or "MY PC").upper()[:16]
        self.system = {"Darwin": "MACOS", "Windows": "WINDOWS", "Linux": "LINUX"}.get(platform.system(), platform.system().upper())
        self.cpu_hist, self.down_hist, self.up_hist = (deque([0.0] * self.HISTORY, self.HISTORY) for _ in range(3))
        self.gpu_ok = bool(shutil.which("nvidia-smi")) and not demo
        self.gpu, self.gpu_at = None, 0.0
        if demo:
            self.host, self.system = "STUDIO-PC", "WINDOWS"
            self.t = 0.0
            for _ in range(self.HISTORY):
                self._demo()
            return
        import psutil
        self.ps = psutil
        self.net = psutil.net_io_counters()
        self.net_at = time.time()
        self.disk_path = os.environ.get("SystemDrive", "C:") + "\\" if os.name == "nt" else "/"
        if os.path.isdir("/System/Volumes/Data"):              # macOS: your files are on the Data volume
            self.disk_path = "/System/Volumes/Data"
        psutil.cpu_percent(percpu=True)
        self.update()

    def update(self):
        if self.demo:
            return self._demo()
        ps, now = self.ps, time.time()
        self.cores = ps.cpu_percent(percpu=True)
        self.cpu = sum(self.cores) / len(self.cores)
        try:
            f = ps.cpu_freq()
            self.ghz = f.current / 1000 if f and f.current else None
        except Exception:
            self.ghz = None
        self.temp = None
        try:
            for name, entries in (ps.sensors_temperatures() or {}).items():
                if entries and name in ("coretemp", "k10temp", "zenpower", "cpu_thermal", "cpu-thermal", "acpitz"):
                    self.temp = entries[0].current
                    break
        except Exception:
            pass
        m = ps.virtual_memory()
        self.mem_used, self.mem_total = m.total - m.available, m.total
        d = ps.disk_usage(self.disk_path)
        self.disk_used, self.disk_total = d.used, d.total
        n, dt = ps.net_io_counters(), max(1e-3, now - self.net_at)
        self.down, self.up_rate = (n.bytes_recv - self.net.bytes_recv) / dt, (n.bytes_sent - self.net.bytes_sent) / dt
        self.net, self.net_at = n, now
        self.up = now - ps.boot_time()
        try:
            b = ps.sensors_battery()
            self.battery = (b.percent, b.power_plugged) if b else None
        except Exception:
            self.battery = None
        by_name, count = {}, 0
        for p in ps.process_iter(["name"]):
            count += 1
            try:
                c = p.cpu_percent(None)
            except ps.Error:
                continue
            name = (p.info["name"] or "?").upper()
            if p.pid == 0 or name in ("SYSTEM IDLE PROCESS", "IDLE", "KERNEL_TASK"):
                continue
            name = name[:-4] if name.endswith(".EXE") else name
            by_name[name] = by_name.get(name, 0) + c / len(self.cores)
        self.procs = count
        self.top = sorted(by_name.items(), key=lambda kv: -kv[1])[:3]
        if self.gpu_ok and now - self.gpu_at > 2:
            self.gpu_at = now
            try:
                out = subprocess.run(["nvidia-smi", "--query-gpu=utilization.gpu,temperature.gpu,memory.used,memory.total",
                                      "--format=csv,noheader,nounits"], capture_output=True, text=True, timeout=2).stdout
                self.gpu = tuple(float(v) for v in out.splitlines()[0].split(","))
            except Exception:
                self.gpu, self.gpu_ok = None, False
        self._remember()

    def _demo(self):
        """Believable sample values, for --demo."""
        self.t += 1
        t, rnd = self.t, random.Random(int(self.t))
        busy = 38 + 22 * math.sin(t / 9) + 10 * math.sin(t / 3.1) + rnd.uniform(-6, 6)
        self.cores = [max(2, min(100, busy + 30 * math.sin(t / 4 + i * 1.7) + rnd.uniform(-10, 10))) for i in range(16)]
        self.cpu = sum(self.cores) / len(self.cores)
        self.ghz, self.temp = 4.3, 58 + busy / 6
        self.mem_used, self.mem_total = 21.4e9, 32e9
        self.disk_used, self.disk_total = 612e9, 1000e9
        self.down = max(0, 4.2e6 + 3.8e6 * math.sin(t / 6) + (14e6 if 40 < t % 70 < 52 else 0) + rnd.uniform(-5e5, 5e5))
        self.up_rate = max(0, 0.9e6 + 0.7e6 * math.sin(t / 5 + 1) + rnd.uniform(-2e5, 2e5))
        self.up, self.procs, self.battery = 3 * 86400 + 4 * 3600, 418, None
        self.top = [("BLENDER", 31.0), ("CHROME", 12.0), ("CODE", 4.0)]
        self.gpu = (64.0, 61.0, 5.3 * 1024, 12 * 1024)
        self._remember()

    def _remember(self):
        self.cpu_hist.append(self.cpu)
        self.down_hist.append(self.down)
        self.up_hist.append(self.up_rate)

# ---- Sending it -----------------------------------------------------------------------------------------------------
def send_ddp(sock, ip, data, seq):
    """DDP: 10-byte header, then up to 1440 bytes of pixels at a byte offset. The last packet asks for the picture."""
    step = 480 * 3
    for off in range(0, len(data), step):
        chunk = data[off:off + step]
        last = off + step >= len(data)
        head = bytes([0x41 if last else 0x40, seq & 0x0F, 0x0B, 0x01]) + off.to_bytes(4, "big") + len(chunk).to_bytes(2, "big")
        sock.sendto(head + chunk, (ip, 4048))

def save_png(path, data, scale):
    rows = bytearray()
    for y in range(H * scale):
        line = data[(y // scale) * W * 3:(y // scale + 1) * W * 3]
        rows.append(0)
        rows += b"".join(line[i:i + 3] * scale for i in range(0, len(line), 3)) if scale > 1 else line
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W * scale, H * scale, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))

def main():
    p = argparse.ArgumentParser(description="Show this computer's performance on a Pixlpal L2 running LED Matrix.")
    p.add_argument("ip", nargs="?", help="the address LED Matrix shows, e.g. 192.168.1.50")
    p.add_argument("--fps", type=float, default=5, help="pictures a second (default 5)")
    p.add_argument("--demo", action="store_true", help="sample values instead of this computer's")
    p.add_argument("--png", metavar="FILE", help="save one picture to FILE instead of sending")
    p.add_argument("--scale", type=int, default=4, help="--png: size of each pixel (default 4)")
    a = p.parse_args()
    if not a.ip and not a.png:
        p.error("give the Pixlpal's address, or --png FILE")
    try:
        st = Stats(a.demo)
    except ImportError:
        raise SystemExit("This needs psutil: pip install psutil   (or try --demo)")
    cv = Canvas()
    if a.png:
        if not a.demo:
            time.sleep(1)
            st.update()
        draw(cv, st)
        save_png(a.png, cv.buf, max(1, a.scale))
        print("saved", a.png)
        return
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    print(f"Sending to {a.ip} (open LED Matrix on Pixlpal). Ctrl+C to stop.")
    seq, last = 1, time.time()
    try:
        while True:
            t0 = time.time()
            if t0 - last >= 1:
                st.update()
                last = t0
            draw(cv, st)
            send_ddp(sock, a.ip, cv.buf, seq)
            seq += 1
            time.sleep(max(0, 1 / a.fps - (time.time() - t0)))
    except KeyboardInterrupt:
        cv.clear()
        send_ddp(sock, a.ip, cv.buf, seq)
        print("\nstopped")

if __name__ == "__main__":
    main()
