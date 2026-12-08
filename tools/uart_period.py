#!/usr/bin/env python3
"""Đo chu kỳ vòng main qua khung UART bình thường (firmware tắt CURR_DIAG).

    python uart_period.py COM3 -t 120

Khung: 0xAA + 14 x int16 + checksum = 30 byte, gửi mỗi UART_PERIOD_MS = 500 vòng main.
Vòng main đúng 1 ms -> khung cách nhau đúng 0,500 s. Tính theo từng trạng thái (kênh 12),
dùng (t cuối - t đầu) / (số khung - 1) của mỗi đoạn liên tục cùng trạng thái để bỏ jitter USB.
"""
import sys
import time
import struct
import argparse
import serial

NCH = 14
FRAME = 2 + 2 * NCH
LOOPS_PER_FRAME = 500
STATE = {0: "INIT", 1: "XA", 2: "XA_LOI", 3: "STOP", 4: "OFF", 5: "NAP", 6: "NAP_LOI", 7: "TU_XA", 8: "STARTUP"}


def frames(port, seconds):
    buf = bytearray()
    t_end = time.time() + seconds
    with serial.Serial(port, 115200, timeout=0.02) as s:
        while time.time() < t_end:
            chunk = s.read(64)
            now = time.perf_counter()
            buf += chunk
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
                    del buf[0]
                    continue
                del buf[:FRAME]
                yield now, struct.unpack("<" + "h" * NCH, data)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("-t", type=float, default=120)
    a = ap.parse_args()
    seg = []            # [state, t_first, t_last, n]
    last = None
    print("t(s)   state   RMS   Vbat   khoảng cách khung (s)")
    t0 = None
    for t, v in frames(a.port, a.t):
        st = v[12]
        if t0 is None:
            t0 = t
        dt = t - last if last is not None else 0
        last = t
        print(f"{t - t0:6.1f} {STATE.get(st, st):7s} {v[3]:5d} {v[1]:5d}   {dt:.3f}")
        if seg and seg[-1][0] == st:
            seg[-1][2] = t
            seg[-1][3] += 1
        else:
            seg.append([st, t, t, 1])
    print("\nTrạng thái | số khung | chu kỳ khung (s) | vòng main (ms)")
    for st, ta, tb, n in seg:
        if n >= 5:
            per = (tb - ta) / (n - 1)
            print(f"{STATE.get(st, st):10s} | {n:8d} | {per:16.4f} | {per / LOOPS_PER_FRAME * 1000:8.3f}")


if __name__ == "__main__":
    sys.exit(main())
