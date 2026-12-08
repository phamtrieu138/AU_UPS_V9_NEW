#!/usr/bin/env python3
"""Giám sát test lặp DIS (firmware bật TEST_DIS_CYCLE + CURR_DIAG).

    python dis_cycle_test.py COM3 -t 3600

Firmware: bấm nút vào xả -> tự lặp: chạy đủ quy trình xả (relay -> PP -> kiểm PP -> PWM), PWM 5 s, tắt đầu ra,
chạy lại; dừng khi đủ TEST_DIS_CYCLE lần hoặc vào SYS_DIS_ERR.
Script in mỗi chu kỳ (số lần cắt ngắn mạch + bán kỳ, đỉnh, RMS), dừng ngay khi vào DIS_ERR (detect nhầm).
Khung CURR_DIAG: kênh 1 state, 4 = chu kỳ (b15 = đang chạy), 5 RMS, 8 errCode, 9/10 đỉnh dương/âm,
11 số lần cắt (cộng dồn), 12 mẫu làm cắt (dấu = bán kỳ), 13 cờ.
"""
import sys
import argparse
import datetime

import curr_diag as cd

ERR = {1: "quá tải", 3: "ắc quy yếu", 4: "NGẮN MẠCH", 5: "lỗi PP", 6: "xả quá giờ", 7: "nạp nhầm FW"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("-t", type=float, default=3600)
    ap.add_argument("-n", type=int, default=300, help="so chu ky can chay (<= TEST_DIS_CYCLE)")
    a = ap.parse_args()
    name = datetime.datetime.now().strftime("dis_cycle_%Y%m%d_%H%M%S.csv")
    cyc_prev = None
    cut_prev = None
    cur = {"cuts": [], "pos": 0, "neg": 0, "rms": 0, "pwm": False}
    tot_cuts = {"DƯƠNG": 0, "ÂM": 0}
    cyc_with_cut = 0
    started = False
    booted = False
    rc = 1
    with open(name, "w", encoding="utf-8") as f:
        f.write("cycle,state,flags,err,rms,pos_pk,neg_pk,cut_n,cut_d\n")
        print("Chờ board khởi động lại rồi bấm nút vào xả (test tự chạy khi vào SYS_DIS)...", flush=True)
        try:
            for v in cd.frames(a.port, a.t):
                u = [x & 0xFFFF for x in v]
                st, rms, err, fl = u[1], u[5], u[8], u[13]
                cyc, on = u[4] & 0x7FFF, u[4] >> 15
                pos, neg, cutn, cutd = u[9], u[10], u[11], v[12]
                f.write(f"{cyc},{st},{fl},{err},{rms},{pos},{neg},{cutn},{cutd}\n")
                f.flush()
                if st == 8:
                    booted = True       # chi bat dau dem sau khi board khoi dong lai (bo dem chu ky FW ve 0)
                if booted and st == 1:
                    started = True
                if not started:
                    continue
                if cut_prev is None:
                    cut_prev = cutn
                if cutn != cut_prev:
                    half = "DƯƠNG" if cutd > 0 else "ÂM"
                    n = (cutn - cut_prev) & 0xFFFF
                    cur["cuts"].append(f"{n}x {half} ({cutd:+d})")
                    tot_cuts[half] += n
                    cut_prev = cutn
                cur["pos"] = max(cur["pos"], pos)
                cur["neg"] = max(cur["neg"], neg)
                cur["rms"] = max(cur["rms"], rms)
                cur["pwm"] |= bool(fl & 4)
                if cyc_prev is None:
                    cyc_prev = cyc
                if cyc != cyc_prev:
                    if cur["cuts"]:
                        cyc_with_cut += 1
                    print(f"chu kỳ {cyc:3d} xong | PWM {'có' if cur['pwm'] else 'KHÔNG'} | RMS max {cur['rms']:4d} |"
                          f" đỉnh +{cur['pos']:3d} / -{cur['neg']:3d} | cắt: {', '.join(cur['cuts']) or '-'}"
                          f"{'  (retry OK)' if cur['cuts'] else ''}", flush=True)
                    if cyc % (10 if a.n <= 100 else 25) == 0:
                        print(f"TIẾN ĐỘ {cyc}/{a.n}: chu kỳ có cắt {cyc_with_cut}, cắt DƯƠNG {tot_cuts['DƯƠNG']},"
                              f" ÂM {tot_cuts['ÂM']}, chưa lỗi", flush=True)
                    cur = {"cuts": [], "pos": 0, "neg": 0, "rms": 0, "pwm": False}
                    cyc_prev = cyc
                if st == 2:
                    print(f"*** LỖI: vào DIS_ERR errCode 0x{err:02X} ({ERR.get(err, '?')}) ở chu kỳ {cyc + 1}."
                          f" Cắt trong chu kỳ này: {', '.join(cur['cuts']) or '-'}; đỉnh +{cur['pos']} / -{cur['neg']}."
                          f" DỪNG TEST", flush=True)
                    rc = 2
                    break
                if st in (3, 4):
                    print(f"*** DỪNG: máy về {cd.STATE.get(st)} (bấm nút / tắt) ở chu kỳ {cyc}", flush=True)
                    rc = 3
                    break
                if cyc >= a.n:
                    print(f"XONG {a.n} chu kỳ: không vào DIS_ERR. Chu kỳ có cắt + retry: {cyc_with_cut},"
                          f" cắt DƯƠNG {tot_cuts['DƯƠNG']}, ÂM {tot_cuts['ÂM']}", flush=True)
                    rc = 0
                    break
        except KeyboardInterrupt:
            pass
    print(f"Đã lưu {name}", flush=True)
    return rc


if __name__ == "__main__":
    sys.exit(main())
