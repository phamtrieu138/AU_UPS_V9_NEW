#!/usr/bin/env python3
"""Tính nội trở tương đối của bình (R*) từ log khung 20 ms, mỗi lần motor cửa chạy bằng bình.

    python rint_calc.py logs/relay_20261208_154717.csv [file khác ...]
    python rint_calc.py logs/*.csv --csv ketqua.csv
    python rint_calc.py logs/x.csv --idle 0.2 --run 0.3 --k 10.9     (tải nhỏ, ví dụ bóng đèn 100 W)

Tùy chọn: --idle A (mặc định 0,5: dưới mức này là đứng yên), --run A (mặc định 1,5: tải đang chạy),
--k (mặc định 9,5 cho motor; tải trở PF 1 dùng khoảng 10,9 = 230 / 24 / 0,88).

Đọc được 2 loại log (tự nhận theo dòng tiêu đề):
  - relay_watch.py (firmware TEST_RELAY): pc_time,seq,rms,state,sub,bits,...,vbat,...
  - ovl_watch.py   (firmware UART_OVL):  t_s,seq,state,rms,...,vbat,...
Đơn vị trong log: rms x0,01 A (AC đầu ra), vbat x10 mV (cả bộ 24 V).

Một lần đo hợp lệ (xem Document/phan_tich_binh_yeu.md mục 3):
  - Đang chạy bằng bình: state XA (1) hoặc TU_XA (7); log relay_watch thì thêm điều kiện relay nhả.
  - Trước khi motor chạy: dòng < 0,5 A liên tục >= 1 s  -> Vtruoc = Vbat trung bình 1 s đó.
  - Motor chạy: dòng vượt 0,5 A (khung đầu có thể chưa đủ 1,5 A). Bỏ 0,5 s đầu (dòng khởi động), lấy 0,5–2 s tiếp theo,
    dòng phải ổn định (lệch chuẩn / trung bình < 10 %) và luôn > 1,5 A -> Vtai, Iac.
  - R* = (Vtruoc − Vtai) / (K × Iac), K = Idc / Iac giả định 9,5 (230 V × PF 0,87 / 24 V / hiệu suất 0,88).
    K chỉ làm R* ra đơn vị mΩ cho dễ đọc. So sánh giữa các lần đo trên cùng máy thì K triệt tiêu.
Cột "nghỉ (s)": thời gian dòng nhỏ trước lần chạy (ngắn = bình chưa hồi áp).
Cột "trên bình (s)": thời gian đã chạy bằng bình tính từ lúc bắt đầu phiên xả trong log.
"""
import csv
import statistics
import sys

WIN_S = 0.01995          # mỗi khung = 1 cửa sổ RMS 20 ms (133 x 150 us)
IDLE_RMS = 50            # < 0,5 A: coi là cửa đứng yên
RUN_RMS = 150            # > 1,5 A: motor chạy
PRE_N = 50               # 1 s trước khi chạy
SKIP_N = 25              # bỏ 0,5 s đầu
LOAD_N = 75              # lấy 1,5 s tiếp theo
K_DC_AC = 9.5


def load(fn):
    rows = []
    with open(fn, encoding="utf-8") as f:
        r = csv.reader(f)
        head = next(r)
        col = {n: i for i, n in enumerate(head)}
        has_bits = "bits" in col
        for x in r:
            if len(x) != len(head) or not x[col["seq"]].isdigit():
                rows.append(None)          # dòng lệnh / dòng lạ: ngắt chuỗi
                continue
            st = int(x[col["state"]])
            bits = int(x[col["bits"]]) if has_bits else 0
            on_batt = st in (1, 7) and not (bits & 1)
            rows.append((int(x[col["seq"]]), int(x[col["rms"]]), int(x[col["vbat"]]), on_batt))
    return rows


def analyse(fn):
    rows = load(fn)
    out = []
    n = len(rows)
    batt_start = None
    for k in range(n):
        r = rows[k]
        if r is None or not r[3]:
            batt_start = None
        elif batt_start is None:
            batt_start = k
        if k < PRE_N + 1 or k + SKIP_N + LOAD_N >= n:
            continue
        cur, prev = rows[k], rows[k - 1]
        if cur is None or prev is None or not cur[3]:
            continue
        # khung đầu có thể chỉ chứa một phần lần khởi động (0,5–1,5 A): bắt từ khi vượt 0,5 A,
        # điều kiện > 1,5 A xét ở cửa sổ đo
        if not (prev[1] < IDLE_RMS and cur[1] >= IDLE_RMS):
            continue
        pre = rows[k - PRE_N:k]
        if any(p is None or not p[3] or p[1] >= IDLE_RMS for p in pre):
            continue
        # khung liền nhau (không mất khung)
        if pre[-1][0] - pre[0][0] != PRE_N - 1:
            continue
        load_w = rows[k + SKIP_N:k + SKIP_N + LOAD_N]
        if any(p is None or not p[3] or p[1] < RUN_RMS for p in load_w):
            continue
        if load_w[-1][0] - load_w[0][0] != LOAD_N - 1:
            continue
        i_l = [p[1] for p in load_w]
        i_m = statistics.mean(i_l)
        if statistics.pstdev(i_l) / i_m > 0.10:
            continue
        v_pre = statistics.mean(p[2] for p in pre)
        v_load = statistics.mean(p[2] for p in load_w)
        # thời gian nghỉ trước đó
        j = k - 1
        while j > 0 and rows[j] is not None and rows[j][3] and rows[j][1] < IDLE_RMS:
            j -= 1
        rest_s = (k - 1 - j) * WIN_S
        on_s = (k - batt_start) * WIN_S if batt_start is not None else float("nan")
        dv = (v_pre - v_load) * 10.0                       # mV
        iac = i_m / 100.0                                  # A
        r_m = dv / (K_DC_AC * iac)                         # mOhm
        out.append(dict(file=fn, seq=cur[0], on_s=on_s, rest_s=rest_s, v_pre=v_pre / 100.0,
                        v_load=v_load / 100.0, iac=iac, dv=dv, r=r_m))
    return out


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8")     # console Windows (cp1252)
    except Exception:
        pass
    global IDLE_RMS, RUN_RMS, K_DC_AC
    args = [a for a in sys.argv[1:]]
    for opt in ("--idle", "--run", "--k"):
        if opt in args:
            p = args.index(opt)
            val = float(args[p + 1])
            del args[p:p + 2]
            if opt == "--idle":
                IDLE_RMS = round(val * 100)
            elif opt == "--run":
                RUN_RMS = round(val * 100)
            else:
                K_DC_AC = val
    out_csv = None
    if "--csv" in args:
        p = args.index("--csv")
        out_csv = args[p + 1]
        del args[p:p + 2]
    if not args:
        print(__doc__)
        return
    res = []
    for fn in args:
        res += analyse(fn)
    print("%-40s %7s %9s %8s %7s %7s %6s %6s %7s" % ("file", "seq", "trên bình", "nghỉ", "Vtruoc", "Vtai",
                                                     "Iac", "dV mV", "R* mΩ"))
    for d in res:
        print("%-40s %7d %8.0fs %7.0fs %7.2f %7.2f %6.2f %6.0f %7.1f" % (
            d["file"][-40:], d["seq"], d["on_s"], d["rest_s"], d["v_pre"], d["v_load"], d["iac"], d["dv"], d["r"]))
    if len(res) >= 2:
        rs = [d["r"] for d in res]
        med = statistics.median(rs)
        print("\n%d lần đo: trung vị R* %.1f mΩ, min %.1f, max %.1f, lệch chuẩn %.1f%%" % (
            len(rs), med, min(rs), max(rs), 100 * statistics.pstdev(rs) / statistics.mean(rs)))
    elif not res:
        print("(không có lần motor chạy bằng bình nào hợp lệ)")
    if out_csv:
        with open(out_csv, "w", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, fieldnames=list(res[0].keys()) if res else ["file"])
            w.writeheader()
            w.writerows(res)


if __name__ == "__main__":
    main()
