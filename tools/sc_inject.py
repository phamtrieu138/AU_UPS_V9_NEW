#!/usr/bin/env python3
"""Bước 1 thử ngắn mạch: bơm tín hiệu UTG932E (USB, NI-VISA) vào net CT2 qua trở nối tiếp, đọc khung CURR_DIAG.

Firmware phải build với #define CURR_DIAG (khung 500 ms: đỉnh dương/âm, số lần cắt, mẫu làm cắt, mã lỗi).

    python sc_inject.py COM3 noise                 # output TẮT: đo nền (đỉnh nhiễu) 3 s
    python sc_inject.py COM3 gain                  # sin 50 Hz biên độ nhỏ, đo count/V, ước Vpp cần cho ±300 count
    python sc_inject.py COM3 pulse --pol + --peak 300   # xung 1 ms dương, 10 Hz -> chỉ bán kỳ DƯƠNG vượt ngưỡng
    python sc_inject.py COM3 pulse --pol - --peak 300   # xung âm -> chỉ bán kỳ ÂM
    python sc_inject.py COM3 sine --peak 300       # sin 50 Hz liên tục -> cắt, thử lại 2 lần, chốt 0x04
    python sc_inject.py COM3 ramp --pol +          # tăng dần đỉnh xung tới khi cắt -> ngưỡng thực

Lưu ý:
- Quá tải RMS: định mức 3,73 A ~ 34 count RMS. Sin đỉnh > ~48 count giữ lâu sẽ báo quá tải 0x01, nên
  'gain' chỉ dùng đỉnh <= --gmax (mặc định 40 count) và tắt output giữa các bước.
- Xung vuông được cân offset để trung bình = 0 (CT không truyền DC, không đẩy dòng DC vào cuộn CT).
- Mọi lệnh đều TẮT output khi kết thúc, kể cả khi Ctrl+C.
- Hệ số count/V lưu ở sc_gain.json (cùng thư mục) để pulse/sine/ramp dùng lại.
"""
import sys
import os
import json
import time
import argparse
import threading
import datetime

import curr_diag as cd

VISA_LIB = r"C:\Windows\System32\visa64.dll"
GEN_ID = "0x6656::0x0834"           # UNI-T UTG900E
A_PER_COUNT = 0.11075
TH_L0 = 280
TH_LOW = 220
GAIN_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sc_gain.json")
V_LEVEL_MAX = 10.0                  # |mức điện áp| tối đa của UTG (High-Z)


# ---------------------------------------------------------------- máy phát
class Gen:
    def __init__(self):
        import pyvisa
        self.rm = pyvisa.ResourceManager(VISA_LIB)
        res = [r for r in self.rm.list_resources() if GEN_ID.lower() in r.lower()]
        if not res:
            raise SystemExit("Không thấy UTG900E trên USB")
        self.i = self.rm.open_resource(res[0])
        self.i.timeout = 2000
        print("Máy phát:", self.i.query("*IDN?").strip())
        self.off()

    def w(self, c):
        self.i.write(c)
        time.sleep(0.08)

    def q(self, c):
        return self.i.query(c).strip()

    def off(self):
        self.w(":CHANnel1:OUTPut OFF")

    def on(self):
        self.w(":CHANnel1:OUTPut ON")

    def _check(self, name, cmd, val):
        got = float(self.q(cmd))
        if abs(got - val) > 1e-3 * max(1.0, abs(val)):
            raise SystemExit(f"UTG không nhận {name} = {val} (đọc lại {got})")

    def sine(self, freq, vpp):
        self.off()
        self.w(":CHANnel1:MODe CONTinue")
        self.w(":CHANnel1:BASE:WAVe SINe")
        self.w(f":CHANnel1:BASE:FREQuency {freq}")
        self.w(":CHANnel1:BASE:OFFSet 0")
        self.w(f":CHANnel1:BASE:AMPLitude {vpp:.4f}")
        self._check("biên độ", ":CHANnel1:BASE:AMPLitude?", round(vpp, 4))

    def pulse(self, freq, duty_pct, vpk, pol):
        """Xung vuông trung bình 0: mức xung = pol*vpk trong duty, mức nền ngược dấu nhỏ còn lại."""
        d = duty_pct / 100.0
        hi, lo = vpk, -vpk * d / (1 - d)          # xung dương ở mức cao trong duty
        duty = duty_pct
        if pol < 0:                               # xung âm: mức thấp -vpk trong duty -> duty mức cao = 100 - duty
            hi, lo = vpk * d / (1 - d), -vpk
            duty = 100 - duty_pct
        if max(abs(hi), abs(lo)) > V_LEVEL_MAX:
            raise SystemExit(f"Cần mức {vpk:.2f} V > {V_LEVEL_MAX} V của UTG: giảm trở nối tiếp 330R")
        self.off()
        self.w(":CHANnel1:MODe CONTinue")
        self.w(":CHANnel1:BASE:WAVe SQUare")
        self.w(f":CHANnel1:BASE:FREQuency {freq}")
        self.w(f":CHANnel1:BASE:DUTY {duty}")
        self.w(f":CHANnel1:BASE:AMPLitude {hi - lo:.4f}")
        self.w(f":CHANnel1:BASE:OFFSet {(hi + lo) / 2:.4f}")
        self._check("duty", ":CHANnel1:BASE:DUTY?", duty)
        self._check("biên độ", ":CHANnel1:BASE:AMPLitude?", round(hi - lo, 4))
        return hi, lo


# ---------------------------------------------------------------- khung UART: 0xAA (500 ms) + AB CD (scope)
SCOPE_N = 128
SCOPE_PRE = 32
SC_LEN = 2 * (SCOPE_N + 3)


def frames_all(port, stop):
    """Sinh ('d', 16 x int16) cho khung chẩn đoán 500 ms và ('s', mẫu đã xếp theo thời gian) cho khung scope."""
    import serial
    import struct
    buf = bytearray()
    with serial.Serial(port, cd.BAUD, timeout=0.05) as s:
        while not stop():
            buf += s.read(512)
            while True:
                ia, ib = buf.find(0xAA), buf.find(b"\xAB\xCD")
                cands = [x for x in (ia, ib) if x >= 0]
                if not cands:
                    if buf and buf[-1] == 0xAB:
                        del buf[:-1]
                    else:
                        buf.clear()
                    break
                i = min(cands)
                if i:
                    del buf[:i]
                if buf[:2] == b"\xAB\xCD":
                    if len(buf) < SC_LEN:
                        break
                    w = struct.unpack("<" + "h" * (SCOPE_N + 3), bytes(buf[:SC_LEN]))
                    if (sum(x & 0xFFFF for x in w[1:SCOPE_N + 2]) & 0xFFFF) == (w[SCOPE_N + 2] & 0xFFFF):
                        del buf[:SC_LEN]
                        old = w[1] & (SCOPE_N - 1)
                        data = w[2:2 + SCOPE_N]
                        yield "s", list(data[old:]) + list(data[:old])
                        continue
                    del buf[0]
                    continue
                if len(buf) < cd.FRAME:
                    break
                data = bytes(buf[1:1 + 2 * cd.NCH])
                if (sum(data) & 0xFF) != buf[cd.FRAME - 1]:
                    del buf[0]
                    continue
                del buf[:cd.FRAME]
                yield "d", struct.unpack("<" + "h" * cd.NCH, data)


def scope_analyze(words):
    """words: SCOPE_N int16 = d*4 | cờ (b0 mẫu xác nhận 50 µs, b1 mẫu làm cắt). Trả dict + list (t_us, d, cờ)."""
    pts, t = [], 0
    for k, w in enumerate(words):
        f, d = w & 3, w >> 2
        if k:
            t += 50 if f & 1 else 150
        pts.append((t, d, f))
    pos = max(p[1] for p in pts)
    neg = min(p[1] for p in pts)
    cut = next((p for p in pts if p[2] & 2), None)
    over = next((p for p in pts if abs(p[1]) >= TH_L0), None)
    trig = next((p for p in pts[SCOPE_PRE - 2:] if abs(p[1]) >= 150), None)
    res = dict(pos=pos, neg=neg, n220=sum(abs(p[1]) >= TH_LOW for p in pts),
               nconf=sum(p[2] & 1 for p in pts), cut=cut, over=over, trig=trig)
    if cut:
        res["half"] = "DƯƠNG" if cut[1] > 0 else "ÂM"
        first = next((p for p in pts if abs(p[1]) >= TH_LOW and (p[1] > 0) == (cut[1] > 0)), None)
        res["dt_220"] = cut[0] - first[0] if first else None
        res["dt_280"] = cut[0] - over[0] if over and over[0] <= cut[0] else None
        # sau cắt: dòng (ở đây là tín hiệu bơm) có còn không -> chỉ để tham khảo
    return res, pts


def scope_text(res):
    s = f"SCOPE đỉnh +{res['pos']} / {res['neg']} count, {res['n220']} mẫu |d|>=220, {res['nconf']} mẫu xác nhận 50µs"
    if res["cut"]:
        c = res["cut"]
        s += (f" | CẮT bán kỳ {res['half']} ở mẫu {c[1]:+d} (t={c[0]} µs)"
              f", từ mẫu đầu >=280: {res['dt_280']} µs, từ mẫu đầu >=220: {res['dt_220']} µs")
    else:
        s += " | không cắt trong khung"
    return s


# ---------------------------------------------------------------- đọc khung UART nền
class Board:
    def __init__(self, port):
        self.port = port
        self.lock = threading.Lock()
        self.rows = []
        self.err = None
        self.stop = False
        name = datetime.datetime.now().strftime("sc_inject_%Y%m%d_%H%M%S.csv")
        self.f = open(name, "w", encoding="utf-8")
        self.f.write("t,mark,state,err,zero,rms_fw,pos_pk,neg_pk,cut_n,cut_d\n")
        self.fname = name
        self.sname = name.replace("sc_inject_", "sc_scope_")
        self.sf = open(self.sname, "w", encoding="utf-8")
        self.sf.write("scope,mark,t_us,d,confirm,cut\n")
        self.scopes = []
        self.mark = ""
        self.th = threading.Thread(target=self._run, daemon=True)
        self.th.start()

    def _run(self):
        try:
            for kind, v in frames_all(self.port, lambda: self.stop):
                if kind == "s":
                    res, pts = scope_analyze(v)
                    with self.lock:
                        k = len(self.scopes)
                        self.scopes.append((self.mark, res, pts))
                    for t, d, f in pts:
                        self.sf.write(f"{k},{self.mark},{t},{d},{f & 1},{(f >> 1) & 1}\n")
                    self.sf.flush()
                    continue
                u = [x & 0xFFFF for x in v]
                r = dict(t=time.time(), state=u[1], err=u[8], zero=u[7], rms=u[5],
                         pos=u[9], neg=u[10], cutn=u[11], cutd=v[12])
                with self.lock:
                    self.rows.append(r)
                self.f.write(f"{r['t']:.2f},{self.mark},{r['state']},{r['err']},{r['zero']},{r['rms']},"
                             f"{r['pos']},{r['neg']},{r['cutn']},{r['cutd']}\n")
                self.f.flush()
        except Exception as e:      # noqa: BLE001
            self.err = e

    def wait_frames(self, n, timeout=None):
        """Chờ n khung MỚI (bỏ khung đang dở), trả list."""
        timeout = timeout or (n * 0.5 + 2.5)
        with self.lock:
            k = len(self.rows)
        t0 = time.time()
        while time.time() - t0 < timeout:
            if self.err:
                raise SystemExit(f"Lỗi cổng COM: {self.err}")
            with self.lock:
                if len(self.rows) >= k + n:
                    return self.rows[k:k + n]
            time.sleep(0.05)
        raise SystemExit("Không nhận được khung CURR_DIAG: board chưa cấp nguồn / sai COM / FW không bật CURR_DIAG")

    def take_scopes(self, k0):
        with self.lock:
            return self.scopes[k0:], len(self.scopes)

    def close(self):
        self.stop = True
        self.th.join(1)
        self.f.close()
        self.sf.close()


def show(r, note=""):
    st = cd.STATE.get(r["state"], r["state"])
    print(f"  {st:7s} err={r['err']:#04x} mức0={r['zero']:3d} RMS={r['rms'] / 100:5.2f}A | "
          f"đỉnh +{r['pos']:3d} / -{r['neg']:3d} count | cắt={r['cutn']:5d} mẫu cắt={r['cutd']:+4d} {note}")


def load_gain():
    if not os.path.exists(GAIN_FILE):
        raise SystemExit("Chưa có sc_gain.json: chạy 'gain' trước")
    with open(GAIN_FILE, encoding="utf-8") as f:
        return json.load(f)


# ---------------------------------------------------------------- lệnh
def cmd_noise(gen, b, a):
    gen.off()
    rows = b.wait_frames(6)
    for r in rows:
        show(r)
    print(f"Nền: đỉnh + tới {max(r['pos'] for r in rows)}, - tới {max(r['neg'] for r in rows)} count")


def cmd_gain(gen, b, a):
    """Sin 50 Hz, tăng Vpp từng bước, mỗi bước bật 1.5 s rồi tắt 1 s (tránh quá tải RMS)."""
    gen.off()
    base = b.wait_frames(3)
    np0 = max(r["pos"] for r in base)
    nn0 = max(r["neg"] for r in base)
    print(f"Nền (output tắt): +{np0} / -{nn0} count")
    pts = []
    vpp = a.v0
    while vpp <= a.vmax + 1e-9:
        gen.sine(50, vpp)
        b.mark = f"gain_{vpp:.3f}"
        gen.on()
        rows = b.wait_frames(3)[1:]          # bỏ khung có lúc bật
        gen.off()
        b.mark = ""
        p = max(r["pos"] for r in rows)
        n = max(r["neg"] for r in rows)
        pts.append((vpp, p, n))
        print(f"  {vpp:6.3f} Vpp -> đỉnh +{p:3d} / -{n:3d} count   (state {cd.STATE.get(rows[-1]['state'])}, "
              f"err {rows[-1]['err']:#04x}, cắt {rows[-1]['cutn']})")
        if max(p, n) >= a.gmax:
            break
        b.wait_frames(2)                      # nghỉ cho bộ đếm quá tải giảm
        vpp *= a.step
    # hồi quy qua gốc trên các điểm vượt nền rõ (đỉnh > 3 lần nền)
    use = [x for x in pts if min(x[1], x[2]) > 3 * max(np0, nn0, 2)]
    if len(use) < 2:
        raise SystemExit("Tín hiệu KHÔNG vào ADC (hoặc quá nhỏ): kiểm tra dây, trở nối tiếp, GND chung, tăng --vmax")
    kp = sum(v * p for v, p, _ in use) / sum(v * v for v, _, _ in use)   # count / Vpp
    kn = sum(v * n for v, _, n in use) / sum(v * v for v, _, _ in use)
    res = dict(count_per_vpp_pos=kp, count_per_vpp_neg=kn, points=pts,
               date=datetime.datetime.now().isoformat(timespec="seconds"))
    with open(GAIN_FILE, "w", encoding="utf-8") as f:
        json.dump(res, f, indent=1)
    print(f"\nTín hiệu VÀO ADC. Hệ số: + {kp:.1f} count/Vpp, - {kn:.1f} count/Vpp (lệch {abs(kp - kn) / kp * 100:.0f}%)")
    print(f"=> đỉnh 1 V của máy phát ~ {2 * kp:.1f} / {2 * kn:.1f} count")
    for tgt in (220, 280, 300, 320):
        print(f"   đỉnh {tgt} count: sin {tgt / kp:5.2f} Vpp (dương) / {tgt / kn:5.2f} Vpp (âm); "
              f"mức xung {tgt / (2 * kp):5.2f} V / {tgt / (2 * kn):5.2f} V")
    print(f"Đã lưu {GAIN_FILE}")


def run_burst(gen, b, a, label, setup):
    """Bật tín hiệu a.time giây, in từng khung, báo cắt / đổi trạng thái / lỗi."""
    gen.off()
    r0 = b.wait_frames(2)[-1]
    show(r0, "(trước khi bơm)")
    if r0["state"] not in (1, 5):
        print("  !! board không ở XẢ (1) / NẠP (5): bảo vệ ngắn mạch có thể không chạy")
    if setup:
        setup()
    b.mark = label
    _, ks = b.take_scopes(0)
    if gen:
        gen.on()
    t0 = time.time()
    cut0, last = r0["cutn"], r0
    rows, scs = [], []
    try:
        while time.time() - t0 < a.time:
            r = b.wait_frames(1)[0]
            rows.append(r)
            new, ks = b.take_scopes(ks)
            for _, res, _ in new:
                scs.append(res)
                print("    " + scope_text(res))
            note = []
            dc = (r["cutn"] - last["cutn"]) & 0xFFFF
            if dc:
                note.append(f"*** CẮT {dc} lần, bán kỳ {'DƯƠNG' if r['cutd'] > 0 else 'ÂM'}")
            if r["state"] != last["state"]:
                note.append(f"trạng thái {cd.STATE.get(last['state'])} -> {cd.STATE.get(r['state'])}")
            if r["err"] != last["err"]:
                note.append(f"mã lỗi {last['err']:#04x} -> {r['err']:#04x}")
            show(r, "; ".join(note))
            last = r
    finally:
        if gen:
            gen.off()
        b.mark = ""
    after = b.wait_frames(2)
    for r in after:
        show(r, "(đã tắt máy phát)")
    new, ks = b.take_scopes(ks)
    for _, res, _ in new:
        scs.append(res)
        print("    " + scope_text(res))
    tot = (after[-1]["cutn"] - cut0) & 0xFFFF
    p = max(r["pos"] for r in rows) if rows else 0
    n = max(r["neg"] for r in rows) if rows else 0
    print(f"\nKết quả {label}: đỉnh đo +{p} / -{n} count, tổng {tot} lần cắt, "
          f"trạng thái cuối {cd.STATE.get(after[-1]['state'])}, mã lỗi {after[-1]['err']:#04x}")
    cuts = [s for s in scs if s["cut"]]
    if scs:
        print(f"Scope: {len(scs)} khung, {len(cuts)} khung có cắt "
              f"(DƯƠNG {sum(s['half'] == 'DƯƠNG' for s in cuts)}, ÂM {sum(s['half'] == 'ÂM' for s in cuts)})")
        d280 = [s["dt_280"] for s in cuts if s["dt_280"] is not None]
        if d280:
            print(f"  trễ từ mẫu đầu >=280 tới cắt: min {min(d280)} / max {max(d280)} µs (chưa tính thời gian tới mẫu đầu)")
    else:
        print("Scope: không có khung nào (tín hiệu chưa tới |d| >= 150 hoặc FW chưa có CURR_SCOPE)")
    return tot, p, n


def cmd_listen(gen, b, a):
    """Không bật máy phát: chỉ nghe khung 500 ms + scope (dùng cho bước 2/3 với tải thật)."""
    run_burst(None, b, a, "listen", None)


def cmd_pulse(gen, b, a):
    g = load_gain()
    pol = 1 if a.pol == "+" else -1
    k = g["count_per_vpp_pos"] if pol > 0 else g["count_per_vpp_neg"]
    vpk = a.peak / (2 * k)
    duty = a.width_ms / (1000.0 / a.freq) * 100
    print(f"Xung {'DƯƠNG' if pol > 0 else 'ÂM'} {a.width_ms} ms @ {a.freq} Hz (duty {duty:.2f}%), "
          f"mức {vpk:.3f} V -> đỉnh dự kiến {a.peak} count")
    run_burst(gen, b, a, f"pulse{a.pol}{a.peak}", lambda: gen.pulse(a.freq, duty, vpk, pol))


def cmd_sine(gen, b, a):
    g = load_gain()
    k = min(g["count_per_vpp_pos"], g["count_per_vpp_neg"])
    vpp = a.peak / k
    print(f"Sin 50 Hz {vpp:.3f} Vpp -> đỉnh dự kiến >= {a.peak} count ở cả 2 bán kỳ")
    run_burst(gen, b, a, f"sine{a.peak}", lambda: gen.sine(50, vpp))


def cmd_ramp(gen, b, a):
    """Tăng đỉnh xung từ --p0 tới --p1 bước --dp; mỗi mức bơm a.time giây; dừng ở lần cắt đầu tiên."""
    g = load_gain()
    pol = 1 if a.pol == "+" else -1
    k = g["count_per_vpp_pos"] if pol > 0 else g["count_per_vpp_neg"]
    duty = a.width_ms / (1000.0 / a.freq) * 100
    pk = a.p0
    while pk <= a.p1:
        vpk = pk / (2 * k)
        print(f"\n--- mức xung {vpk:.3f} V (dự kiến {pk} count)")
        tot, p, n = run_burst(gen, b, a, f"ramp{a.pol}{pk}", lambda: gen.pulse(a.freq, duty, vpk, pol))
        if tot:
            print(f"==> CẮT ở mức dự kiến {pk} count, đỉnh đo {p if pol > 0 else n} count")
            return
        pk += a.dp
    print("==> Không cắt trong dải đã quét")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port")
    sp = ap.add_subparsers(dest="cmd", required=True)
    sp.add_parser("noise")
    s = sp.add_parser("gain")
    s.add_argument("--v0", type=float, default=0.1, help="Vpp đầu")
    s.add_argument("--step", type=float, default=1.5, help="nhân Vpp mỗi bước")
    s.add_argument("--vmax", type=float, default=20.0)
    s.add_argument("--gmax", type=int, default=40, help="dừng khi đỉnh >= gmax count (tránh quá tải RMS)")
    for name in ("pulse", "ramp"):
        s = sp.add_parser(name)
        s.add_argument("--pol", choices=["+", "-"], default="+")
        s.add_argument("--freq", type=float, default=10.0, help="tần số lặp xung (Hz)")
        s.add_argument("--width-ms", type=float, default=1.0, help="độ rộng xung (ms)")
        s.add_argument("--time", type=float, default=3.0, help="giây bơm mỗi lần")
        if name == "pulse":
            s.add_argument("--peak", type=int, default=300, help="đỉnh mong muốn (count)")
        else:
            s.add_argument("--p0", type=int, default=200)
            s.add_argument("--p1", type=int, default=320)
            s.add_argument("--dp", type=int, default=10)
    s = sp.add_parser("sine")
    s.add_argument("--peak", type=int, default=300)
    s.add_argument("--time", type=float, default=4.0)
    s = sp.add_parser("listen")
    s.add_argument("--time", type=float, default=30.0)
    a = ap.parse_args()

    gen = Gen() if a.cmd != "listen" else None
    b = Board(a.port)
    try:
        {"noise": cmd_noise, "gain": cmd_gain, "pulse": cmd_pulse, "sine": cmd_sine, "ramp": cmd_ramp,
         "listen": cmd_listen}[a.cmd](gen, b, a)
    except KeyboardInterrupt:
        print("\nDừng")
    finally:
        if gen:
            gen.off()
        b.close()
        print(f"Máy phát: output TẮT. Log: {b.fname}, scope: {b.sname}")


if __name__ == "__main__":
    sys.exit(main())
