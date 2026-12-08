#!/usr/bin/env python3
"""Theo dõi bảo vệ quá tải theo từng cửa sổ RMS 20 ms (firmware build với #define UART_OVL).

    python ovl_watch.py COM3            # chạy tới khi Ctrl+C, in tóm tắt từng đợt tải lớn
    python ovl_watch.py COM3 -t 120     # chạy 120 s
    python ovl_watch.py COM3 -a         # in mọi khung (50 dòng/s)

Khung: 0xAA + 14 x int16 (little endian) + checksum (tổng 28 byte dữ liệu & 0xFF), 115200 8N1.
  [0] seq cửa sổ  [1] RMS (x0,01 A)  [2] state  [3] mã lỗi  [4] errCnt  [5] Vbat (x0,01 V)
  [6..13] overRMScnt bậc 0..7
Mặc định chỉ in khung có RMS >= 50 % ngưỡng 100 %, có bộ đếm > 0, hoặc đổi state.
Ghi toàn bộ vào ovl_YYYYmmdd_HHMMSS.csv. Cần pyserial.
"""
import sys
import time
import struct
import datetime
import argparse

BAUD = 115200
NCH = 14
FRAME = 2 + 2 * NCH
STATE = {0: "INIT", 1: "XA", 2: "XA_LOI", 3: "STOP", 4: "OFF", 5: "NAP", 6: "NAP_LOI",
         7: "TU_XA", 8: "STARTUP"}
# phải khớp firmware (r_cg_userdefine.h C750, r_cg_adc_user.c)
TH_DIS = 373            # OUTPUT_DIS_OVERLOAD2
TH_GRID = 450           # OUTPUT_GRID_OVERLOAD
RATIO = [320, 210, 155, 140, 130, 120, 110, 105]
CNTMAX = [2, 4, 15, 25, 40, 60, 80, 100]
WIN_MS = 20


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
                data = bytes(buf[1:1 + 2 * NCH])
                if (sum(data) & 0xFF) != buf[FRAME - 1]:
                    del buf[0]
                    continue
                del buf[:FRAME]
                yield struct.unpack("<" + "H" * NCH, data)


def th_of(state):
    return TH_GRID if state in (5, 6) else TH_DIS


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")   # console Windows cp1252
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("-t", type=float, default=0, help="số giây (0 = tới khi Ctrl+C)")
    ap.add_argument("-a", action="store_true", help="in mọi khung")
    a = ap.parse_args()

    name = datetime.datetime.now().strftime("ovl_%Y%m%d_%H%M%S.csv")
    print(f"ghi {name}. Ngưỡng 100 %: xả {TH_DIS / 100:.2f} A, lưới {TH_GRID / 100:.2f} A")
    print("  t(s)   state    RMS(A)   %100 | bộ đếm bậc (đếm/max) | ghi chú")
    seq0 = None
    lost = 0
    st_prev = None
    burst = None        # đợt RMS >= 100 %: [t bắt đầu, số cửa sổ, RMS max, tỉ lệ đếm max theo bậc]
    bursts = []
    with open(name, "w", encoding="utf-8") as f:
        f.write("t_s,seq,state,rms,pct,err,errcnt,vbat," + ",".join(f"c{r}" for r in RATIO) + "\n")
        try:
            for v in frames(a.port, a.t):
                seq, rms, st, err, ecnt, vb = v[:6]
                cnt = v[6:14]
                if seq0 is None:
                    seq0 = seq
                    seq_prev = seq
                else:
                    gap = (seq - seq_prev) & 0xFFFF
                    if gap > 1:
                        lost += gap - 1
                    seq_prev = seq
                t = ((seq - seq0) & 0xFFFF) * WIN_MS / 1000
                th = th_of(st)
                pct = rms * 100 / th
                f.write(f"{t:.2f},{seq},{st},{rms},{pct:.1f},{err},{ecnt},{vb}," + ",".join(map(str, cnt)) + "\n")

                note = []
                if st != st_prev and st_prev is not None:
                    note.append(f"{STATE.get(st_prev, st_prev)} -> {STATE.get(st, st)}")
                    if st in (2, 6) and err == 1:
                        note.append("*** CẮT QUÁ TẢI 0x01")
                if pct >= 100:
                    if burst is None:
                        burst = [t, 0, 0, [0.0] * 8]
                    burst[1] += 1
                    burst[2] = max(burst[2], rms)
                    for k in range(8):
                        burst[3][k] = max(burst[3][k], cnt[k] / CNTMAX[k])
                elif burst is not None:
                    bursts.append(burst)
                    worst = max(range(8), key=lambda k: burst[3][k])
                    note.append(f"hết đợt: {burst[1] * WIN_MS} ms, RMS max {burst[2] / 100:.2f} A "
                                f"({burst[2] * 100 / th:.0f} %), bậc sát cắt nhất {RATIO[worst]} % "
                                f"= {burst[3][worst] * 100:.0f} % đường tới ngưỡng cắt")
                    burst = None

                show = a.a or note or pct >= 50 or any(cnt)
                if show:
                    cs = " ".join(f"{RATIO[k]}:{cnt[k]}/{CNTMAX[k]}" for k in range(8) if cnt[k])
                    print(f"{t:7.2f} {STATE.get(st, st):8} {rms / 100:6.2f} {pct:5.0f}% | {cs:20} | {'; '.join(note)}")
                st_prev = st
                f.flush()
        except KeyboardInterrupt:
            pass
    print(f"\n{len(bursts)} đợt >= 100 %, mất {lost} khung")
    for b in bursts:
        worst = max(range(8), key=lambda k: b[3][k])
        print(f"  t={b[0]:7.2f}s  {b[1] * WIN_MS:5d} ms  RMS max {b[2] / 100:.2f} A  "
              f"sát cắt nhất: bậc {RATIO[worst]} % ({b[3][worst] * 100:.0f} %)")


if __name__ == "__main__":
    main()
