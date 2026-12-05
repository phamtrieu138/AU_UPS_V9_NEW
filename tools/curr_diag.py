#!/usr/bin/env python3
"""Đọc khung chẩn đoán kênh dòng (firmware build với #define CURR_DIAG).

    python curr_diag.py COM5              # in từng khung 500 ms, lưu CSV, Ctrl+C để dừng và in tóm tắt
    python curr_diag.py COM5 -t 120       # chạy 120 s rồi tự dừng

Khung: 0xAA + 16 x int16 (little endian) + checksum (tổng 32 byte dữ liệu & 0xFF), 115200 8N1.
Đơn vị: 1 count ADC = 5 V / 1024 = 4,88 mV. Các giá trị "x16" được chia 16 khi in.
Cần pyserial (pip install pyserial).
"""
import sys
import time
import struct
import datetime
import argparse

BAUD = 115200
NCH = 16
FRAME = 2 + 2 * NCH
STATE = {0: "INIT", 1: "XA", 2: "XA_LOI", 3: "STOP", 4: "OFF", 5: "NAP", 6: "NAP_LOI",
         7: "TU_XA", 8: "STARTUP"}
MV = 5000.0 / 1024


def frames(port, seconds):
    import serial
    buf = bytearray()
    t_end = time.time() + seconds if seconds else None
    with serial.Serial(port, BAUD, timeout=0.1) as s:
        while t_end is None or time.time() < t_end:
            buf += s.read(256)
            while len(buf) >= FRAME:
                i = buf.find(0xAA)
                if i < 0:
                    buf.clear()
                    break
                if i:
                    del buf[:i]
                    continue
                if len(buf) < FRAME:
                    break
                data = bytes(buf[1:1 + 2 * NCH])
                if (sum(data) & 0xFF) != buf[FRAME - 1]:
                    del buf[0]          # sai checksum: dò lại byte đầu khung
                    continue
                del buf[:FRAME]
                v = struct.unpack("<" + "h" * NCH, data)
                yield v


def flags(f):
    return "".join(c if f & b else "-" for c, b in (("R", 1), ("P", 2), ("W", 4), ("S", 8)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("-t", type=float, default=0, help="số giây chạy (0 = tới khi Ctrl+C)")
    a = ap.parse_args()

    name = datetime.datetime.now().strftime("curr_diag_%Y%m%d_%H%M%S.csv")
    rows = []
    print("offset đo = trung bình thực (raw - CURR_ZERO_ADC); mức 0 FW = currZero tự bám dùng chung ngắn mạch/RMS/log")
    print("state   cờ   | off đo  σ   mức0 FW (nguyên) RMS_FW | vòng main: chu kỳ  xử lý tb  max (ms) | ISR ADC tb  max (µs) tải%")
    with open(name, "w", encoding="utf-8") as f:
        f.write("time,fw,state,flags,off,sigma,zero_fw,rms_fw,zero_int,win,loops,ticks,loop_ms,work_avg_ms,work_max_ms,"
                "isr_avg_us,isr_max_us,isr_load_pct\n")
        try:
            for v in frames(a.port, a.t):
                v = [x & 0xFFFF for x in v]
                fw, st, off16, sig16, _, rmsfw, z16, zint, win, loops, ticks, wavg10, wmax, fl, iavg, imax = v
                off16 = off16 - 65536 if off16 >= 32768 else off16
                z16 = z16 - 65536 if z16 >= 32768 else z16
                off, sig, rms = off16 / 16, sig16 / 16, z16 / 16
                loop_ms = ticks / loops * 0.05 if loops else 0
                wavg = wavg10 / 10 * 0.05
                wmx = wmax * 0.05
                ia, im = iavg / 16, imax / 16
                load = iavg / 800 * 100
                rows.append((st, fl, off, sig, rms, rmsfw, loop_ms, wavg, wmx, ia, im, load))
                f.write(f"{time.time():.1f},{fw},{st},{fl},{off:.3f},{sig:.3f},{rms:.3f},{rmsfw},{zint},{win},{loops},{ticks},"
                        f"{loop_ms:.3f},{wavg:.3f},{wmx:.2f},{ia:.2f},{im:.2f},{load:.1f}\n")
                f.flush()
                print(f"{STATE.get(st, st):7s} {flags(fl)} | {off:+5.2f} {sig:5.2f}  {rms:+5.2f} ({zint:4d})  {rmsfw:5d} |"
                      f"          {loop_ms:5.2f}    {wavg:5.2f}  {wmx:5.2f}     |   {ia:5.1f} {im:5.1f}   {load:4.1f}")
        except KeyboardInterrupt:
            pass

    print(f"\nĐã lưu {name} ({len(rows)} khung)")
    groups = {}
    for r in rows:
        groups.setdefault((r[0], r[1] & 7), []).append(r)
    if groups:
        print("\nTheo trạng thái (cờ R=relay P=push-pull W=PWM):")
        print("state   cờ  | khung | off đo  σ   mức0 FW RMS_FW | vòng ms  xử lý ms  max ms | ISR tb µs  max µs  tải%")
        for (st, fl), g in sorted(groups.items()):
            n = len(g)
            av = lambda i: sum(x[i] for x in g) / n
            mx = lambda i: max(x[i] for x in g)
            print(f"{STATE.get(st, st):7s} {flags(fl)[:3]} | {n:5d} | {av(2):+6.2f} {av(3):5.2f} {av(4):+6.2f} {av(5):6.1f} |"
                  f"  {av(6):5.2f}   {av(7):5.2f}   {mx(8):5.2f} |   {av(9):5.1f}   {mx(10):5.1f}  {av(11):4.1f}")


if __name__ == "__main__":
    sys.exit(main())
