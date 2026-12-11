#!/usr/bin/env python3
"""Phần mềm đọc / xóa / phân tích log lỗi UPS V9 (giao diện).

Chạy: UPS_Log.bat hoặc  python ups_log_gui.py
Cần: Python 3 + pyserial (pip install pyserial).
"""
import os
import threading
import tkinter as tk
from tkinter import ttk, messagebox, filedialog

import ups_log as U

import sys
# chay dang exe (PyInstaller): thu muc logs nam canh file exe, khong phai thu muc giai nen tam
HERE = os.path.dirname(sys.executable if getattr(sys, "frozen", False) else os.path.abspath(__file__))
LOG_DIR = os.path.join(HERE, "logs")

# khop voi firmware src/r_log.c (xem Document/ke_hoach_log_flash.md)
HELP_EVENTS = [
    ("1. Ngắn mạch – mỗi đợt một bản",
     "  Khi bảo vệ ngắn mạch cắt, ở chế độ xả, tự xả hoặc nạp. Một đợt = lần cắt đầu + các lần retry.\n"
     "  Ghi ngay sau lần cắt đầu (dạng dòng trước/sau khi cắt, mức cắt, độ trễ, HV, Vbat, thời gian từ lúc bật PWM),\n"
     "  ghi thêm từng xung retry, và ghi kết quả khi đợt kết thúc (tự phục hồi / chốt lỗi / khóa STOP / nạp lỗi).\n"
     "  Nếu lặp lại cùng kết quả trong vòng 60 phút: chỉ cộng bộ đếm, không ghi bản chi tiết (để không đẩy mất lỗi hiếm)."),
    ("2. Phiên xả – mỗi lần xả hoặc tự xả một bản",
     "  Mở khi vào xả (mất lưới, bật máy bằng nút khi không có lưới) hoặc khi bắt đầu tự xả định kỳ.\n"
     "  Ghi từng mốc khi đạt: relay, bật PP, HV đạt 250V, bật PWM, chạy ổn 1s, ngắn mạch đầu tiên;\n"
     "  đường HV/Vbat 150 ms đầu sau khi bật PP. Đóng khi về nạp / STOP / tắt, kèm lý do, thời gian, Vbat/HV min-max.\n"
     "  Báo lỗi rồi tự chạy lại vẫn tính chung một phiên. Phiên không được đóng = máy chết giữa chừng."),
    ("3. Lỗi push-pull (0x05)",
     "  Khi HV không lên / mất HV, cả lúc xả và lúc tự xả. Ghi HV, Vbat, dòng trong 150 ms trước lỗi,\n"
     "  thời gian PP đã chạy, có ngắn mạch ngay trước đó hay không."),
    ("4. Lỗi khác",
     "  Quá tải 0x01, ắc quy yếu 0x03, xả quá giờ 0x06 (lúc xả và lúc tự xả), quá tải khi có lưới.\n"
     "  Ghi RMS dòng và Vbat 16 chu kỳ gần nhất, bộ đếm quá tải từng bậc, thời gian đã xả, ngưỡng ắc quy yếu đang dùng."),
    ("5. Khởi động bất thường",
     "  Khi bật lên sau reset do WDT / LVD (sụt nguồn) / lỗi phần mềm, hoặc khi phát hiện phiên xả trước chưa đóng.\n"
     "  Bật nguồn bình thường thì không ghi (chỉ đếm)."),
    ("6. Bộ đếm tích lũy",
     "  Lưu sau mỗi sự kiện ở trên, khi đóng phiên xả, và cứ 6 giờ chạy một lần (giờ chạy, giờ xả, số lần từng lỗi,\n"
     "  số xung ngắn mạch cầu H đã chịu, số lần reset...). Không bao giờ mất khi log đầy."),
    ("Không ghi",
     "  - Chế độ test: khởi động với chân P1.0 kéo xuống, sau lệnh test EE, hoặc firmware build với LOG_DISABLE.\n"
     "  - Lúc máy chạy bình thường không có sự kiện (nạp, float...): không ghi gì.\n"
     "  Log giữ 32–48 sự kiện gần nhất; đầy thì xóa dần nhóm cũ nhất."),
]


class App(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("UPS V9 – Log lỗi")
        self.geometry("1100x720")
        self.img = None
        self.source = ""
        self.busy = False

        top = ttk.Frame(self, padding=6)
        top.pack(fill="x")
        ttk.Label(top, text="Cổng COM:").pack(side="left")
        self.port = ttk.Combobox(top, width=32, state="readonly")
        self.port.pack(side="left", padx=4)
        ttk.Button(top, text="↻", width=3, command=self.refresh_ports).pack(side="left")
        self.tool0 = tk.BooleanVar(value=True)
        ttk.Checkbutton(top, text="Qua TOOL0", variable=self.tool0).pack(side="left", padx=(10, 0))
        self.b_read = ttk.Button(top, text="Đọc log từ máy", command=self.do_read)
        self.b_read.pack(side="left", padx=(16, 4))
        self.b_clear = ttk.Button(top, text="Xóa log trong máy", command=self.do_clear)
        self.b_clear.pack(side="left", padx=4)
        ttk.Separator(top, orient="vertical").pack(side="left", fill="y", padx=10)
        ttk.Button(top, text="Mở file log...", command=self.do_open).pack(side="left", padx=4)
        self.b_save = ttk.Button(top, text="Lưu báo cáo...", command=self.do_save, state="disabled")
        self.b_save.pack(side="left", padx=4)
        ttk.Button(top, text="Thư mục log", command=lambda: os.startfile(self._logdir())).pack(side="left", padx=4)
        ttk.Button(top, text="Hướng dẫn", command=self.show_help).pack(side="left", padx=4)

        body = ttk.Frame(self, padding=(6, 0, 6, 0))
        body.pack(fill="both", expand=True)
        self.text = tk.Text(body, wrap="word", font=("Consolas", 10), padx=8, pady=6)
        sb = ttk.Scrollbar(body, command=self.text.yview)
        self.text.configure(yscrollcommand=sb.set)
        sb.pack(side="right", fill="y")
        self.text.pack(side="left", fill="both", expand=True)
        t = self.text
        t.tag_configure("h1", font=("Segoe UI", 13, "bold"), spacing1=6, spacing3=4)
        t.tag_configure("h2", font=("Segoe UI", 11, "bold"), foreground="#1f4e79", spacing1=10, spacing3=2)
        t.tag_configure("ev", font=("Consolas", 10, "bold"), spacing1=8)
        t.tag_configure("sev", foreground="#b00020", font=("Consolas", 10, "bold"))
        t.tag_configure("warn", foreground="#b35900")
        t.tag_configure("ok", foreground="#2e7d32")
        t.tag_configure("dim", foreground="#666666")
        t.tag_configure("tag", foreground="#b00020")

        self.status = tk.StringVar(value="Chọn cổng COM, bấm \"Đọc log từ máy\" rồi cấp nguồn cho máy (chế độ TOOL0).")
        ttk.Label(self, textvariable=self.status, relief="sunken", anchor="w", padding=4).pack(fill="x", side="bottom")

        self.refresh_ports()
        self.show_help()

    # ------------------------------------------------------------------ tiện ích
    def _logdir(self):
        os.makedirs(LOG_DIR, exist_ok=True)
        return LOG_DIR

    def refresh_ports(self):
        try:
            ports = U.list_ports()
        except Exception as e:
            ports = []
            self.status.set("Không liệt kê được cổng COM: %s" % e)
        vals = ["%s – %s" % p for p in ports]
        self.port["values"] = vals
        if vals and not self.port.get():
            usb = [v for v in vals if "USB" in v.upper()]
            self.port.set(usb[0] if usb else vals[0])

    def _port(self):
        v = self.port.get()
        if not v:
            messagebox.showwarning("Chưa chọn cổng", "Chọn cổng COM của USB-TTL nối với UPS.")
            return None
        return v.split(" – ")[0]

    def _run(self, msg, work, done):
        if self.busy:
            return
        self.busy = True
        self.b_read["state"] = self.b_clear["state"] = "disabled"
        self.status.set(msg)
        self.config(cursor="watch")

        def th():
            try:
                res = work()
                err = None
            except Exception as e:
                res, err = None, e
            self.after(0, lambda: self._finish(done, res, err))
        threading.Thread(target=th, daemon=True).start()

    def _finish(self, done, res, err):
        self.busy = False
        self.b_read["state"] = self.b_clear["state"] = "normal"
        self.config(cursor="")
        if err:
            msg = str(err)
            if "PermissionError" in repr(err) or "Access is denied" in msg or "could not open port" in msg:
                msg = "Không mở được cổng COM (đang bị phần mềm khác như SerialPlot chiếm?).\n\n" + msg
            self.status.set("Lỗi: " + msg.splitlines()[0])
            messagebox.showerror("Lỗi", msg)
        else:
            done(res)

    # ------------------------------------------------------------------ lệnh
    def do_read(self):
        port = self._port()
        if not port:
            return

        t0 = self.tool0.get()

        def work():
            fw, img = U.dump(port, 60.0, listen=True) if t0 else U.dump(port)
            return fw, img, U.save_bin(img, self._logdir())

        def done(res):
            fw, img, name = res
            self.show(img, "Đọc từ %s – firmware %d – đã lưu %s" % (port, fw, os.path.basename(name)))
            self.status.set("Đã đọc log và lưu %s" % name)
        self._run(("Đang chờ log trên %s – hãy CẤP NGUỒN (hoặc tắt / bật lại) cho máy (chờ 60 s)..." if t0
                   else "Đang đọc log từ %s...") % port, work, done)

    def do_clear(self):
        if self.tool0.get():
            return self.do_clear_e2()
        port = self._port()
        if not port:
            return
        if not messagebox.askyesno("Xóa log", "Xóa TOÀN BỘ log trong máy (sự kiện và bộ đếm)?\n\n"
                                   "Nên đọc log ra lưu trước khi xóa.\nViệc này không hoàn tác được.",
                                   icon="warning", default="no"):
            return
        backup = messagebox.askyesno("Lưu trước khi xóa", "Đọc và lưu log hiện tại ra file trước khi xóa?", default="yes")

        def work():
            name = None
            if backup:
                _, img = U.dump(port)
                name = U.save_bin(img, self._logdir())
            ok = U.clear(port)
            return ok, name

        def done(res):
            ok, name = res
            extra = ("\nĐã lưu bản sao: %s" % name) if name else ""
            if ok:
                self.status.set("Đã xóa log trong máy." + (" Bản sao: %s" % name if name else ""))
                messagebox.showinfo("Xóa log", "Đã xóa xong, log trong máy đã trống." + extra)
            else:
                self.status.set("Xóa chưa xác nhận được – thử đọc lại.")
                messagebox.showwarning("Xóa log", "Đã gửi lệnh xóa nhưng đọc lại vẫn còn dữ liệu. Thử lại." + extra)
        self._run("Đang xóa log trong máy...", work, done)

    def do_clear_e2(self):
        if not messagebox.askyesno("Xóa log bằng E2 Lite",
                                   "Xóa TOÀN BỘ log trong máy (sự kiện và bộ đếm) bằng E2 Lite?\n\n"
                                   "- Đọc log ra lưu trước khi xóa.\n"
                                   "- Tháo USB-TTL, cắm E2 Lite vào header nạp. E2 Lite cấp nguồn 3,3V cho máy.\n"
                                   "- Chỉ xóa vùng log, firmware giữ nguyên.\n\nViệc này không hoàn tác được.",
                                   icon="warning", default="no"):
            return

        def work():
            return U.clear_e2()

        def done(res):
            ok, out = res
            if ok:
                self.status.set("Đã xóa log bằng E2 Lite.")
                messagebox.showinfo("Xóa log", "Đã xóa xong. Đọc lại để kiểm tra: tháo E2 Lite, nối USB-TTL, bấm Đọc rồi cấp nguồn.")
            else:
                self.status.set("Xóa bằng E2 Lite lỗi.")
                messagebox.showerror("Xóa log", "Xóa lỗi:\n\n" + out[-1500:])
        self._run("Đang xóa log bằng E2 Lite...", work, done)

    def do_open(self):
        f = filedialog.askopenfilename(initialdir=self._logdir(), filetypes=[("Log UPS", "*.bin"), ("Tất cả", "*.*")])
        if not f:
            return
        img = open(f, "rb").read()
        if len(img) != 4096:
            messagebox.showerror("Sai file", "File log phải đúng 4096 byte.")
            return
        self.show(img, "File %s" % f)
        self.status.set("Đã mở %s" % f)

    def do_save(self):
        if self.img is None:
            return
        f = filedialog.asksaveasfilename(initialdir=self._logdir(), defaultextension=".txt",
                                         filetypes=[("Văn bản", "*.txt")])
        if f:
            with open(f, "w", encoding="utf-8") as fh:
                fh.write(U.report_text(self.img, self.source))
            self.status.set("Đã lưu báo cáo %s" % f)

    # ------------------------------------------------------------------ hiển thị
    def show_help(self):
        t = self.text
        t.configure(state="normal")
        t.delete("1.0", "end")
        t.insert("end", "Hướng dẫn\n", "h1")
        t.insert("end", "Qua TOOL0 (mặc định, firmware có LOG_DUMP_P40):\n"
                        "1. Nối USB-TTL vào header nạp: RX → TOOL0, GND → GND (không cần TX). USB-TTL phải chịu 5V.\n"
                        "   Cắm USB vào máy tính TRƯỚC khi cấp nguồn cho UPS.\n"
                        "2. Bấm \"Đọc log từ máy\" rồi cấp nguồn (hoặc tắt / bật lại) UPS: máy tự đẩy log ra lúc khởi động.\n"
                        "3. Xóa log: khi CÓ LƯỚI (đang nạp) giữ nút nguồn khoảng 6 giây tới khi còi kêu liên tục rồi thả,\n"
                        "   hoặc bấm \"Xóa log trong máy\" với E2 Lite cắm vào header nạp (cần Renesas Flash Programmer).\n"
                        "Bỏ chọn \"Qua TOOL0\" = cách cũ qua cổng UART (TX, RX, GND), firmware không có LOG_DUMP_P40.\n\n"
                        "4. Log đọc về được lưu vào thư mục logs và phân tích ngay. Xóa log khi xuất xưởng / sửa xong máy.\n"
                        "5. \"Mở file log...\" để xem lại file .bin đã lưu.\n\n"
                        "Đóng SerialPlot trước khi dùng (hai phần mềm không mở chung một cổng COM được).\n", "dim")
        t.insert("end", "Máy ghi gì vào log và khi nào\n", "h1")
        for title, body in HELP_EVENTS:
            t.insert("end", title + "\n", "h2")
            t.insert("end", body + "\n")
        t.configure(state="disabled")
        t.see("1.0")

    def show(self, img, source):
        self.img, self.source = img, source
        self.b_save["state"] = "normal"
        a = U.analyze(img)
        t = self.text
        t.configure(state="normal")
        t.delete("1.0", "end")
        t.insert("end", source + "\n", "dim")
        t.insert("end", "Tóm tắt chẩn đoán\n", "h1")
        for cat, s in a["summary"]:
            if cat in U.SEVERE:
                t.insert("end", "  ⚠ " + s + "\n", "sev")
            elif cat:
                t.insert("end", "  • " + s + "\n", "warn")
            else:
                t.insert("end", "  ✓ " + s + "\n", "ok")
        t.insert("end", "Bộ đếm tích lũy\n", "h2")
        for l in a["counter_lines"]:
            t.insert("end", "  " + l + "\n")
        t.insert("end", "Sự kiện (%d bản, cũ nhất trước)\n" % len(a["events"]), "h2")
        for e in a["events"]:
            t.insert("end", "#%d  %s" % (e["seq"], e["type"]), "ev")
            t.insert("end", "   lúc %s   trạng thái %s" % (e["time"], e["state"]), "dim")
            if e["tag"]:
                t.insert("end", "   [%s]" % e["tag"], "tag")
            t.insert("end", "\n")
            for l in e["lines"]:
                t.insert("end", "    " + l + "\n")
            for cat, h in e["hints"]:
                t.insert("end", "    → " + h + "\n", "sev" if cat in U.SEVERE else "warn")
        t.configure(state="disabled")
        t.see("1.0")


if __name__ == "__main__":
    App().mainloop()
