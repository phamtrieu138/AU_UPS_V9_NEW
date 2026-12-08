#!/usr/bin/env python3
"""Theo dõi đỉnh dòng bán kỳ DƯƠNG / ÂM và lần cắt ngắn mạch (firmware bật CURR_DIAG).

    python curr_peak.py COM3 -t 600

Mỗi khung 500 ms: đỉnh dương / âm (count quanh currZero, 1 count ~ 0,111 A), số lần cắt ngắn mạch,
mẫu làm cắt (dấu = bán kỳ). Báo ngay khi đỉnh một bán kỳ chạm ngưỡng ngắn mạch thấp nhất (220)
hoặc mức 0 (280), và khi bảo vệ cắt.
Giới hạn thiết kế với R26 4,7k + LM358: ~ +287 (khi nóng) / -323 count.
"""
import sys
import argparse
import datetime

import curr_diag as cd

A_PER_COUNT = 0.11075
TH_LOW = 220            # ngưỡng ngắn mạch thấp nhất (mức 4 khi xả)
TH_L0 = 280             # mức 0


def side(v):
    if v >= TH_L0:
        return "≥ mức 0"
    if v >= TH_LOW:
        return "≥ ngưỡng"
    return ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("-t", type=float, default=600)
    a = ap.parse_args()
    name = datetime.datetime.now().strftime("curr_peak_%Y%m%d_%H%M%S.csv")
    cut_prev = None
    pmax = nmax = 0
    cuts = {"DƯƠNG": 0, "ÂM": 0}
    print("state   cờ   | mức 0 | RMS_FW |  đỉnh DƯƠNG        |  đỉnh ÂM          | ghi chú")
    with open(name, "w", encoding="utf-8") as f:
        f.write("state,flags,zero,rms_fw,pos_pk,neg_pk,cut_n,cut_d,err\n")
        try:
            for v in cd.frames(a.port, a.t):
                u = [x & 0xFFFF for x in v]
                st, rms, zint, fl = u[1], u[5], u[7], u[13]
                pos, neg, cutn = u[9], u[10], u[11]
                cutd = v[12]
                pmax, nmax = max(pmax, pos), max(nmax, neg)
                note = []
                if side(pos):
                    note.append(f"DƯƠNG {side(pos)}")
                if side(neg):
                    note.append(f"ÂM {side(neg)}")
                if cut_prev is not None and cutn != cut_prev:
                    half = "DƯƠNG" if cutd > 0 else "ÂM"
                    cuts[half] += (cutn - cut_prev) & 0xFFFF
                    note.append(f"*** CẮT NGẮN MẠCH ở bán kỳ {half} (mẫu {cutd:+d} count ~ {cutd * A_PER_COUNT:+.1f} A)")
                cut_prev = cutn
                f.write(f"{st},{fl},{zint},{rms},{pos},{neg},{cutn},{cutd},{v[0]}\n")
                f.flush()
                print(f"{cd.STATE.get(st, st):7s} {cd.flags(fl)} | {zint:5d} | {rms:6d} |"
                      f" {pos:4d} ({pos * A_PER_COUNT:5.1f} A)  | {neg:4d} ({neg * A_PER_COUNT:5.1f} A)  | {'; '.join(note)}")
        except KeyboardInterrupt:
            pass
    print(f"\nĐã lưu {name}")
    print(f"Đỉnh lớn nhất: DƯƠNG {pmax} count ({pmax * A_PER_COUNT:.1f} A), ÂM {nmax} count ({nmax * A_PER_COUNT:.1f} A)")
    print(f"Số lần cắt ngắn mạch: bán kỳ DƯƠNG {cuts['DƯƠNG']}, bán kỳ ÂM {cuts['ÂM']}")


if __name__ == "__main__":
    sys.exit(main())
