#!/usr/bin/env python3
"""Hiệu chuẩn đo dòng UPS bằng đồng hồ công suất HIOKI PW3335 (RS-232).

    python curr_calib.py COM3 COM6            # UPS (CURR_DIAG) + PW3335, Ctrl+C để dừng và in kết quả
    python curr_calib.py COM3 COM6 -t 300

Mỗi khung UPS (~0,8 s) đọc PW3335 một lần (:MEAS? U,I,P,S,PF,FREQU,IPK), ghi CSV.
Hệ số: A trên mỗi count ADC = I_PW / sigma (sigma = RMS ADC sau khi bỏ trung bình, khung chẩn đoán kênh 3).
FW hiện tại: RMS_FW (x100 A) = floor(sqrt(MS)) x 11,5  ->  0,115 A/count.
"""
import sys
import time
import datetime
import argparse
import serial

import curr_diag as cd

PW_BAUD = 38400
PW_CMD = b":MEASure? U,I,P,S,PF,FREQU,IPK\r\n"
FW_GAIN = 0.115          # A / count trong FW hiện tại (115/10 x 0,01 A)


def pw_read(s):
    s.reset_input_buffer()
    s.write(PW_CMD)
    line = s.readline().decode(errors="replace").strip()
    out = {}
    for part in line.split(";"):
        k, _, v = part.strip().partition(" ")
        try:
            out[k] = float(v)
        except ValueError:
            pass
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("ups")
    ap.add_argument("pw")
    ap.add_argument("-t", type=float, default=0)
    a = ap.parse_args()

    name = datetime.datetime.now().strftime("curr_calib_%Y%m%d_%H%M%S.csv")
    rows = []
    pw = serial.Serial(a.pw, PW_BAUD, timeout=0.5)
    print(pw_read(pw) and "PW3335 OK")
    print("state   cờ   |  U_PW    I_PW   IPK_PW   P_PW   PF   |  sigma  RMS_FW  FW(A) | A/count  sai số FW")
    with open(name, "w", encoding="utf-8") as f:
        f.write("time,state,flags,u_pw,i_pw,ipk_pw,p_pw,s_pw,pf_pw,freq,sigma,rms_fw,zero_fw,gain_a_per_count,err_fw_pct\n")
        try:
            for v in cd.frames(a.ups, a.t):
                v = [x & 0xFFFF for x in v]
                st, sig16, rmsfw, z16, fl = v[1], v[3], v[5], v[6], v[13]
                z16 = z16 - 65536 if z16 >= 32768 else z16
                sig = sig16 / 16
                m = pw_read(pw)
                u, i, ipk = m.get("U", 0), m.get("I", 0), m.get("IPK", 0)
                p, sva, pf, fr = m.get("P", 0), m.get("S", 0), m.get("PF", 0), m.get("FREQU", 0)
                fw_a = rmsfw / 100
                gain = i / sig if sig > 0.5 else 0
                err = (fw_a - i) / i * 100 if i > 0.05 else 0
                rows.append((st, fl, u, i, sig, rmsfw, gain, err))
                f.write(f"{time.time():.1f},{st},{fl},{u},{i},{ipk},{p},{sva},{pf},{fr},{sig:.3f},{rmsfw},{z16/16:.3f},"
                        f"{gain:.5f},{err:.2f}\n")
                f.flush()
                print(f"{cd.STATE.get(st, st):7s} {cd.flags(fl)} | {u:6.1f} {i:7.3f} {ipk:7.3f} {p:7.1f} {pf:5.2f} |"
                      f" {sig:6.2f} {rmsfw:6d} {fw_a:6.2f} | {gain:7.4f}  {err:+6.1f}%")
        except KeyboardInterrupt:
            pass
    pw.close()

    print(f"\nĐã lưu {name} ({len(rows)} khung)")
    pts = [(r[3], r[4]) for r in rows if r[3] > 0.1 and r[4] > 2]
    if len(pts) >= 3:
        k = sum(i * s for i, s in pts) / sum(s * s for i, s in pts)     # bình phương tối thiểu qua gốc: I = k x sigma
        print(f"Hệ số đo được: {k:.5f} A/count (FW đang dùng {FW_GAIN}) -> 115/10 nên là {k * 1000:.1f}/10"
              f" (lệch {(FW_GAIN / k - 1) * 100:+.1f} %)")
        bins = {}
        for r in rows:
            if r[3] > 0.1:
                bins.setdefault(round(r[3], 1), []).append(r)
        print("I_PW (A) | khung | A/count tb | sai số FW tb")
        for b in sorted(bins):
            g = bins[b]
            print(f"{b:7.1f}  | {len(g):5d} | {sum(x[6] for x in g)/len(g):9.5f}  | {sum(x[7] for x in g)/len(g):+6.1f}%")
    else:
        print("Chưa đủ điểm có tải (I > 0,1 A) để tính hệ số.")


if __name__ == "__main__":
    sys.exit(main())
