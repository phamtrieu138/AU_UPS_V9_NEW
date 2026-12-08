# Việc cần làm: đọc dòng ra (V9.2.3)

Xong mục nào thì đánh `[x]` và ghi ngày, kết quả ngắn.
Dữ liệu đo: `tools/logs/curr_diag_*.csv` (đọc bằng `tools/curr_diag.py COMx`, firmware bật `#define CURR_DIAG`).

## Đã xong (chưa commit)

- [x] **Offset dùng chung** (05/12/2026). Một biến `currZero` tự bám, mức gốc `CURR_ZERO_ADC` (512) trong `r_cg_userdefine.h`. Ngắn mạch, RMS và log cùng dùng. Lọc 1/8 mỗi cửa sổ 20 ms, đóng băng khi đỉnh ≥ `CURR_ZERO_TRACK_PEAK` (100) hoặc đang ngắn mạch, kẹp ±`CURR_ZERO_DEV_MAX` (20).
  Đo trên board: 513 khi relay mở, 514 khi relay đóng. Không tải RMS = 1 (cũ: 23 khi relay đóng).
- [x] **Tràn 16-bit khi bình phương** (05/12/2026). Bình phương bằng phép 32-bit.
- [x] **Căn bậc hai ra khỏi ISR** (05/12/2026). `currRmsUpdate()` + `isqrt32()` chạy trong main. Trùng 100% phép Newton cũ với mọi sum < 131072. ISR ADC lớn nhất 32 µs (< 50 µs).

## Đo dòng, quá tải

- [x] **1. Hiệu chuẩn hệ số** (05/12/2026). Đo bằng HIOKI PW3335 qua RS-232 (`tools/curr_calib.py COM3 COM6`, PW3335 38400 baud, thang dòng AUTO). Tải động cơ 3,64–3,77 A, PF 0,87, 42 khung: **0,11075 A/count** (độ lệch chuẩn 0,2 %). Hệ số cũ 0,115 cao hơn 3,8 %. Đã thay bằng `CURR_GAIN_X1000 11075`. Kiểm chéo tải bóng đèn (PF 1,00): 0,42 A → 0,11083 A/count, FW +0,9 %; 1,30 A → 0,11188 A/count, FW −0,9 %. Giữ 11075 (đúng nhất ở vùng gần ngưỡng quá tải).
- [x] **2. RMS nhảy bậc ~3 %** (05/12/2026). `RMS = isqrt(MS × 64) × CURR_GAIN_X1000 / 8000`, bước ~1,4 đơn vị (0,35 %). Kiểm trên board với PW3335 (tải động cơ 3,58–3,74 A, 50 khung): sai số trung bình **−0,33 %** (từng khung −3,4…+1,6 %, do FW lấy 1 cửa sổ 20 ms còn PW lấy trung bình). Không tải = 1.
- [x] **3. XA_LOI khi chạy tải ~1 phút** (05/12/2026). Nguyên nhân: dòng thật 3,73 A (861 VA, 754 W) = 100 % `OUTPUT_DIS_OVERLOAD2` (373), FW cũ đọc 379/391 (cao 2–5 %) nên chạm ngưỡng quá tải mức 7 (105 % = 391). Sau khi sửa: chạy cùng tải ~1 phút, RMS 360–378, **không còn XA_LOI**. (Chưa đọc mã lỗi trong log flash của lần cũ.)
- [x] **3b. Tải động cơ BLDC (PF 0,007, IPK ~43 A, 0,8 A RMS)** (05/12/2026): FW chỉ thấy 13–75 % dòng thật (xung ~1–2 µs, ADC 150 µs/mẫu, LM358 slew 0,3–0,6 V/µs). Không sửa được bằng FW. **Anh chấp nhận sai số với loại tải này.**
- [x] **4. Xem lại ngưỡng** (05/12/2026). **Chốt giữ nguyên** `OUTPUT_DIS_OVERLOAD2` 373 và `overRMSratio`. Với hệ số mới máy cắt đúng thiết kế: 100 % = 3,73 A (~860 VA ở 231 V, ~115 % định mức 750 VA), mức 7 (105 %) = 3,92 A (~905 VA). FW cũ đọc cao 2–5 % nên cắt sớm hơn. `AUTO_DIS_LIGHT_LOAD`, `RMS < 3` không đổi (không tải vẫn = 1).
- [ ] **4b. Thời gian cắt quá tải và bộ đếm** (08/12/2026, nhánh `fix/qua-tai`). Sửa `memset` 7 → 8 bậc, `break` sau khi cắt; `overRMScntMAX` → `{2, 4, 15, 25, 40, 60, 80, 100}` (tối đa 2 s). Test động cơ cửa 7 lần khởi động: không cắt (đỉnh 4,55 A, 60–80 ms). Còn: tải 4,2–4,5 A liên tục phải cắt sau ~1,2–1,6 s; có lưới rồi rút lưới. Chi tiết `Document/kinh_nghiem.md` mục 15.

## Ngắn mạch

- [x] **5. LM358 cắt bán kỳ dương.** **Chốt (05/12/2026): R26 10k → 4,7k** (offset 1,599 V). Test trên board (`tools/curr_peak.py`): mức 0 đo 327–329; động cơ đối xứng ±65 count; cắm adapter AC/DC: đỉnh DƯƠNG 407 count (~3,59 V ra LM358), ÂM 321–328 (chạm 0 V), bảo vệ cắt ở bán kỳ DƯƠNG rồi retry chạy tiếp, adapter vẫn có điện, không chốt lỗi 0x04 (anh chấp nhận, giống code cũ). Test lặp `TEST_DIS_CYCLE` 300 chu kỳ (adapter AC/DC cắm sẵn, mỗi chu kỳ đủ quy trình xả + PWM 5 s, `tools/dis_cycle_test.py`): 300/300 lên PWM, **0 lần DIS_ERR, 0 lần cắt**; đỉnh âm lúc khởi động max 161 (tb 146), dương max 7. Chưa test lỗi 0x07 trên board cũ. FW: `CURR_ZERO_ADC` 327, ngưỡng ngắn mạch xả `{280, 275, 260, 250, 220}` (cũ `{340, 290, 275, 250, 220}`), nạp `{280, 280, 270, 260, 250}` (cũ `{330, 330, 290, 280, 260}`). Biên độ bảo đảm ±287 count (~31,8 A đỉnh) cả hai bán kỳ kể cả khi nóng. FW này CHỈ dùng cho board đã đổi R26. Nạp nhầm cho board cũ: FW tự phát hiện lúc chạy (trung bình cửa sổ 20 ms lệch mức 0 > `CURR_HW_TOL` 60 count liên tiếp 25 cửa sổ) → **lỗi 0x07**: khóa `SYS_DIS_ERR`, tắt PP/PWM/relay, còi kêu 0,64 s / nghỉ 0,64 s liên tục, LED đỏ nháy liên tục; tắt được bằng nút. Chưa test. Cần test: mức 0 ~327 (`curr_diag.py`), hệ số (`curr_calib.py` + PW3335), ngắn mạch cả hai bán kỳ, tải khởi động lớn (tụ, động cơ) không cắt oan. Ghi chú cũ: Datasheet ST: VOH min 3,5 V ở 5 V (3,0 V khi nóng), tức tối đa ~204 count (~102 khi nóng). Ngưỡng 220–340 chỉ bắt được ở bán kỳ âm, phát hiện có thể trễ thêm ~10 ms. Hướng sửa phần cứng: op-amp rail-to-rail cùng chân SO-8, hoặc comparator → INTP0.

## Thời gian, CPU

- [x] **6. Vòng main 1,05–1,58 ms chứ không phải 1 ms.** Sửa kiểu A (05/12/2026): `setTAU0_2flag()` cộng thêm 20 thay vì gán 20 (mốc kế tiếp = mốc trước + 1 ms), bù tối đa 1 vòng khi trễ. Đo trên board (`tools/uart_period.py`, khung 500 vòng): xả không tải / có tải (RMS 385) 1,000–1,003 ms, nạp 1,000 ms. Khởi động xả 5 lần: không lỗi PP (0x05), dù `SYS_DELAY_CHECK_PP` chỉ còn 150 ms sau khi bật PP (cũ ~225 ms). Chưa thử ngắn mạch với nhịp mới (retry 5 ms / 1 s). Nguyên nhân: `setTAU0_2flag()` nạp 1 ms ở *cuối* vòng, nên chu kỳ = 1 ms + thời gian xử lý (0,05 ms khởi động, ~0,16 ms nạp, ~0,55 ms xả). Không phải sai số TAU0. Hậu quả: mọi bộ đếm "ms" trong main (4h không tải, 12h tự xả, `MAX_TIME_DIS`…) chậm 5–58 %. Cần chọn hướng sửa: tính mốc 1 ms kế tiếp từ mốc trước, hoặc chuyển bộ đếm sang dùng `sysClockRun`.
- [x] **7. ISR ADC chiếm ~24 % CPU** (05/12/2026). Khe HV: `LPF()` → macro `LPF_SHIFT` (dịch bit, làm tròn về 0, giống hệt phép chia cũ), `×573/1000` chuyển ra main (`hvRmsUpdate()`, 1 ms/lần), bỏ `HV_data.sum` không dùng. Khe Vbat: `×4971/1000` → `×81445 >> 14` (đúng từng bit với 0–1023). Đo trên board: xả 12,0 → 8,4 µs trung bình (24 % → 16,8 % CPU); max ~29–31 µs (nằm ở khe dòng cuối cửa sổ, còn dư ~40 % so với 50 µs).

## Bộ nhớ, phát hành

- [x] **8. ROM gần đầy** (05/12/2026): tắt `CURR_DIAG` + chuyển `isqrt32`, `currRmsUpdate`, `setTAU0_2flag`, `checkTAU0_2flag` sang `__near` (.text). Còn trống ~935 byte `.textf` + ~295 byte `.text`. Ghi chú cũ: Vùng `.textf` kết thúc ở 0x3FE6, còn ~25 byte. Khoảng 0x1E37–0x1FFF (~457 byte) bị bỏ trống vì `.const`/`.textf` đặt cố định ở 0x2000. Tắt `CURR_DIAG` sẽ dư vài trăm byte; lâu dài nên xem lại cấu hình linker.
- [ ] **9. Đo offset và nhiễu trên 1–2 board khác**, cùng trình tự: bật không lưới → cắm lưới → rút lưới → chạy tải → ngắt tải.
- [x] **10. Phát hành** (08/12/2026): tắt `CURR_DIAG` (kéo theo `CURR_SCOPE`), `FIRMWARE_VER` giữ 922 (anh chốt), kinh nghiệm ghi ở `Document/kinh_nghiem.md` mục 10–14. Bảo vệ ngắn mạch đã test 3 bước (bơm tín hiệu, tải 4,7 Ω, chập thẳng) và chốt.
