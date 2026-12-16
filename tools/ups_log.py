#!/usr/bin/env python3
"""Đọc, xóa và phân tích log lỗi data flash của UPS V9.

Dùng giao diện: chạy UPS_Log.bat (hoặc python ups_log_gui.py).
Dòng lệnh:
    python ups_log.py COM5            # đọc log, lưu file .bin, in báo cáo
    python ups_log.py log.bin         # phân tích file đã lưu
    python ups_log.py COM5 --clear    # xóa toàn bộ log (hỏi xác nhận)
    python ups_log.py COM5 --tool0    # đọc qua chân TOOL0: chỉ nối RX + GND, rồi bật / reset máy (chờ 60 s)
    python ups_log.py --erase-e2      # xóa log bằng E2 Lite (cắm vào header nạp, E2 Lite cấp 3,3V)

Cần pyserial (pip install pyserial). Định dạng: Document/ke_hoach_log_flash.md, src/r_log.c.
"""
import sys
import time
import datetime

BAUD = 115200
CMD_DUMP = bytes([0xAA, 0xBB, 0xCC, 0xDD, 0xF1])
CMD_CLEAR = bytes([0xAA, 0xBB, 0xCC, 0xDD, 0xF2, 0x5A])

STATE = {0: "khởi tạo", 1: "xả", 2: "xả lỗi", 3: "STOP", 4: "tắt", 5: "nạp", 6: "nạp lỗi",
         7: "tự xả", 8: "khởi động"}
DIS_ST = {0: "chờ", 1: "relay", 2: "bật PP", 3: "kiểm tra PP", 4: "PWM", 5: "kiểm tra lưới"}
SHORT_RES = {1: "tự phục hồi sau retry", 2: "chốt lỗi 0x04", 3: "chốt lần 3 → khóa STOP",
             4: "đang nạp → NẠP LỖI", 5: "đang tự xả → về nạp", 6: "kết thúc khi rời chế độ xả"}
AD_REASON = {1: "hết giờ tự xả", 2: "tải nhỏ + áp thấp (kết thúc bình thường)", 3: "Vbat < 23,0V",
             4: "quá tải", 5: "ngắn mạch", 6: "lỗi PP"}
ERR_NAME = {1: "quá tải 0x01", 3: "ắc quy yếu 0x03", 4: "ngắn mạch 0x04", 5: "lỗi PP 0x05", 6: "xả quá giờ 0x06", 7: "nạp nhầm FW cho phần cứng (offset dòng) 0x07"}
FAULT = {1: "Quá tải (0x01)", 3: "Ắc quy yếu (0x03)", 6: "Xả quá giờ (0x06)", 7: "Nạp nhầm FW cho phần cứng (0x07)", 0x81: "Quá tải khi có lưới"}
MIL = ["relay", "bật PP", "HV đạt", "bật PWM", "chạy ổn 1s", "ngắn mạch đầu tiên"]
PP_MS = [5, 10, 20, 50, 100, 150]
SHORT_ADC_MIN = 220
HV_OK = 250
LOST_VBAT = 1500        # Vbat < 15V khi gần như không có dòng → không có bình (bình 2x12V hỏng cũng không xuống mức này)
LOST_RMS = 50           # 0,50A
LOST_HV = 100           # HV còn >= 100V (tụ giữ) → không phải PP chập (PP chập thì HV về ~0)
VB_PWM_OK = 21.0        # Vbat 150 ms sau khi bật PP còn >= 21V → nguồn bình còn tốt
K_DC_AC = 9.5           # dòng DC bình / dòng AC ra khi motor chạy (giả định, Document/phan_tich_binh_yeu.md mục 3)
BATT_WEAK_AS = 568      # A·s AC: ngưỡng báo AQ yếu (C750), r_cg_userdefine.h
BRES = {1: "BỊ CẮT 0x03 SỚM → AQ YẾU",
        2: "bị cắt 0x03 nhưng không kết luận (đã xả đủ / bình chưa đầy / dòng lớn / C750 = 0)",
        3: "ĐẠT (xả ≥ ngưỡng, có motor, không bị cắt)"}

# nhóm chẩn đoán (tóm tắt ở đầu báo cáo)
CAT = {
    "CAU_H": "Nghi MOSFET cầu H chập / dẫn xuyên",
    "CAT_CHAM": "Bảo vệ ngắn mạch cắt chậm",
    "NM_THAT": "Ngắn mạch thật (chốt lỗi)",
    "NM_GIA": "Ngắn mạch giả / quá dòng thoáng qua (đã tự phục hồi)",
    "PP": "Nghi push-pull (PP) hỏng / yếu",
    "AQ": "Ắc quy yếu / mất ắc quy",
    "NGUON": "Mất nguồn / reset bất thường",
    "FW": "Firmware treo (WDT)",
    "TAI": "Quá tải",
}
CAT_ORDER = ["CAU_H", "CAT_CHAM", "PP", "NM_THAT", "NGUON", "FW", "AQ", "TAI", "NM_GIA"]
SEVERE = {"CAU_H", "CAT_CHAM", "PP", "FW"}


def crc16(b):
    c = 0xFFFF
    for x in b:
        c ^= x << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c


def u16(b, o):
    return b[o] | (b[o + 1] << 8)


def s8(x):
    return x - 256 if x > 127 else x


def vb(code):
    return "--" if code == 0xFF else "%.2fV" % (18 + code * 0.05)


def v10(v):
    return "%.2fV" % (v / 100)


def hv_adc(adc):
    return "%dV" % round(adc * 0.573)


def none16(v, fmt):
    return "--" if v == 0xFFFF else fmt(v)


def st_name(b):
    st, sub = b >> 4, b & 0x0F
    s = STATE.get(st, str(st))
    if st in (1, 2):
        s += " / " + DIS_ST.get(sub, str(sub))
    elif st in (5, 6):
        s += " / giai đoạn %d" % sub
    elif st == 7:
        s += " / bước %d" % sub
    return s


def minutes(b, o=3):
    m = b[o] | (b[o + 1] << 8) | (b[o + 2] << 16)
    return "%d ngày %02d:%02d" % (m // 1440, (m % 1440) // 60, m % 60)


# ============================================================================ bộ đếm
def find_counter(img, ln):
    """Bản bộ đếm hợp lệ có seq mới nhất, bản dài ln byte (64: FW có báo AQ yếu, 32: FW trước)."""
    best = None
    for i in range(1024 // ln):
        r = img[3072 + i * ln: 3072 + i * ln + ln]
        if r[0] != 0xC5 or crc16(r[:ln - 2]) != u16(r, ln - 2):
            continue
        sq = u16(r, 1)
        if best is None or (((sq - best[0]) & 0xFFFF) < 0x8000 and sq != best[0]):
            best = (sq, r)
    return best


def warn_txt(f):
    s = []
    if f & 1:
        s.append("AQ YẾU")
    if f & 2:
        s.append("INVERTER HỎNG")
    return ", ".join(s) if s else "không"


def decode_counters(img):
    best = find_counter(img, 64)
    if best is None:
        best = find_counter(img, 32)
    if best is None:
        return None, ["Chưa có bản ghi bộ đếm (máy chưa gặp sự kiện nào kể từ khi xóa log)."]
    r = best[1]
    c = dict(run=r[3] | r[4] << 8 | r[5] << 16, dis=r[6] | r[7] << 8 | r[8] << 16, pp=u16(r, 9),
             srec=u16(r, 11), schg=r[13], latch=r[14], stop=r[15], bridge=u16(r, 16), rej=u16(r, 18),
             ppf=r[20], ov=r[21], uv=r[22], to=r[23], ovg=r[24], wdt=r[25], lvd=r[26], roth=r[27],
             dead=r[28], peak=r[29] * 2)
    lines = [
        "Giờ chạy: %.1f h    Giờ xả: %.1f h    Số lần bật PP: %d" % (c["run"] / 60, c["dis"] / 60, c["pp"]),
        "Ngắn mạch: tự phục hồi %d, khi nạp %d, chốt lỗi 0x04 %d, khóa STOP %d" % (c["srec"], c["schg"], c["latch"], c["stop"]),
        "Tổng số xung ngắn mạch cầu H đã chịu: %d    Mẫu xác nhận bị loại (nhiễu / nạp tụ): %d" % (c["bridge"], c["rej"]),
        "Lỗi PP %d, quá tải %d, ắc quy yếu %d, xả quá giờ %d, quá tải khi có lưới %d" % (c["ppf"], c["ov"], c["uv"], c["to"], c["ovg"]),
        "Reset: WDT %d, LVD %d, khác %d    Phiên xả chết đột ngột: %d" % (c["wdt"], c["lvd"], c["roth"], c["dead"]),
        "Đỉnh dòng lớn nhất từng gặp: ADC %d%s" % (c["peak"], " (bão hòa)" if c["peak"] >= 508 else ""),
    ]
    if len(r) >= 64:                   # báo AQ yếu / inverter hỏng (Document/phan_tich_binh_yeu.md mục 12)
        c["flag"] = r[30]
        lines.append("Cờ báo khách: %s" % warn_txt(c["flag"]))
    return c, lines


# ============================================================================ sự kiện
# mất ắc quy: Vbat tụt mà không có dòng → bình bị rút / đứt dây / đứt cầu chì, không phải chập PP / cầu H
def sess_lost(r):
    """Phiên xả: Vbat sau khi bật PP xuống tới sàn 18V trong khi HV không về 0."""
    hv = [r[19 + i] * 2 for i in range(6) if r[19 + i] != 0xFF]
    return any(c == 0 for c in r[25:31]) and bool(hv) and max(hv) >= LOST_HV


def fault_lost(r):
    """Lỗi ắc quy yếu mà Vbat < 15V khi dòng gần 0."""
    return r[0] == 0x55 and r[8] == 3 and u16(r, 11) < LOST_VBAT and u16(r, 15) < LOST_RMS


def lost_hint(ctx):
    ref = (" (xem %s)" % ", ".join("#%d" % s for s in ctx["ref"])) if ctx.get("ref") else ""
    return ("AQ", "MẤT ẮC QUY (rút bình / đứt dây / đứt cầu chì)%s → không phải lỗi PP / cầu H / bình yếu" % ref)


def ev_short(r, H, ctx):
    pre = [s8(x) * 4 for x in r[27:43]]
    conf = [s8(x) * 4 for x in r[43:46]]
    post = [s8(x) * 4 for x in r[46:54]]
    pk, delay, lvl = u16(r, 11), r[10], r[9]
    hvpre, hvpost = u16(r, 19), u16(r, 21)
    res = r[59]
    o = ["Chế độ %s, mức cắt %d, trễ %d mẫu (~%d µs), đỉnh ADC %d" % (STATE.get(r[8], r[8]), lvl, delay, delay * 150, pk),
         "Bật PWM được %d ms, từ lúc đổi relay %d ms, Vbat %s, RMS trước đó %.2fA, TRD1 %d" % (
             u16(r, 13), u16(r, 15), v10(u16(r, 17)), u16(r, 23) / 100, u16(r, 25)),
         "HV trước khi cắt %s, 1 ms sau khi cắt %s" % (hv_adc(hvpre), hv_adc(hvpost) if hvpost else "--"),
         "16 mẫu dòng trước khi cắt (count quanh mức 0): " + " ".join("%d" % x for x in pre),
         "3 mẫu xác nhận 50 µs: " + (" ".join("%d" % x for x in conf) if lvl == 0 else "--"),
         "8 mẫu dòng sau khi cắt: " + " ".join("%d" % x for x in post)]
    n = r[54]
    pul = []
    for k in range(2):
        if r[55 + 2 * k] != 0xFF:
            pul.append("xung %d sau %d ms, đỉnh %d" % (k + 2, r[55 + 2 * k], r[56 + 2 * k] * 4))
    o.append("Số xung trong đợt: %s%s. Kết quả: %s" % (
        "--" if n == 0xFF else n, (" (" + "; ".join(pul) + ")") if pul else "",
        SHORT_RES.get(res, "CHƯA KẾT THÚC" if res == 0xFF else res)))
    tail = max(abs(x) for x in post[-4:])
    if tail >= SHORT_ADC_MIN // 2:
        H.append(("CAU_H", "Đã cắt mà dòng KHÔNG về 0 (còn %d) → nghi MOSFET cầu H chập / dẫn xuyên" % tail))
    if hvpost and hvpre and hvpost < hvpre * 0.7 and r[8] in (1, 7):
        H.append(("CAU_H", "HV sụt mạnh ngay sau khi cắt → nghi cầu H chập"))
    if delay >= 2:
        H.append(("CAT_CHAM", "Cắt chậm: dòng đã vượt ngưỡng %d mẫu (~%d µs) rồi mới cắt" % (delay, delay * 150)))
    if pk >= 508:
        H.append(("CAT_CHAM", "ADC bão hòa: dòng thực tế còn lớn hơn thang đo"))
    big = sum(1 for x in pre[-6:] + conf if abs(x) >= SHORT_ADC_MIN)
    if res in (2, 3, 4):
        H.append(("NM_THAT", "Ngắn mạch kéo dài qua các lần retry → ngắn mạch thật ở đầu ra"))
    elif res in (1, 5, 6):
        if u16(r, 13) < 150 and u16(r, 23) < 20:
            H.append(("NM_GIA", "Xảy ra ngay sau khi bật PWM, chưa có tải → dòng khởi động / nạp tụ của tải"))
        elif big <= 2:
            H.append(("NM_GIA", "Xung nhọn 1–2 mẫu rồi hết, đã tự phục hồi → nhiều khả năng ngắn mạch giả"))
        else:
            H.append(("NM_GIA", "Đã tự phục hồi sau retry → quá dòng ngắn hạn (tải khởi động / chập thoáng qua)"))
    if res == 0xFF:
        H.append(("NGUON", "Đợt ngắn mạch không kết thúc → máy mất nguồn / reset ngay trong đợt"))
    return o


def run_txt(b, label):
    """Một lần motor chạy (5 byte): Vtruoc, Vtai, Iac/0,02A, nghỉ (x5,12 s), phút trong phiên."""
    if b[0] == 0xFF:
        return "%s: --" % label
    vpre, vload, iac = 18 + b[0] * 0.05, 18 + b[1] * 0.05, b[2] * 0.02
    rs = "%.0f mΩ" % ((vpre - vload) * 1000 / (K_DC_AC * iac)) if iac > 0 else "--"
    rest = b[3] * 5.12
    return "%s: phút %d, nghỉ trước %s%.0f s, Vtruoc %.2fV, Vtai %.2fV, Iac %.2fA → R* %s%s" % (
        label, b[4], "≥" if b[3] == 255 else "", rest, vpre, vload, iac, rs, "" if rest >= 60 else " (nghỉ < 60 s, R* thấp giả)")


def batt_lines(r, reason):
    """Số liệu bình (byte 43-58, Document/phan_tich_binh_yeu.md mục 11). Bản FW cũ: toàn 0xFF."""
    if reason in (0xFD, 0xFF) and r[47] == 0xFF:
        return []
    if r[43] == 0xFF and r[44] == 0xFF and r[45] == 0xFF and r[47] == 0xFF:
        return []                      # firmware chưa ghi số liệu bình
    o = []
    if reason not in (0xFD, 0xFF):
        a_s = u16(r, 43)
        o.append("Bình: đã xả %d A·s AC ≈ %.2f Ah DC (K=%.1f), motor chạy %d lần, Vbat cuối phiên (tải nhỏ) %s" % (
            a_s, a_s * K_DC_AC / 3600, K_DC_AC, r[45], vb(r[46])))
    o.append(run_txt(r[47:52], "  lần chạy đầu (≥ 2 phút)"))
    if reason not in (0xFD, 0xFF) and r[52] != 0xFF:
        o.append(run_txt(r[52:57], "  lần chạy cuối") + ", lúc đã xả %.2f Ah" % (u16(r, 57) * K_DC_AC / 3600))
    if reason not in (0xFD, 0xFF) and r[59] != 0xFF:   # FW có báo AQ yếu: cờ + kết quả xét AQ lúc đóng phiên
        o.append("  Xét AQ (ngưỡng %.1f Ah DC): %s; cờ lúc đóng phiên: %s" % (
            BATT_WEAK_AS * K_DC_AC / 3600, BRES.get(r[60], "không kết luận (không bị cắt, xả chưa đủ)"), warn_txt(r[59])))
    return o


def ev_session(r, H, ctx):
    mil = [r[13 + i] for i in range(6)]
    o = ["Loại %s, Vbat lúc bắt đầu %s, nhiệt độ %s" % (STATE.get(r[8], r[8]), v10(u16(r, 9)),
                                                      "%d°C" % s8(r[11]) if r[11] != 0xFF else "--"),
         "Mốc (giây từ lúc vào xả): " + ", ".join("%s %s" % (MIL[i], "--" if m == 0xFF else "%.2f" % (m * 0.05)) for i, m in enumerate(mil)),
         "HV sau khi bật PP: " + ", ".join("%dms %s" % (PP_MS[i], "--" if r[19 + i] == 0xFF else "%dV" % (r[19 + i] * 2)) for i in range(6)),
         "Vbat sau khi bật PP: " + ", ".join("%dms %s" % (PP_MS[i], vb(r[25 + i])) for i in range(6))]
    reason = r[31]
    if reason == 0xFD:
        o.append("Kết thúc: MÁY CHẾT / RESET GIỮA PHIÊN (đóng lúc khởi động lại)")
    elif reason == 0xFF:
        o.append("Kết thúc: chưa đóng")
    else:
        to, t = reason >> 4, reason & 0x0F
        why = AD_REASON.get(t) if r[8] == 7 and t else (ERR_NAME.get(t, "mã lỗi 0x%02X" % t) if t else "bình thường")
        o.append("Kết thúc → %s (%s) sau %d phút" % (STATE.get(to, to), why, u16(r, 32)))
        o.append("Vbat thấp nhất %s, HV thấp nhất khi có tải %s, HV cao nhất %s, RMS lớn nhất %s, ngắn mạch tự phục hồi %d" % (
            none16(u16(r, 34), v10), none16(u16(r, 36), lambda v: "%dV" % v),
            none16(u16(r, 38), lambda v: "%dV" % v if v else "--"), none16(u16(r, 40), lambda v: "%.2fA" % (v / 100)), r[42]))
    o += batt_lines(r, reason)
    lost = ctx.get("lost")
    if lost:
        H.append(lost_hint(ctx))
    if reason in (0xFD, 0xFF):
        last = max([i for i, m in enumerate(mil) if m != 0xFF], default=-1)
        H.append(("AQ" if lost else "NGUON", "Phiên xả chết đột ngột, mốc cuối: %s" % (MIL[last] if last >= 0 else "chưa qua mốc nào")))
        if lost:
            pass
        elif u16(r, 9) < 2000 and last <= 0:
            H.append(("AQ", "Vbat lúc vào xả chỉ %s và mất nguồn trước khi bật PP → không có ắc quy / đứt cầu chì ắc quy" % v10(u16(r, 9))))
        elif last == 1:
            H.append(("PP", "Chết ngay sau khi bật PP → nghi MOSFET PP chập kéo sụt nguồn"))
        elif last == 3:
            vb150 = r[30]
            vb_ok = vb150 != 0xFF and 18 + vb150 * 0.05 >= VB_PWM_OK
            if vb_ok and (mil[5] != 0xFF or ctx.get("short")):
                H.append(("CAU_H", "Chết ngay sau khi bật PWM, Vbat lúc đó còn tốt và có ngắn mạch → nghi cầu H chập"))
            else:
                H.append(("NGUON", "Chết ngay sau khi bật PWM nhưng không có dấu hiệu ngắn mạch / Vbat đã thấp"
                                   " → chưa rõ nguyên nhân (kiểm tra nguồn ắc quy, cầu H)"))
    if lost:
        return o                        # mất bình: HV / Vbat lúc PP khởi động không nói gì về PP
    if mil[1] != 0xFF and mil[2] == 0xFF:
        H.append(("PP", "PP đã bật nhưng HV không đạt %dV → PP không lên áp" % HV_OK))
    hv150 = r[24]
    if hv150 != 0xFF and hv150 * 2 < HV_OK:
        H.append(("PP", "HV sau 150 ms mới %dV → PP yếu / lên áp chậm" % (hv150 * 2)))
    vbs = [18 + c * 0.05 for c in r[25:31] if c != 0xFF]
    if len(vbs) >= 2 and vbs[-1] - min(vbs) > 1.0:
        H.append(("PP", "Vbat sụt %.1fV trong lúc PP khởi động → PP kéo dòng rất lớn" % (vbs[-1] - min(vbs))))
    return o


def ev_pp(r, H, ctx):
    pts = [(r[17 + 3 * i] * 2, 18 + r[18 + 3 * i] * 0.05, r[19 + 3 * i] * 4 / 100) for i in range(15)]
    o = ["Chế độ %s, PP đã chạy %d s, Vbat %s, HV %dV, có ngắn mạch trong 1 s trước đó: %s" % (
        STATE.get(r[16], r[16]), u16(r, 8), v10(u16(r, 11)), u16(r, 13), "CÓ" if r[15] == 1 else "không"),
         "150 ms trước lỗi (HV / Vbat / I): " + "  ".join("%d/%.1f/%.1f" % p for p in pts)]
    hv = [p[0] for p in pts]
    if max(hv) < HV_OK:
        H.append(("PP", "HV chưa từng lên %dV → PP không khởi động được (PP / SG3525 / cầu chì)" % HV_OK))
    elif hv[-1] >= HV_OK:
        H.append(("PP", "HV còn tốt tới điểm cuối, rơi trong <10 ms trước khi báo lỗi → nghi PP chập / cháy"))
    else:
        drop = next(i for i in range(15) if hv[i] < HV_OK)
        if drop >= 12:
            H.append(("PP", "HV rơi đột ngột (~%d ms) khi đang chạy → nghi PP chập / cháy" % ((15 - drop) * 10)))
        else:
            H.append(("PP", "HV sụt dần trong ~%d ms → quá tải hoặc quá nhiệt PP" % ((15 - drop) * 10)))
    if r[15] == 1:
        H.append(("PP", "Ngay trước đó có retry ngắn mạch (PP vẫn bật khi retry) → PP chết là hậu quả của ngắn mạch"))
    return o


def ev_boot(r, H, ctx):
    resf = r[8]
    why = [n for b, n in ((0x80, "lệnh lạ"), (0x10, "WDT"), (0x04, "lỗi parity RAM"), (0x02, "truy cập trái phép"),
                          (0x01, "LVD – sụt nguồn")) if resf & b]
    o = ["Nguyên nhân reset: %s (RESF 0x%02X). Vbat %s, lưới %s" % (", ".join(why) or "bật nguồn", resf,
                                                                   v10(u16(r, 12)), "có" if r[14] == 1 else "không")]
    if u16(r, 9) != 0xFFFF:
        o.append("Phiên xả #%d trước đó chưa đóng, mốc cuối: %s" % (u16(r, 9), MIL[r[11]] if r[11] < 6 else "--"))
    if resf & 0x40:
        o.append("Reset lúc đang xả: máy tự giữ nguồn và chạy lại chế độ xả (FW 922+, bit 0x40)")
    if resf & 0x10:
        H.append(("FW", "Reset do WDT → firmware bị treo"))
    if (resf & 0x01) and ctx.get("lost"):
        H.append(("AQ", "Reset do LVD vì mất ắc quy giữa phiên xả%s" % (
            (" (xem %s)" % ", ".join("#%d" % s for s in ctx["ref"])) if ctx.get("ref") else "")))
    elif resf & 0x01:
        H.append(("NGUON", "Reset do LVD → nguồn MCU bị sụt (PP / cầu H chập, ắc quy sụt)"))
    if resf & 0x86:
        H.append(("FW", "Reset do lỗi phần mềm / nhiễu (RESF 0x%02X)" % resf))
    return o


def ev_fault(r, H, ctx):
    rms = [x * 4 / 100 for x in r[17:33]]
    vbt = [18 + x * 0.05 for x in r[33:49]]
    o = ["%s, trước đó %s, bậc quá tải %s" % (FAULT.get(r[8], hex(r[8])), STATE.get(r[9], r[9]), "--" if r[10] == 0xFF else r[10]),
         "Vbat %s (TB 1s %s), HV %dV, RMS %.2fA, đã xả %d phút, ngưỡng ắc quy yếu %s" % (
             v10(u16(r, 11)), v10(u16(r, 57)), u16(r, 13), u16(r, 15) / 100, u16(r, 59),
             "23,8V (chế độ không tải)" if r[61] == 1 else "19,2V"),
         "RMS 16 chu kỳ (A): " + " ".join("%.1f" % x for x in rms),
         "Vbat 16 chu kỳ (V): " + " ".join("%.1f" % x for x in vbt),
         "Bộ đếm quá tải từng bậc: " + " ".join(str(x) for x in r[49:57])]
    if fault_lost(r):
        H.append(("AQ", "MẤT ẮC QUY: Vbat %s trong khi dòng chỉ %.2fA → không có bình (rút bình / đứt dây / đứt cầu chì),"
                        " không phải bình yếu" % (v10(u16(r, 11)), u16(r, 15) / 100)))
    elif r[8] == 3:
        if r[61] == 1:
            H.append(("AQ", "Báo ắc quy yếu theo ngưỡng 23,8V (chế độ không tải) → có thể báo giả"))
        if u16(r, 59) < 10:
            H.append(("AQ", "Mới xả %d phút đã báo ắc quy yếu → bình hỏng / suy" % u16(r, 59)))
        else:
            H.append(("AQ", "Ắc quy cạn sau %d phút xả" % u16(r, 59)))
    if r[8] in (1, 0x81):
        H.append(("TAI", "Tải tăng dần (motor kẹt / nặng dần)" if rms[-1] > rms[0] * 1.5 and rms[8] > rms[0] else "Tải vọt lên đột ngột"))
    if r[8] == 6:
        H.append(("AQ", "Xả quá thời gian tối đa"))
    return o


TYPES = {0x51: ("NGẮN MẠCH", ev_short), 0x52: ("PHIÊN XẢ", ev_session), 0x53: ("LỖI PP", ev_pp),
         0x54: ("KHỞI ĐỘNG BẤT THƯỜNG", ev_boot), 0x55: ("LỖI KHÁC", ev_fault)}


def analyze(img):
    """Trả về dict: counters (dict|None), counter_lines, events (list), summary (list)."""
    cnt, clines = decode_counters(img)
    evs = []
    for i in range(48):
        r = img[i * 64: i * 64 + 64]
        if r[0] not in TYPES or (sum(r[:7]) & 0xFF) != r[7]:
            continue
        evs.append((u16(r, 1), i, r))
    if evs:
        top = max(evs, key=lambda e: e[0])[0]
        evs.sort(key=lambda e: (e[0] - top - 1) & 0xFFFF)
    # liên kết: bản ghi thuộc phiên xả gần nhất trước nó; bản khởi động chỉ tới phiên chết qua seq
    ctx = {sq: {} for sq, _, _ in evs}
    owner, sess = {}, None
    for sq, pos, r in evs:
        if r[0] == 0x52:
            sess = sq
        elif sess is not None and r[0] in (0x51, 0x53, 0x55):
            owner[sq] = sess
            if r[0] == 0x51:
                ctx[sess]["short"] = True
    for sq, pos, r in evs:
        if r[0] == 0x52 and sess_lost(r):
            ctx[sq]["lost"] = True
        elif fault_lost(r):
            ctx[sq]["lost"] = True
            if sq in owner:
                s = ctx[owner[sq]]
                s["lost"] = True
                s.setdefault("ref", []).append(sq)
    for sq, pos, r in evs:
        if r[0] == 0x54 and u16(r, 9) != 0xFFFF and ctx.get(u16(r, 9), {}).get("lost"):
            ctx[sq]["lost"] = True
            ctx[sq]["ref"] = [u16(r, 9)] + [f for f, s in owner.items() if s == u16(r, 9) and ctx[f].get("lost")]
    events = []
    for sq, pos, r in evs:
        name, fn = TYPES[r[0]]
        if crc16(r[:62]) == u16(r, 62):
            tag = ""
        elif u16(r, 62) == 0xFFFF:
            tag = "chưa đóng"
        else:
            tag = "CRC sai"
        H = []
        lines = fn(r, H, ctx[sq])
        events.append(dict(seq=sq, pos=pos, type=name, time=minutes(r), state=st_name(r[6]), tag=tag, lines=lines, hints=H))
    # tóm tắt
    groups = {}
    for e in events:
        for cat, _ in e["hints"]:
            groups.setdefault(cat, [])
            if e["seq"] not in groups[cat]:
                groups[cat].append(e["seq"])
    summary = []
    if cnt:
        if cnt["bridge"] >= 50:
            groups.setdefault("CAU_H", [])
            summary.append(("CAU_H", "Cầu H đã chịu %d xung ngắn mạch → MOSFET bị stress tích lũy" % cnt["bridge"]))
        if cnt["dead"]:
            groups.setdefault("NGUON", [])
        if cnt["wdt"]:
            groups.setdefault("FW", [])
    for cat in CAT_ORDER:
        if cat in groups:
            ids = ["#%d" % s for s in groups[cat]]
            if len(ids) > 6:
                ids = ids[:3] + ["..."] + ids[-2:]
                lst = ": %d sự kiện (%s)" % (len(groups[cat]), ", ".join(ids))
            else:
                lst = (": sự kiện " + ", ".join(ids)) if ids else ""
            if not ids and cat == "NGUON" and cnt and cnt["dead"]:
                lst = ": bộ đếm có %d phiên xả chết đột ngột (tích lũy, xem phần sự kiện để biết nguyên nhân)" % cnt["dead"]
            summary.append((cat, CAT[cat] + lst))
    if not events and not cnt:
        summary.append(("", "Log trống."))
    elif not summary:
        summary.append(("", "Không phát hiện dấu hiệu bất thường."))
    return dict(counters=cnt, counter_lines=clines, events=events, summary=summary)


def report_text(img, title=""):
    a = analyze(img)
    out = []
    if title:
        out += [title, ""]
    out.append("TÓM TẮT CHẨN ĐOÁN")
    for cat, t in a["summary"]:
        out.append(("  [!] " if cat in SEVERE else "  - ") + t)
    out += ["", "BỘ ĐẾM TÍCH LŨY"] + ["  " + l for l in a["counter_lines"]]
    out += ["", "SỰ KIỆN (%d bản, cũ nhất trước)" % len(a["events"])]
    for e in a["events"]:
        out.append("")
        out.append("#%d  %s   lúc %s   trạng thái %s%s" % (e["seq"], e["type"], e["time"], e["state"],
                                                          ("   [" + e["tag"] + "]") if e["tag"] else ""))
        out += ["    " + l for l in e["lines"]]
        out += ["    => " + h for _, h in e["hints"]]
    return "\n".join(out)


# ============================================================================ UART
def list_ports():
    from serial.tools import list_ports as lp
    return [(p.device, p.description) for p in lp.comports()]


def dump(port, timeout=5.0, listen=False):
    """Đọc 4 KB log. Trả về (firmware, img). Lỗi thì raise RuntimeError.
    listen=True: không gửi lệnh, chờ máy tự đẩy log ra TOOL0 lúc khởi động."""
    import serial
    with serial.Serial(port, BAUD, timeout=0.1) as s:
        s.reset_input_buffer()
        if not listen:
            s.write(CMD_DUMP)
        buf = b""
        t0 = time.time()
        shown = -1
        while time.time() - t0 < timeout:
            buf += s.read(max(1, s.in_waiting))
            k = buf.find(b"ULOG")
            if k >= 0 and len(buf) >= k + 8 + 4096:
                return u16(buf[k:k + 8], 4), bytes(buf[k + 8:k + 8 + 4096])
            if listen and len(buf) != shown:
                shown = len(buf)
                print("\r  nhận %d byte, ULOG %s, đầu: %s   " % (shown, "có" if k >= 0 else "chưa",
                                                              buf[:12].hex(" ")), end="", flush=True)
    if listen:
        print()
    raise RuntimeError("Không nhận được đủ dữ liệu log.\n- Máy không trả log khi cầu H đang chạy PWM (đang xả ra tải);"
                       " các lúc khác (nạp, tắt, báo lỗi...) đều đọc được\n"
                       "- Kiểm tra dây TX/RX của USB-TTL và cổng COM\n- Đóng SerialPlot / phần mềm khác đang mở cổng")


def clear(port):
    """Gửi lệnh xóa, chờ xóa xong rồi đọc lại để kiểm tra. Trả về True nếu log đã trống."""
    import serial
    with serial.Serial(port, BAUD, timeout=0.1) as s:
        s.write(CMD_CLEAR)
    time.sleep(1.5)                     # xóa 4 block + ghi bộ đếm 0
    _, img = dump(port)
    a = analyze(img)
    return not a["events"] and (a["counters"] is None or not any(v for k, v in a["counters"].items()))


RFP_CLI = r"C:\Program Files (x86)\Renesas Electronics\Programming Tools\Renesas Flash Programmer V3.13\rfp-cli.exe"


def clear_e2(vo="3.3"):
    """Xóa 4 KB data flash (0xF1000-0xF1FFF) bằng E2 Lite qua TOOL0, không đụng code flash.
    vo: E2 Lite cấp nguồn (3.3 / 5); None = máy tự có nguồn. Trả về (ok, output)."""
    import os
    import subprocess
    if not os.path.exists(RFP_CLI):
        raise RuntimeError("Không thấy rfp-cli (Renesas Flash Programmer V3.13):\n" + RFP_CLI)
    cmd = [RFP_CLI, "-d", "RL78", "-t", "e2l"] + (["-vo", vo] if vo else []) + \
          ["-erase", "-range", "0xF1000,0xF1FFF", "-noquery"]
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace",
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    out = (r.stdout or "") + (r.stderr or "")
    return ("Operation successful" in out) and r.returncode == 0, out


def save_bin(img, folder="."):
    import os
    os.makedirs(folder, exist_ok=True)
    name = os.path.join(folder, "ups_log_%s.bin" % datetime.datetime.now().strftime("%Y%m%d_%H%M%S"))
    with open(name, "wb") as f:
        f.write(img)
    return name


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass
    src = sys.argv[1]
    if src == "--erase-e2":
        if input("Xóa toàn bộ log bằng E2 Lite? Gõ XOA để xác nhận: ").strip() != "XOA":
            print("Hủy.")
            return
        ok, out = clear_e2()
        print("Đã xóa." if ok else "Xóa lỗi:\n" + out)
        return
    if src.lower().endswith(".bin"):
        img = open(src, "rb").read()
        title = src
    else:
        if "--clear" in sys.argv:
            if input("Xóa toàn bộ log trong máy? Gõ XOA để xác nhận: ").strip() != "XOA":
                print("Hủy.")
                return
            print("Đã xóa." if clear(src) else "Xóa chưa sạch, thử lại.")
            return
        if "--tool0" in sys.argv:
            print("Đang chờ log trên TOOL0, hãy bật / reset máy (60 s)...")
            fw, img = dump(src, 60.0, listen=True)
        else:
            fw, img = dump(src)
        name = save_bin(img)
        title = "Firmware %d, đã lưu %s" % (fw, name)
    if len(img) != 4096:
        print("File phải đúng 4096 byte")
        return
    print(report_text(img, title))


if __name__ == "__main__":
    main()
