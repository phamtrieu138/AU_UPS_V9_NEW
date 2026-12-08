#!/usr/bin/env python3
"""Test bảo vệ relay (firmware build với #define TEST_RELAY).

    python relay_watch.py COM3

Phím (cửa sổ console Windows):
    l   giả mất lưới   (AA BB CC DD E5 01) - lưới vẫn có điện = lưới sụt
    k   bỏ giả mất lưới (AA BB CC DD E5 00)
    a   ép tự xả       (AA BB CC DD E6 00)
    w / 9  treo main -> reset WDT (AA BB CC DD E7, cần thêm #define TEST_WDT_RESET)
    q   thoát

Khung mỗi cửa sổ RMS 20 ms: 0xAA + 14 x uint16 (little endian) + checksum (tổng 28 byte & 0xFF), 115200 8N1.
  [0] seq  [1] RMS (x0,01 A)  [2] state  [3] sub (DIS: sysDis.state, AUTO_DIS: autoDisState, NAP: chargeState)
  [4] bit: b0 relay (chân P1.1)  b1 PP  b2 PWM  b3 ngắn mạch  b4 lineFlag  b5 giả mất lưới  b6 LINE_IN
  [5] currIdleWin  [6] sysCom.cnt  [7] chgWaitS  [8] chgErrLvl  [9] Vbat  [10] HV  [11] timeOnline.day
  [12] mã lỗi  [13] nút
In mỗi lần đổi state / sub / bit, kèm thời gian tính theo seq (19,95 ms / cửa sổ) và thời gian từ
lúc relay nhả tới PP / PWM. Ghi toàn bộ vào logs/relay_YYYYmmdd_HHMMSS.csv. Cần pyserial.
"""
import os
import sys
import time
import struct
import datetime

BAUD = 115200
NCH = 14
FRAME = 2 + 2 * NCH
WIN_MS = 133 * 0.15     # 19,95 ms
STATE = {0: "INIT", 1: "XA", 2: "XA_LOI", 3: "STOP", 4: "OFF", 5: "NAP", 6: "NAP_LOI",
         7: "TU_XA", 8: "STARTUP"}
DIS_SUB = {0: "WAIT", 1: "RELAY_ON", 2: "PP_ON", 3: "CHECK_PP", 4: "PWM_ON", 5: "CHECK_LINE"}
CMD = {"l": b"\xAA\xBB\xCC\xDD\xE5\x01", "k": b"\xAA\xBB\xCC\xDD\xE5\x00",
       "a": b"\xAA\xBB\xCC\xDD\xE6\x00", "w": b"\xAA\xBB\xCC\xDD\xE7"}
CMD_TXT = {"l": "GIA MAT LUOI", "k": "BO GIA MAT LUOI", "a": "EP TU XA", "w": "TREO MAIN (RESET WDT)"}


def sub_txt(state, sub):
    if state in (1, 2):
        return DIS_SUB.get(sub, str(sub))
    if state == 7:
        return "case%d" % sub
    return "cs%d" % sub


def bits_txt(b):
    return "%s %s %s%s%s%s" % ("RELAY" if b & 1 else "relay", "PP" if b & 2 else "pp",
                              "PWM" if b & 4 else "pwm", " SHORT" if b & 8 else "",
                              " line" if b & 16 else " NOLINE", " (gia)" if b & 32 else "")


def main():
    import serial
    import msvcrt
    if len(sys.argv) < 2:
        print(__doc__)
        return
    port = sys.argv[1]
    os.makedirs(os.path.join(os.path.dirname(__file__), "logs"), exist_ok=True)
    fn = os.path.join(os.path.dirname(__file__), "logs",
                      datetime.datetime.now().strftime("relay_%Y%m%d_%H%M%S.csv"))
    csv = open(fn, "w", encoding="utf-8")
    csv.write("pc_time,seq,rms,state,sub,bits,idleWin,cnt,chgWaitS,chgErrLvl,vbat,hv,day,err,btn\n")
    print("Ghi:", fn)
    print("Phim: l = gia mat luoi, k = bo gia, a = ep tu xa, w hoac 9 = treo main (reset WDT), q = thoat\n")
    buf = bytearray()
    seq_base = None
    seq_prev = None
    seq_ext = 0
    prev = None
    t_relay_off = None      # mốc (ms) relay nhả
    t_cmd = None            # mốc (ms) lệnh gần nhất
    now_ms = 0.0
    with serial.Serial(port, BAUD, timeout=0.05) as s:
        while True:
            while msvcrt.kbhit():
                ch = msvcrt.getwch().lower()
                ch = {"ư": "w", "9": "w"}.get(ch, ch)     # Unikey Telex bien w thanh ư; 9 = phim thay the
                if ch == "q":
                    csv.close()
                    return
                if ch in CMD:
                    s.write(CMD[ch])
                    t_cmd = now_ms
                    print("%9.2fs  >>> %s" % (now_ms / 1000, CMD_TXT[ch]))
                    csv.write("%s,CMD,%s\n" % (datetime.datetime.now().isoformat(), CMD_TXT[ch]))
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
                v = struct.unpack("<" + "H" * NCH, data)
                seq, rms, st, sub, bits = v[0], v[1], v[2], v[3], v[4]
                # seq 16 bit quấn vòng -> mở rộng
                if seq_prev is not None and seq < seq_prev:
                    seq_ext += 65536
                seq_prev = seq
                if seq_base is None:
                    seq_base = seq + seq_ext
                now_ms = (seq + seq_ext - seq_base) * WIN_MS
                csv.write("%s,%d,%s\n" % (datetime.datetime.now().isoformat(), seq,
                                          ",".join(str(x) for x in v[1:])))
                key = (st, sub, bits & 0x3F)
                if key == prev:
                    continue
                note = []
                if prev is not None:
                    pb = prev[2]
                    if (pb & 1) and not (bits & 1):
                        t_relay_off = now_ms
                        note.append("RELAY NHA (RMS %.2f A, idleWin %d%s)" % (
                            rms / 100, v[5],
                            ", %.2fs sau lenh" % ((now_ms - t_cmd) / 1000) if t_cmd is not None else ""))
                    if not (pb & 1) and (bits & 1):
                        note.append("RELAY HUT")
                    if not (pb & 2) and (bits & 2) and t_relay_off is not None:
                        note.append("PP bat %.2fs sau relay nha" % ((now_ms - t_relay_off) / 1000))
                    if not (pb & 4) and (bits & 4) and t_relay_off is not None:
                        note.append("PWM bat %.2fs sau relay nha" % ((now_ms - t_relay_off) / 1000))
                print("%9.2fs  %-7s %-10s %-34s RMS %5.2fA idle %5d cnt %5d wait %4d lvl %d  %s" % (
                    now_ms / 1000, STATE.get(st, st), sub_txt(st, sub), bits_txt(bits), rms / 100,
                    v[5], v[6], v[7], v[8], " | ".join(note)))
                prev = key


if __name__ == "__main__":
    main()
