# Quản lý phiên bản firmware UPS V9 (AUSDOOR)

Cập nhật: 02/12/2026. MCU: RL78/G14 R5F104AA, toolchain CC-RL V1.12.01.
Repo: `github.com/phamtrieu138/AU_UPS_V9_NEW`.

Cột "Đã đối chiếu" có nghĩa là source đã được build lại bằng CC-RL V1.12.01 và so từng byte với file hex.

---

## 1. Quy ước

### 1.1 Biến thể sản phẩm (`src/r_cg_userdefine.h`)

| Tên hex | `C750` | `D_TYPE` | Ghi chú |
|---|---|---|---|
| `D1000_Vx.y.z(G14).hex` | 1 | 1 | Loại D, công suất 1000 |
| `D2000_Vx.y.z(G14).hex` | 0 | 1 | Loại D, công suất 2000 |
| `P1000_Vx.y.z(G14).hex` | 1 | 0 | Loại P, công suất 1000 |
| `P2000_Vx.y.z(G14).hex` | 0 | 0 | Loại P, công suất 2000 |

- `C750 1` → `OUTPUT_DIS_OVERLOAD2 373`, `OUTPUT_GRID_OVERLOAD 450`, `MAX_TIME_DIS 18000000` (50 h).
- `C750 0` → `OUTPUT_DIS_OVERLOAD2 466`, `OUTPUT_GRID_OVERLOAD 470`, `MAX_TIME_DIS 26640000` (74 h).
- `D_TYPE` chỉ dùng ở `r_main.c` (điều kiện `(D_TYPE == 0) || ...` khi sạc).
- `FIRMWARE_VER`: số phiên bản (ví dụ `920` = V9.2.0). Từ V9.1.5 giá trị này được gửi qua UART (byte 1–2 của khung `dataUartOut`).

### 1.2 Option byte (linker `-user_opt_byte`, địa chỉ 0x000C0–0x000C2)

| Giá trị | Dùng ở | Ý nghĩa |
|---|---|---|
| `EFFFE9` | V9.1.4 | WDT tắt (0x000C0 = `EF`), LVD tắt (0x000C1 = `FF`), HOCO 32 MHz |
| `F5FFE9` | V9.1.5 → V9.1.7 | WDT bật (0x000C0 = `F5`), LVD tắt |
| `F553E9` | `P1000_V9.1.6(G14)(BH).hex` | WDT bật, LVD bật (0x000C1 = `53`) |
| `F533E9` | V9.2.0 | WDT bật, LVD bật (0x000C1 = `33`) |

> Option byte được đặt trong project e2studio (Linker → Device → User option byte), **không nằm trong `src/`**. Cùng một source nhưng khác option byte thì ra hex khác nhau.

### 1.3 Tên tag và nhánh

- Tag: `v9.x.y` (chữ thường). Nhánh: `V9.x.y` (chữ hoa).
- Trên Windows git sẽ báo `refname is ambiguous`, vô hại vì cả hai trỏ cùng một commit.

---

## 2. Bảng tổng hợp phiên bản

| Phiên bản | HW tương thích | Ngày | `FIRMWARE_VER` | Code nằm ở đâu | File hex | Đã đối chiếu |
|---|---|---|---|---|---|---|
| V9.0.2 | | 05/10/2022 | 902 | tag `v9.0.2` (`12725e4`) | không còn | – |
| V9.0.3 | | 10/10/2022 | 903 | tag `v9.0.3` (`7ca9519`), nhánh `FW-for-HW9.0.3` | không còn | – |
| V9.0.4 | | 12/11/2022 | 904 | tag `v9.0.4` (`aaba1f9`), nhánh `sua_loi_tu_tat` | không còn | – |
| V9.0.4 (fix DIS_ERR) | | 26/09/2023 | 904 | nhánh `sua_loi_ko_tat_dc_DIS_ERR` (`29d5ed7`) | không còn | – |
| V9.1.0 | | 26/09/2023 | 910 | tag `v9.1.0` (`08904e2`) | không còn | – |
| V9.1.4 | | 04/11/2025 | 910 ⚠ | tag `v9.1.4` (`ccf25a2`), nhánh `V9.1.4` | `FC750_V9/project/project/HardwareDebug/{D,P}{1000,2000}_V9.1.4(G14).hex` | ✅ khớp, với option byte `EFFFE9` |
| V9.1.5 | | 14/11/2025 | 915 | tag `v9.1.5` (`a326c0a`) | `{D,P}{1000,2000}_V9.1.5(G14).hex` (06/11/2025) | ✅ khớp cả 4 file, option byte `F5FFE9` |
| V9.1.5.1 (tăng Vout) | | 15/06/2026 | 915 | **không có trong git**; = `92fb6c7` + `HVflt * 551` | `P1000_V9.1.5.1(G14)_VOUTTANG.hex` | ⚠ khớp `92fb6c7` trừ 1 byte (hệ số HV 573 → 551) |
| V9.1.6 | | 17/01/2026 | 916 | **không có trong git**; thư mục `AU_UPS_V9_NEW/` | `{D,P}{1000,2000}_V9.1.6(G14).hex` | ⚠ lệch 1 byte so với thư mục `AU_UPS_V9_NEW/` (`iterations <= 100` thay vì `<= 40`) |
| V9.1.6 (BH) | | 05/10/2026 | 916 | **không có trong git**; thư mục `AU_UPS_V9_NEW_9.1.6/` | `P1000_V9.1.6(G14)(BH V1).hex`, `P1000_V9.1.6(G14)(BH).hex` | ✅ BH V1 khớp (`F5FFE9`); BH khớp nhưng option byte là `F553E9` |
| V9.1.7 | | 09/10/2026 | 916 ⚠ | **không có trong git**; thư mục `AU_UPS_V9_NEW_9.1.7/` | chỉ có `FC750_V9.hex` (P1000) | ✅ khớp với `C750 1, D_TYPE 0` |
| **V9.2.0** | **HW V9.2.0, HW V9.2.1** | 06/06/2026 (hex), 23/11/2026 (commit) | 920 | tag `v9.2.0` (`0082c6b`), nhánh `V9.2.0` | `{D,P}{1000,2000}_V9.2.0(G14).hex` | ✅ D1000/D2000 khớp; ⚠ P1000/P2000 lệch 6 byte (xem mục 5) |
| 9.2.0 (PC), đang phát triển | | 26/06/2026 | 920 ⚠ | **không có trong git**; thư mục `AU_UPS_V9_NEW_9.2.0(PC)/` | `FC750_V9.hex` (D1000) | ✅ khớp |
| **V9.2.1** | **HW V9.2.0, HW V9.2.1** | 23/11/2026 | 921 | tag `v9.2.1` (`659922d`), nhánh `V9.2.1`, `master` | `{D,P}{1000,2000}_V9.2.1(G14).hex` (23/11/2026) | ✅ khớp cả 4 file, option byte `F533E9` (đối chiếu 02/12/2026) |

⚠ ở cột `FIRMWARE_VER` nghĩa là số này chưa được tăng dù code đã đổi.

Cột "HW tương thích" để trống nghĩa là chưa ghi nhận. FW V9.2.0 và V9.2.1 **chỉ** dùng được cho HW V9.2.0 và HW V9.2.1 (sơ đồ chân LED/24V mới, xem mục V9.2.0).

---

## 3. Nội dung từng phiên bản

### V9.0.2 → V9.0.3 (10/10/2022): HW 9.0.3
- Đổi chân: `SD_PP` P3.0 → **P1.6**, `PB` P6.1 → **P3.0**. Bỏ kênh TAU0 CH1 khỏi PWM.
- Đã test OK trên EMAX (nhánh `FW-for-HW9.0.3`).

### V9.0.3 → V9.0.4 (12/11/2022): sửa lỗi tự tắt
- Gọi `setPowerMCU_ON()` ở các trạng thái `SYS_DIS`, `SYS_AUTO_DIS`, `SYS_DIS_ERR`, `SYS_CHARGE_ERR` và khi sạc.

### Nhánh `sua_loi_ko_tat_dc_DIS_ERR` (26/09/2023)
- Thêm điều kiện: khi `sysDis.released == TRUE` và nhấn nút thì chuyển sang `SYS_STOP` (trước đó ở `DIS_ERR` không tắt được).
- Nhận dữ liệu UART: gọi `uartReceiveHandle()` trong ngắt RX.
- `OUTPUT_DIS_OVERLOAD2` (C750) 330 → 430.

### V9.1.0 (26/09/2023)
- Viết lại phần lớn `r_cg_adc_user.c` và `r_cg_pfdl.c` (khoảng 900 dòng).
- `OUTPUT_DIS_OVERLOAD2 325`, `OUTPUT_GRID_OVERLOAD 650`. Bỏ các define `DF_*`, `TIME_A_DAY`, `ENABLE_*`.

### V9.1.0 → V9.1.4 (04/11/2025): port sang project mới
- Bỏ hẳn data flash (`r_cg_pfdl.c/.h`).
- Hệ số đo HV `HVflt * 528` → **573**.
- Còi báo lỗi: mỗi `errCode` kêu số tiếng khác nhau (`buzzCntMax` 50/70/90/110/130).
- `OUTPUT_GRID_OVERLOAD` 650 → 450, `MAX_TIME_DIS` 20000000 → 18000000.
- ⚠ `FIRMWARE_VER` vẫn là 910.

### V9.1.5 (14/11/2025)
- **Bật Watchdog** (thêm `r_cg_wdt.*`, gọi `R_WDT_Restart()` trong vòng lặp chính), option byte `EF` → `F5`.
- Giới hạn vòng lặp tính căn bậc hai dòng ra: `iterations <= 40`.

### V9.1.5 → `92fb6c7` "đã thêm code test L1" (21/11/2025)
- Khung UART gửi ra đổi thành: `[1..2] FIRMWARE_VER`, `[3..4] Vbat`, `[5..6] HV`, `[7..8] dòng ra`, `[9..10] errCode` (11 byte, trước là 17 byte). Chu kỳ `demUart < 500`.
- **Baud UART0**: `SDR00 = 0xCE00, FCLK/8` (~19200) → `SDR00 = 0x8800, FCLK/1` (~230400).

### V9.1.5.1 "tăng Vout" (15/06/2026)
- Bằng `92fb6c7` + hệ số `HVflt * 573` → **551** (MCU đo HV thấp hơn nên điều chỉnh Vout lên cao hơn).
- Hiện thư mục `AU_UPS_V9_NEW_9.1.5.1(tang Vout)/` đã bị sửa thêm (`FIRMWARE_VER 916`, `shortCntMAXDIS {3,6,9,15}`) sau khi xuất hex này.

### V9.1.6 (17/01/2026)
- `FIRMWARE_VER 916`.
- Nhận lệnh UART `AA BB CC DD EE` → `timeOfChargeState = 0` (dùng để test). Khung UART thêm 2 byte `timeOfChargeState` (13 byte).
- Tính dòng ra: thêm hệ số bù `guess * 115 / 10`, `iterations <= 100`.
- `OUTPUT_DIS_OVERLOAD2`: C750 325 → **373**, loại 2000 405 → **466**.

### V9.1.6 (BH) (05/10/2026)
- Bằng V9.1.6, chỉ khác: bảo vệ ngắn mạch chậm hơn, `shortCntMAX`, `shortCntMAXDIS` `{1,2,3,5}` → `{3,6,9,15}`.
- `(BH)` dùng option byte `F553E9` (bật LVD); `(BH V1)` dùng `F5FFE9`.

### V9.1.7 (09/10/2026)
- Bảo vệ ngắn mạch thêm mức thứ 5 (`SHORT_LEVEL_NUM 5`):
  `currentADCMAXDIS {340,290,275,250,220}`, `shortCntMAX(DIS) {2,4,6,8,12}`,
  `currentADCMAXCHARGE {330,330,290,280,260}`, `shortCntMAXCHARGE {3,3,6,9,15}`.
- Khi ngắn mạch: tắt PWM ngay trong ngắt ADC (`TRDOER1 = 0xFF`, kéo các chân P1.2/1.3/1.5/1.7, `SD_PP = 0`). Trong `main` ép `PPcontrol`/`PWMcontrol` về `FALSE` khi `outputShortFlag`.
- ⚠ `FIRMWARE_VER` vẫn là 916.

### V9.2.0 (hex 06/06/2026)
- **HW tương thích: HW V9.2.0, HW V9.2.1.**
- `FIRMWARE_VER 920`.
- **Đổi sơ đồ chân (phần cứng mới):**

  | Tín hiệu | ≤ V9.1.7 | V9.2.0 |
  |---|---|---|
  | `LED_GREEN` (D2) | P0.0 | **P0.1** |
  | `LED_YELLOW` (D1) | P0.1 | **P1.4** |
  | `LED_RED` (D0) | P1.0 | P1.0 |
  | `ON_24V_MCU` | P4.0 | **P0.0** |

  → **Hex V9.2.0 và hex ≤ V9.1.7 không dùng lẫn cho nhau được** giữa hai loại board.
- Option byte `F533E9` (bật LVD).
- Các phần còn lại giữ nguyên như V9.1.6 phát hành: `guess * 115 / 10`, `iterations <= 100`, UART 0x8800, lệnh `AA BB CC DD EE`, ngắn mạch `{1,2,3,5}` (không lấy thay đổi của V9.1.6 BH và V9.1.7).

### 9.2.0 (PC), đang phát triển (26/06/2026, chưa phát hành)
- Hệ số HV `HVflt * 573` → **560**. `shortCntMAXDIS {3,5,7,10}`.
- Giới hạn `out_curr_data.sum <= 25000`. `underBattVolCnt < 2000`.
- Bỏ các buffer debug (`vbattRMSsave`, `currentRMSsave`...), thêm `volatile`, sửa `memset(overRMScnt, 0, sizeof(...))`, thêm `break` còn thiếu trong `switch`.
- Khởi tạo lại P4.0 làm output.

### V9.2.1 (23/11/2026)
- **HW tương thích: HW V9.2.0, HW V9.2.1.**
- `FIRMWARE_VER 921`. Option byte `F533E9` (giống V9.2.0).
- Dựa trên V9.2.0, **chỉ** port thêm bảo vệ ngắn mạch của V9.1.7 (không lấy thay đổi của 9.2.0 PC):
  - `SHORT_LEVEL_NUM 5`: `currentADCMAXDIS {340,290,275,250,220}`, `shortCntMAX(DIS) {2,4,6,8,12}`,
    `currentADCMAXCHARGE {330,330,290,280,260}`, `shortCntMAXCHARGE {3,3,6,9,15}`.
  - Khi ngắn mạch: tắt PWM ngay trong ngắt ADC (`TRDOER1 = 0xFF`, kéo P1.2/1.3/1.5/1.7, `SD_PP = 0`); trong `main` ép `PPcontrol`/`PWMcontrol` về `FALSE` khi `outputShortFlag`, đồng thời xoá `sysDis.PPflag`/`sysDis.PWMflag`.
- Đã push `master` và tag `v9.2.1` lên GitHub (02/12/2026). Chưa có GitHub Release.
- Các rủi ro tìm thấy khi rà soát FW (`Document/V9.2.1_ra_soat_FW.pdf`) **để sang phiên bản sau**, không sửa trong 9.2.1.

---

## 4. Thông số chính qua các phiên bản

| Thông số | 9.1.4 | 9.1.5 | 9.1.5.1 | 9.1.6 | 9.1.6 BH | 9.1.7 | **9.2.0** | 9.2.0 PC | **9.2.1** |
|---|---|---|---|---|---|---|---|---|---|
| HW tương thích | | | | | | | HW 9.2.0, 9.2.1 | | HW 9.2.0, 9.2.1 |
| `FIRMWARE_VER` | 910 | 915 | 915 | 916 | 916 | 916 | 920 | 920 | 921 |
| Option byte | EFFFE9 | F5FFE9 | F5FFE9 | F5FFE9 | F5FFE9 / F553E9 | F5FFE9 | F533E9 | F533E9 | F533E9 |
| Watchdog | tắt | bật | bật | bật | bật | bật | bật | bật | bật |
| `HVflt *` | 573 | 573 | **551** | 573 | 573 | 573 | 573 | **560** | 573 |
| Căn bậc hai `iterations <=` | ∞ | 40 | 40 | 100 | 100 | 100 | 100 | 100 | 100 |
| Bù dòng `*115/10` | – | – | – | có | có | có | có | có | có |
| Số mức ngắn mạch | 4 | 4 | 4 | 4 | 4 | **5** | 4 | 4 | **5** |
| `shortCntMAXDIS` | 1,2,3,5 | 1,2,3,5 | 1,2,3,5 | 1,2,3,5 | 3,6,9,15 | 2,4,6,8,12 | 1,2,3,5 | 3,5,7,10 | 2,4,6,8,12 |
| Tắt PWM ngay trong ngắt ADC khi ngắn mạch | – | – | – | – | – | có | – | – | có |
| `OUTPUT_DIS_OVERLOAD2` (1000/2000) | 325/405 | 325/405 | 325/405 | 373/466 | 373/466 | 373/466 | 373/466 | 373/466 | 373/466 |
| Baud UART0 | ~19200 | ~19200 | ~230400 | ~230400 | ~230400 | ~230400 | ~230400 | ~230400 | ~230400 |
| Khung UART (byte) | 17 | 17 | 11 | 13 | 13 | 13 | 13 | 13 | 13 |
| Sơ đồ chân LED/24V | cũ | cũ | cũ | cũ | cũ | cũ | **mới** | mới | mới |

---

## 5. Các điểm cần chú ý

1. **P1000/P2000_V9.2.0(G14).hex lệch 6 byte so với tag `v9.2.0`.** Hai file này build ngày 02/06/2026, khi `D1`/`D2` trong `r_cg_port.h` vẫn trỏ P0.1/P0.0 (D2 trùng chân `ON_24V_MCU`). Byte lệch chỉ nằm trong hàm `LED_D_UPDATE()`, mà hàm này **không được gọi ở đâu** nên chạy thực tế giống nhau. Nếu muốn bộ hex đồng bộ thì build lại P từ tag `v9.2.0`.
2. **V9.1.5.1, V9.1.6, V9.1.6 BH, V9.1.7 không có trong git.** Code chỉ nằm trong các thư mục trên máy và có thư mục đã bị sửa sau khi xuất hex. Nên commit từng bản thành nhánh hoặc tag để giữ lại.
3. **Hex V9.1.6 (17/01/2026) không khớp tuyệt đối với source nào còn lại.** Gần nhất là thư mục `AU_UPS_V9_NEW/`, chỉ lệch 1 byte: hex có `iterations <= 100`, còn thư mục hiện ghi `<= 40`.
4. **Nhánh `origin/V9.1.6` có commit `5455a97` "thu nghiem" (16/12/2025)**: đưa baud UART về 0xCE00 (~19200) và đặt `C750 1`. Commit này **không** có trong V9.2.0.
5. **Option byte không nằm trong `src/`**: khi phát hành phải ghi lại option byte cùng với hex (xem mục 1.2).
6. `FIRMWARE_VER` không được tăng ở V9.1.4 (vẫn 910) và V9.1.7 (vẫn 916), nên đọc qua UART không phân biệt được với bản trước.
7. Thư mục `AU_UPS_V9_NEW - NG/` chứa các bản test ngày 06/12/2025 (`VPP_280V`, `Vbat_2040`, `bve_quadong_muon`, `bve_quadong_som`, `fw_914`, `fw_testmodeFail`, `out_curr_205`). Tất cả là biến thể P1000 dựa trên code V9.1.6 với vài hằng số thay đổi, **không dùng cho sản xuất**.
8. `STD1800_V9.1.5_TANGDONGCHAYCOLUOI.hex` và `EMC750_V9.1.5.hex` là sản phẩm khác (STD1800, EMAX 750) và không khớp với source nào trong repo này.

---

## 6. Quy trình phát hành đề xuất

1. Tăng `FIRMWARE_VER` trong `src/r_cg_userdefine.h`.
2. Build đủ 4 biến thể (`C750` × `D_TYPE`) **từ cùng một source**, đổi tên theo mục 1.1, ghi option byte đang dùng.
3. Commit source, tạo nhánh `V9.x.y` và tag `v9.x.y` trên đúng commit đó, rồi push.
4. Đính kèm 4 file hex vào GitHub Release của tag (hex đang bị `.gitignore` bỏ qua).
5. Cập nhật file này: thêm một dòng ở mục 2, một mục ở phần 3 và một cột ở mục 4.
