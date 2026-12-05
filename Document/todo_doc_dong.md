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

## Ngắn mạch

- [ ] **5. LM358 cắt bán kỳ dương.** Datasheet ST: VOH min 3,5 V ở 5 V (3,0 V khi nóng), tức tối đa ~204 count (~102 khi nóng). Ngưỡng 220–340 chỉ bắt được ở bán kỳ âm, phát hiện có thể trễ thêm ~10 ms. Hướng sửa phần cứng: op-amp rail-to-rail cùng chân SO-8, hoặc comparator → INTP0.

## Thời gian, CPU

- [ ] **6. Vòng main 1,05–1,58 ms chứ không phải 1 ms.** Nguyên nhân: `setTAU0_2flag()` nạp 1 ms ở *cuối* vòng, nên chu kỳ = 1 ms + thời gian xử lý (0,05 ms khởi động, ~0,16 ms nạp, ~0,55 ms xả). Không phải sai số TAU0. Hậu quả: mọi bộ đếm "ms" trong main (4h không tải, 12h tự xả, `MAX_TIME_DIS`…) chậm 5–58 %. Cần chọn hướng sửa: tính mốc 1 ms kế tiếp từ mốc trước, hoặc chuyển bộ đếm sang dùng `sysClockRun`.
- [ ] **7. ISR ADC chiếm ~24 % CPU** (trung bình 12 µs / 50 µs). Phần nặng nhất là khe HV (`LPF` có phép chia 32-bit, `×573/1000`).

## Bộ nhớ, phát hành

- [ ] **8. ROM gần đầy.** Vùng `.textf` kết thúc ở 0x3FE6, còn ~25 byte. Khoảng 0x1E37–0x1FFF (~457 byte) bị bỏ trống vì `.const`/`.textf` đặt cố định ở 0x2000. Tắt `CURR_DIAG` sẽ dư vài trăm byte; lâu dài nên xem lại cấu hình linker.
- [ ] **9. Đo offset và nhiễu trên 1–2 board khác**, cùng trình tự: bật không lưới → cắm lưới → rút lưới → chạy tải → ngắt tải.
- [ ] **10. Phát hành:** tắt `CURR_DIAG`, tăng `FIRMWARE_VER` lên 923, ghi `Document/kinh_nghiem.md`, commit.
