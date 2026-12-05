# Kinh nghiệm: nạp ắc quy VRLA, UPS V9 C750 (FW 922)

Đơn vị điện áp trong code: 10 mV cho cả bộ 24V (2730 = 27,30V).
Ngày test: 2026-12-04, trên board có nguồn lưới. Dữ liệu và log nằm trong `Document/` và `Document/abs_sweep/`.

## 1. Thông số nạp chốt theo datasheet ắc quy

- **Datasheet (ở 25°C):**
  - Float: 13,5–13,8V/bình, bù −3 mV/°C/cell.
  - Cycle: 14,4–15,0V/bình, bù −5 mV/°C/cell.
  - Dòng nạp tối đa 2,7A. Mạch nạp chỉ tối đa 1A nên đạt.
- **Cách đọc datasheet:** dải điện áp là mức đặt ở 25°C. Khi nhiệt độ khác 25°C thì dịch cả dải theo hệ số. Không kẹp cứng điện áp trong dải, vì kẹp cứng thì bù nhiệt mất tác dụng khi trên khoảng 30°C.
- **Giá trị chốt:**
  - Mốc 25°C (`TCOMP_REF_X10 250`).
  - Float `VFLOAT_25C 2730`, hệ số 3,6/°C.
  - Hấp thụ `VABS_25C 2900`, hệ số 6,0/°C.
  - Kẹp nhiệt độ trong 10–40°C.
  - Dải kết quả: float 2676–2784, hấp thụ 2810–2990.
- **Ngưỡng nạp lại từ bulk:** dùng `Vfloat(T) − 80`, không dùng 2650 cố định.
  - Lý do: ở 40°C float chỉ còn 2676. Nếu ngưỡng là 2650 thì 2 mức chỉ cách nhau 26 count, dễ bị nạp lại oan và hấp thụ 4 giờ đúng lúc bình đang nóng.
- **Bỏ mức hấp thụ "nóng" riêng (2880).** Hệ số −6,0/°C đã tự hạ áp đủ khi nóng.

## 2. Cảm biến nhiệt trong MCU (ADS = 0x80)

- Đọc được ở chế độ ADC hiện có (`LOWVOLTAGE_1`, tham chiếu VDD).
- Chỉ đo khi `SYS_CHARGE`, dùng khe ADC của HV. Ở các state khác `TempADC = 0` và T = 30,0 (giá trị mặc định). Đây là hành vi đúng, không phải lỗi: lần đầu test thấy 0 là do board đang xả.
- Ở khoảng 27,5°C đọc được ADC×16 = 3409 (ADC ≈ 213). Người dùng so với nhiệt kế: **sai lệch trong khoảng 1°C**. Chưa cần chỉnh `TEMP_ADC25`.
- Khi nạp code bằng nguồn 3,3V của E2 Lite thì không đọc nhiệt được: 1,05V/3,3V cho ADC ≈ 326, nằm ngoài khoảng hợp lệ 120–300. Phải chạy ở 5V.

## 3. Kết quả test float và hấp thụ theo nhiệt độ giả lập

Nhiệt độ giả lập gửi qua UART: `AA BB CC DD E1 <T>`.

**Float:** Vrms đo được trùng đúng điểm đặt. Người dùng đo đồng hồ ở cực bình, khớp các mức 25/30/35/40/45/20/15°C.

| T (°C) | 45 | 40 | 35 | 30 | 25 | 20 | 15 | 10 | 5 |
|---|---|---|---|---|---|---|---|---|---|
| Vset | 2676 | 2676 | 2694 | 2712 | 2730 | 2748 | 2766 | 2784 | 2784 |
| TDR03 | 364 | 365 | 342 | 321 | 303 | 277 | 254 | 235 | 235 |

**Hấp thụ:**

| T (°C) | 45 | 40 | 35 | 30 | 25 | 20 | 15 | 10 | 5 |
|---|---|---|---|---|---|---|---|---|---|
| Vset | 2810 | 2810 | 2840 | 2870 | 2900 | 2930 | 2960 | 2990 | 2990 |
| TDR03 | 207 | 208 | 172 | 137 | 101 | 65 | 36 | 15 | 15 |

- Kẹp nhiệt độ ở 2 đầu (45 → 40, 5 → 10) đúng.
- TDR03 giảm đều khi điểm đặt tăng, khoảng 0,87 count áp trên 1 count TDR03. Mạch nạp vẫn còn khả năng điều chỉnh tới 2990 (TDR03 = 15).

**Chất lượng áp float** (thu 1 kHz, 20 s mỗi mức):
- Vrms đứng yên tuyệt đối (p-p = 0).
- Áp tức thời chỉ nhảy giữa 2 mức ADC liền nhau. 1 count ≈ 50 mV ở cả bộ, tức gợn < 50 mV ở dải dưới 500 Hz.
- Gợn tần số PWM của mạch nạp phải đo bằng oscilloscope, ADC không thấy được.

## 4. PI nạp: đổi hệ số từ 1/2, 1/6 sang 1/8, 1/12

Công thức: `duty = err/PI_KP_DIV + Iacc/PI_KI_DIV`, chạy mỗi 100 ms. Khâu I kẹp trong `[0, 0x320 × KI_DIV]`.

- **Hệ số cũ 2/6 tự dao động ở 2990 (29,9V):**
  - Tần số 4,5 Hz. TDR03 nhảy giữa 0 và 24, Vrms 2965–3017 (p-p 0,5V), có lúc vượt 30V.
  - Khi đổi bước lên 2990 có vọt tới 30,24V.
  - **Nguyên nhân:** gần TDR03 = 0, độ nhạy của áp theo TDR03 tăng khoảng 2,4 lần (từ 0,87 lên khoảng 2 count/count). Với Kp = 1/2 vòng điều khiển mất ổn định.
  - Boost 30V của bản cũ chắc cũng bị dao động như vậy, chỉ là chưa từng đo.
- **Dò hệ số** (bước 2900 → 2990):

| Kp | Ki | Lên áp | Áp max | Dao động |
|---|---|---|---|---|
| 1/2 | 1/6 | 1,4 s | 3024 | 52, tần số 4,5 Hz |
| 1/4 | 1/6 | 2,0 s | 2994 | 0 |
| 1/4 | 1/12 | 3,5 s | 2994 | 0 |
| **1/8** | **1/12** | **3,1 s** | **2991** | **0** |
| 1/8 | 1/24 | 6,0 s | 2993 | 0 |
| 1/16 | 1/24 | 6,3 s | 2994 | 0 |

- **Chọn 8/12** (`PI_KP_DIV 8`, `PI_KI_DIV 12`). Kp nhỏ hơn mức bắt đầu dao động 4 lần, để dư cho bình khác, bình già hoặc nhiệt độ khác.
- Kiểm lại 18 mức (9 hấp thụ + 9 float, mỗi mức 2 phút): Vrms đúng điểm đặt, p-p 0–4, bám trong 2–8 s, vọt ≤ 4.

## 5. Vào nạp và ramp điện áp đặt

- **Vào `SYS_CHARGE` bắt buộc phải nạp max** (`chargePIreset()`: khâu I = 0, TDR03 = 0). **Nếu không, mạch nạp không khởi động được.**
  - Đã thử "khởi động mềm" (TDR03 = 0x320 lúc vào nạp): mạch nạp không lên, áp ở điểm đo rơi 27,3V → 22,7V trong 0,3 s, PI phải mất khoảng 15 s mới kéo lên lại.
  - **Đã bỏ cách này, không dùng lại.**
- **Vọt áp lúc vào nạp: chấp nhận, giữ như code gốc** (quyết định ngày 2026-12-04).
  - Đo trên bàn test: vào nạp ở float thì đỉnh 30,5V, sau khoảng 10 s về 27,3V. Vào nạp ở hấp thụ thì đỉnh 30,3V, giữ khoảng 30,1V trong 3 s, sau khoảng 8 s về 29,0V. Lần đầu (PI chưa ramp) đo được 27,1V → 30,77V trong 60 ms.
  - Lý do áp giữ cao vài giây: điểm bắt đầu ramp lấy Vbat ở bước PI đầu tiên, lúc áp đã vọt. Nếu sau này muốn giảm thì có 2 cách:
    - lấy Vbat ngay lúc `chargePIreset()`, trước khi áp vọt;
    - thêm chặn quá áp nhanh, chạy mỗi 1 ms.
  - Trên bàn test, áp ở điểm đo thay đổi khoảng 1V trong 100 ms khi đổi TDR03, nhanh bất thường so với một bình thật nối chắc. Nên kiểm tra lại cách nối bình khi test.
- **Bulk (`chargeState = 0`) luôn có TDR03 = 0.**
- **Ramp điểm đặt:** `VSET_RAMP_STEP 1`, tức 10 mV mỗi 100 ms = 0,1V/s. Áp dụng cho mọi thay đổi điểm đặt (chuyển state, bù nhiệt). Ramp bắt đầu từ Vbat khi vào nạp hoặc khi ra khỏi bulk.
- **Không reset PI khi chuyển state.** Trước đây reset khâu I = 0 khi chuyển float → hấp thụ thì đo được vọt 30,77V. Bây giờ ramp đảm nhận việc chuyển.
- **Kết quả test ramp:**

| Bước | Ramp tới đích | Vrms tới đích | Vọt |
|---|---|---|---|
| float → hấp thụ 2730 → 2900 | 20 s | 21 s | 0 |
| T 25 → 10 ở hấp thụ, 2900 → 2990 | 10,8 s | 11,5 s | 4 |
| hấp thụ → float 2990 → 2784 | 24 s | 26 s | 1 |
| T 10 → 25 ở float, 2784 → 2730 | 6,5 s | 8,5 s | 3 |

  Vrms bám theo ramp với sai lệch 1–17 count. Chuyển state không còn vọt.

## 6. Ghi chú khi test

- **Lệnh UART test** (chỉ có khi bật `TEMP_TEST_OVERRIDE` / `TEST_FORCE_FLOAT`; bản phát hành phải tắt cả 2, cùng với `UART_FAST_VBAT`):
  - `E1 <T>`: giả lập nhiệt độ.
  - `E2 <n>`: ép `chargeState` (n > 2 = chạy bình thường).
  - `E3 <n>`: Kp = 1/n.
  - `E4 <n>`: Ki = 1/n. Đổi E3/E4 sẽ gọi `chargePIreset()`, nên dùng được để giả lập lúc vào `SYS_CHARGE` (nạp max rồi ramp).
- **Rút lưới thì MCU bị reset,** mất mọi lệnh test đã gửi. Board quay về float theo nhiệt độ cảm biến thật. Script test phải gửi lại lệnh định kỳ.
- **Driver USB-UART giữ lại dữ liệu cũ** sau `reset_input_buffer()`. Phải đọc bỏ khoảng 1,5 s đầu, nếu không sẽ thấy "vọt áp" giả.
- Khung nhanh 1 kHz (`UART_FAST_VBAT`) chiếm khoảng 70–87% băng thông 115200. Khung trước chưa gửi xong thì bỏ khung sau.
- UART vốn đã chạy 115200: `SDR = 0x8800`, hệ số chia 68, tức 115 942 baud, lệch +0,6%.
- `rfp-cli -a` xóa luôn data flash. Lưu ý điều này khi dùng chung với tính năng log flash (`r_log.c`).
- Có nhiều phiên Claude cùng sửa một thư mục code. Trước khi build và nạp, phải kiểm tra `git status` và các file lạ.

## 7. Lọc chậm nhiệt độ cho bù nhiệt, khoảng trễ, test mode cố định 27,3V (2026-12-05)

- **Lý do:** cảm biến nằm trong MCU nên đo nhiệt của board, không phải của bình. Ở 27,1°C, áp float đo được 27,15V trong khi điểm đặt là 27,23V. Sai lệch chủ yếu do nhiệt độ đo lệch với nhiệt thật, mức này chấp nhận được. Bộ lọc cũ (IIR 1/16, khoảng 10 s) làm điểm đặt chạy theo những đợt nóng ngắn của board, trong khi bình cần hàng giờ mới đổi nhiệt.
- **Đã sửa:**
  - Thêm bộ lọc chậm `tempSlow` (IIR 1/2048, `TEMP_SLOW_SHIFT 11`). Mẫu cách nhau 0,6 s nên hằng số thời gian khoảng 20 phút. Bộ lọc này chỉ dùng cho bù nhiệt. Bộ lọc 10 s cũ vẫn giữ cho UART và log.
  - `battTempCompX10()` có khoảng trễ 0,3°C (`TEMP_COMP_HYST_X10 3`) để chống nhảy qua lại 1 bậc 10 mV ở biên làm tròn. 1 bậc điểm đặt float ứng với khoảng 0,28°C.
  - Nhiệt độ giả lập bằng UART `E1` vẫn áp dụng ngay, không qua lọc và khoảng trễ.
  - Vẫn tính điểm đặt mỗi vòng main. Đã có lọc chậm thì không cần thêm chu kỳ cập nhật 1 phút.
- **Test mode** (`timeOfChargeState == 0`, tức P1.0 = 0 lúc khởi động hoặc lệnh UART `AA BB CC DD EE`): `vFloatSet()` trả về 2730 cố định, không bù nhiệt. Ngưỡng nạp lại vì vậy cũng cố định ở 2650.
- **Kết quả test:**
  - Lệnh `EE`: điểm đặt đứng ở 2730, Vbat.RMS ổn định ở 2729,6 sau khoảng 15 s.
  - Test mode bằng P1.0: OK.
  - Lọc chậm với nhiệt độ thật (hơ nóng ngắn, làm nóng lâu, khởi động lúc nguội): OK.
  - Khoảng trễ (để float vài giờ, điểm đặt không nhảy qua lại): OK.
- **Nạp code:**
  - Chỉ nạp vùng code flash để giữ log: `rfp-cli -d RL78 -t e2l -range 0x0,0x3FFF -a -file FC750_V9.hex`.
  - Từ 2026-12-05 nạp mặc định bằng nguồn 3,3V của E2 Lite (`-vo 3.3`), xem mục 8.3. Thiếu `-vo` mà board không có nguồn thì báo `E3000207`.
- **Khung UART nhanh** (`UART_FAST_VBAT`): checksum là tổng 8 byte dữ liệu, không tính byte `0xAA` đầu khung.

## 8. Log lỗi: LVD khi tắt bằng nút, phân biệt mất ắc quy với chập (2026-12-05)

### 8.1. Reset LVD khi tắt bằng nút không phải lỗi
- **Hiện tượng:** mỗi lần tắt máy bằng nút, lần bật sau log lại cộng bộ đếm LVD và ghi bản "KHỞI ĐỘNG BẤT THƯỜNG – LVD".
- **Nguyên nhân:** ở `SYS_OFF`, firmware gọi `clearPowerMCU_ON()` rồi 5V của MCU tụt từ từ, nên chắc chắn có reset LVD. Nếu VDD chưa xuống dưới mức POR thì bit LVIRF trong `RESF` vẫn còn khi bật lại.
- **Đã sửa (`r_log.c`):**
  - Thêm dấu `logOffMark` nằm trong RAM không khởi tạo (`LOG_NOINIT`, cùng chỗ với `logResf`). Ở `SYS_OFF` thì đặt `logOffMark = LOG_OFF_MAGIC` (0x0FF5).
  - Khi khởi động, nếu `RESF == 0x01` (chỉ có LVD) và còn dấu thì coi như bật nguồn bình thường: không cộng bộ đếm, không ghi bản. Nếu có thêm WDT hay lệnh lạ thì vẫn ghi.
  - Dấu được giữ qua `SYS_STARTUP` và `SYS_INIT`, vì khi 5V đang tụt MCU có thể reset LVD vài lần. Vào trạng thái chạy thật (nạp, xả…) thì dấu bị xóa, nên sụt nguồn thật sau đó vẫn được ghi.
  - Dấu đọc được là đáng tin: LVIRF = 1 nghĩa là VDD chưa xuống dưới POR nên RAM vẫn giữ. Còn nếu đã xuống dưới POR thì `RESF` tự về 0.
- **Test PC** (`tools/test_log`, kịch bản `offlvd`, `offwdt`, `bootlvd`): OK.
- **Test trên board:** bật/tắt bằng nút nhiều lần thì không còn bản ghi LVD. Rút ắc quy khi đang xả thì vẫn ghi LVD đúng.

### 8.2. Phân biệt mất ắc quy với chập PP / cầu H
- **Chỉ dựa vào "Vbat tụt" là chưa đủ:** chập PP hay chập cầu H cũng kéo Vbat xuống. Phải xét **Vbat so với dòng**:

| | Chập cầu H / PP | Mất bình (rút, đứt dây, đứt cầu chì) |
|---|---|---|
| Dòng lúc Vbat thấp | Rất lớn | Gần 0 |
| Vbat thấp nhất | Khoảng 20–23V, bình vẫn còn | Dưới 18V, về gần 0 (tụ xả hết) |
| Sau khi bảo vệ ngắt | Vbat hồi lại khoảng 25–26V | Không hồi |
| HV khi PP chập | Gần 0 | Có thể vẫn còn, do tụ giữ |

- **Log mẫu khi rút ắc quy ngay lúc bắt đầu xả** (`tools/logs/ups_log_20261205_100328.bin`, bản #8–#10):
  - **Phiên xả:** Vbat lúc bắt đầu 26,56V. Sau khi bật PP Vbat chỉ còn 22V, tụt xuống 18,00V (mức sàn) sau 100 ms. HV đứng ở khoảng 166V, không lên được 250V.
  - **Lỗi ắc quy yếu 0x03:** Vbat 7,42V trong khi RMS 0,01A.
  - **Khởi động:** reset do LVD, phiên xả chưa đóng.
- **Mã Vbat 1 byte có sàn 18V** (`logVbCode`). Đường cong Vbat sau khi bật PP và Vbat 16 chu kỳ không biểu diễn được dưới 18V. Giá trị thật nằm ở trường Vbat 16 bit của bản lỗi.
- **Luật nhận định trong `tools/ups_log.py`:**
  1. **Mất ắc quy** khi gặp một trong hai dấu hiệu:
     - lỗi 0x03 mà Vbat < 15V và RMS < 0,5A (`LOST_VBAT`, `LOST_RMS`);
     - trong phiên xả, Vbat sau khi bật PP xuống tới sàn 18V trong khi HV vẫn từ 100V trở lên (`LOST_HV`).
  2. Bản lỗi và bản ngắn mạch được nối với phiên xả gần nhất trước nó. Bản khởi động được nối với phiên chết qua số thứ tự (seq) của phiên. Nếu một bản báo mất bình thì cả phiên đó và lần reset LVD sau đó đều được giải thích là mất bình, và các nhận định PP, cầu H, bình yếu bị bỏ.
  3. Chỉ báo **cầu H chập** khi máy chết ngay sau khi bật PWM, Vbat lúc 150 ms sau khi bật PP còn từ 21V trở lên (`VB_PWM_OK`) và có ngắn mạch (có mốc ngắn mạch hoặc có bản ghi ngắn mạch trong phiên). Nếu thiếu điều kiện thì báo "chưa rõ nguyên nhân".
- Luật cũ chỉ dựa vào mốc cuối và HV, không xét Vbat, nên khi rút bình đã báo sai thành "cầu H chập", "PP không lên áp", "bình hỏng".

### 8.3. Build, nạp, công cụ
- **Build không cần mở e2studio:**
  - CC-RL nằm ở `C:\Program Files (x86)\Renesas\RL78\1_12_1\bin`, không có trong PATH. `make.exe` nằm trong `C:\Renesas\e2_studio\eclipse\plugins\com.renesas.ide.exttools.gnumake.win32.x86_64_4.3.1.v20240909-0854\mk`.
  - Thêm hai thư mục trên vào PATH, rồi trong `HardwareDebug/` chạy `make FC750_V9.abs` và `rlink FC750_V9.abs -subcommand=ConverterFC750_V9.tmp`.
  - Cảnh báo `W0561017` (hết license CC-RL) là bình thường.
- **Nạp:** dùng nguồn 3,3V của E2 Lite, chỉ nạp vùng code để giữ log:
  `rfp-cli -d RL78 -t e2l -vo 3.3 -range 0x0,0x3FFF -a -file FC750_V9.hex`.
  - `rfp-cli` nằm ở `C:\Program Files (x86)\Renesas Electronics\Programming Tools\Renesas Flash Programmer V3.13`.
  - Lỗi `E3000105` (thiết bị không phản hồi) là do kết nối: kiểm tra dây E2 Lite, header nạp, đóng e2studio nếu nó đang giữ E2 Lite.
- **Test PC của log** (`tools/test_log/run_tests.sh`) cần `ziglang`. Có thể cài riêng không đụng môi trường Python chính: `pip install --target <thư mục> ziglang`, rồi đặt `PYTHONPATH=<thư mục>` khi chạy.
- **Đóng gói `UPS_Log.exe`** sau khi sửa `ups_log.py` / `ups_log_gui.py` (`UPS_Log.bat` chạy thẳng mã Python nên không cần):
  `python -m PyInstaller --onefile --windowed --name UPS_Log --hidden-import serial.tools.list_ports ups_log_gui.py`, rồi chép `dist/UPS_Log.exe` vào `tools/`.

## 9. Tra cứu log lỗi (data flash): đọc, hiểu, xử lý

Thiết kế và định dạng từng byte xem `Document/ke_hoach_log_flash.md`. Offset trong code: `SH_*` (ngắn mạch), `SE_*` (phiên xả), `C_*` (bộ đếm) ở đầu `src/r_log.c`. Mục này là cách dùng và cách đọc báo cáo.

### 9.1. Đọc log từ máy
- **Phần mềm:** `tools/UPS_Log.exe` (không cần Python), hoặc `tools/UPS_Log.bat` (chạy `ups_log_gui.py`, tự cài pyserial).
  - Chọn cổng COM của USB-TTL (TX, RX, GND nối vào UART của UPS), bấm "Đọc log từ máy".
  - File được lưu tự động vào `logs/ups_log_YYYYMMDD_HHMMSS.bin` cạnh file exe/bat, 4096 byte. "Mở file log..." để xem lại.
  - Đóng SerialPlot trước, vì hai phần mềm không mở chung một cổng COM được.
- **Dòng lệnh:**
  - `python tools/ups_log.py COM5`: đọc, lưu `.bin`, in báo cáo.
  - `python tools/ups_log.py file.bin`: phân tích file đã lưu.
  - `python tools/ups_log.py COM5 --clear`: xóa log, hỏi xác nhận bằng cách gõ `XOA`.
- **Lệnh UART thô** (115200, khung `AA BB CC DD <lệnh>`):
  - `F1`: dump. Máy trả 8 byte `"ULOG"` + `FIRMWARE_VER` (2 B, little-endian) + `00 10`, rồi 4096 byte data flash. Mất khoảng 0,4 s.
  - `F2 5A`: xóa toàn bộ log (4 block), rồi ghi một bản bộ đếm toàn số 0.
- **Đọc / xóa được ở mọi trạng thái, trừ lúc cầu H đang chạy PWM** (đang xả ra tải). Khi đó lệnh bị bỏ qua. Nếu PWM bật lên giữa lúc dump thì dump dừng ngay. Dump quá 2 s thì tự bỏ.
- Trong lúc dump, khung UART test tạm dừng.

### 9.2. Khi nào log bị mất hoặc không ghi
- **Nạp firmware:** `rfp-cli` có `-a` mà không có `-range` sẽ **xóa luôn data flash, tức mất log**. Luôn nạp với `-range 0x0,0x3FFF` (xem 8.3). Muốn giữ chắc thì đọc log ra trước khi nạp.
- **Chế độ test, không ghi gì** (`timeOfChargeState == 0`):
  - khởi động với P1.0 kéo xuống;
  - hoặc sau lệnh `AA BB CC DD EE`. Những gì xảy ra trước khi lệnh tới vẫn bị ghi.
  - Reset là máy ghi lại bình thường. Ở chế độ test vẫn đọc được log.
- **Bản build test** có `#define LOG_DISABLE` (trong `r_log.h`): không ghi gì. Bản phát hành phải tắt define này.
- **Không ghi bản chi tiết, chỉ cộng bộ đếm:**
  - bật nguồn bình thường;
  - reset LVD sau khi tắt bằng nút (mục 8.1);
  - ngắn mạch lặp lại cùng kết quả trong vòng 60 phút (`SHORT_HOLD_MIN`).
- **Dung lượng:** vòng sự kiện giữ 32–48 bản gần nhất; đầy thì xóa dần nhóm 16 bản cũ nhất. Bộ đếm không bao giờ mất, vì chỉ dừng ở giá trị tối đa.

### 9.3. Kênh 13 của khung UART test (`logStatus()`)
| Bit | Ý nghĩa |
|---|---|
| b0 | Đang tắt ghi (chế độ test hoặc chưa qua `SYS_STARTUP`) |
| b1 | Build có `LOG_DISABLE` |
| b2 | Lỗi flash (PFDL trả lỗi): cần đọc log ra kiểm tra |
| b3 | Đang dump |
| b4 | Đang xóa |

Máy chạy bình thường thì kênh 13 = 0. Nếu = 1 thì máy đang ở chế độ test.

### 9.4. Cách đọc báo cáo
Báo cáo có 3 phần:

**Tóm tắt chẩn đoán:** gom các nhận định theo nhóm và liệt kê số sự kiện liên quan.
- `[!]` (đỏ trong giao diện) là nhóm nghiêm trọng: cầu H, cắt chậm, PP, WDT.
- Các nhóm khác chỉ cần lưu ý.
- Nhóm không kèm số sự kiện là lấy từ bộ đếm tích lũy; sự kiện tương ứng có thể đã bị vòng ghi đè.

**Bộ đếm tích lũy:** tính từ lần xóa log gần nhất.
- Giờ chạy, giờ xả, số lần bật PP.
- Số lần mỗi loại lỗi.
- Tổng số xung ngắn mạch cầu H đã chịu. Từ 50 trở lên thì báo stress tích lũy MOSFET.
- Số mẫu xác nhận bị loại: nhiễu hoặc dòng nạp tụ đã được lọc.
- Số lần reset theo nguyên nhân WDT / LVD / khác.
- Số phiên xả chết đột ngột.
- Đỉnh dòng ADC lớn nhất từng gặp (từ 508 trở lên = bão hòa).

**Sự kiện,** cũ nhất trước. Dòng đầu mỗi sự kiện: `#seq  LOẠI  lúc X ngày HH:MM  trạng thái ...`
- `seq`: số thứ tự, tăng liên tục. Thấy nhảy số là có bản đã bị ghi đè.
- `lúc`: **số phút máy chạy tích lũy kể từ lần xóa log**, không phải giờ thực (board không có RTC). So 2 sự kiện để biết chúng cách nhau bao lâu.
- `trạng thái`: `sysCom.state` và trạng thái con lúc ghi (xả / chờ, xả / kiểm tra lưới, nạp / giai đoạn n…).
- Nhãn `[chưa đóng]`: CRC còn 0xFFFF, tức bản đang mở khi máy chết hoặc đợt ngắn mạch chưa kết thúc. `[CRC sai]`: bản hỏng.
- Dòng `=>` / `→` là nhận định tự động; xem lại số liệu trước khi tin.

### 9.5. Ý nghĩa từng loại sự kiện
- **PHIÊN XẢ:**
  - **Mốc:** relay, bật PP, HV đạt 250V, bật PWM, chạy ổn 1 s, ngắn mạch đầu tiên. Tính bằng giây từ lúc vào xả, độ phân giải 50 ms, tối đa 12,7 s. `--` là chưa đạt.
  - **Đường HV/Vbat 5–150 ms sau khi bật PP:** lúc này PWM chưa chạy (PWM bật ở giây 2,8, PP ở giây 2,2), nên chưa có tải đầu ra. Các điểm đầu của HV thường đứng yên vì `HV_data.RMS` cập nhật chậm; đó không phải lỗi.
  - **"Kết thúc → trạng thái (lý do) sau n phút"**, kèm Vbat thấp nhất, HV min/max, RMS lớn nhất.
  - **"MÁY CHẾT / RESET GIỮA PHIÊN"**: lần khởi động sau mới đóng phiên này (mã 0xFD).
  - Báo lỗi (`SYS_DIS_ERR`) rồi chạy lại vẫn tính chung một phiên.
- **NGẮN MẠCH:**
  - mức cắt (0–4), trễ (số mẫu × 150 µs), đỉnh ADC;
  - thời gian từ lúc bật PWM / đổi relay;
  - HV trước và 1 ms sau khi cắt;
  - 16 mẫu trước, 3 mẫu xác nhận, 8 mẫu sau khi cắt (`ADC−512`);
  - số xung trong đợt và kết quả: tự phục hồi / chốt 0x04 / khóa STOP / nạp lỗi / tự xả về nạp / rời chế độ.
- **LỖI PP (0x05):** HV / Vbat / dòng của 15 điểm × 10 ms trước lỗi, thời gian PP đã chạy, có retry ngắn mạch ngay trước đó hay không.
- **LỖI KHÁC (0x01, 0x03, 0x06, quá tải khi có lưới):**
  - RMS và Vbat của 16 chu kỳ gần nhất;
  - bộ đếm quá tải từng bậc;
  - thời gian đã xả;
  - ngưỡng ắc quy yếu đang dùng (19,2V, hoặc 23,8V ở chế độ không tải, dễ báo giả).
  - Vbat / HV / RMS ở dòng thứ 2 là giá trị 16 bit **đầy đủ**, không bị sàn 18V.
- **KHỞI ĐỘNG BẤT THƯỜNG:**
  - `RESF`: 0x01 LVD (sụt nguồn), 0x10 WDT (treo firmware), 0x80 lệnh lạ, 0x04 lỗi parity RAM, 0x02 truy cập trái phép;
  - Vbat lúc khởi động, có lưới hay không;
  - phiên xả chưa đóng (số thứ tự và mốc cuối).

### 9.6. Mã hóa và giới hạn đo (dễ hiểu nhầm)
- **Vbat 1 byte** = `(V−18,00)/0,05`, dải 18,00–30,75V. Dưới 18V đều hiện **18,00V** (sàn), nên phải xem giá trị 16 bit trong bản lỗi.
- **HV 1 byte** = `HV_data.RMS/2`. HV trước và sau khi cắt trong bản ngắn mạch là ADC thô, nhân × 0,573 ra volt.
- **Dòng mẫu** = `(ADC−512)/4` có dấu, báo cáo nhân lại × 4. RMS: đơn vị 0,01 A; trong vòng 15 điểm của lỗi PP lưu RMS/4.
- **Nhiệt độ** trong phiên xả là cảm biến trong MCU (nhiệt board), không phải nhiệt bình.

### 9.7. Bảng tra nhanh dấu hiệu → nguyên nhân
| Dấu hiệu trong log | Nghĩa |
|---|---|
| Vbat < 15V khi RMS gần 0; Vbat sau khi bật PP chạm sàn 18V mà HV vẫn còn | **Mất ắc quy** (rút, đứt dây, đứt cầu chì). Không phải PP, cầu H hay bình yếu (mục 8.2) |
| Vbat lúc vào xả < 20V, chết trước khi bật PP | Không có bình / đứt cầu chì ắc quy |
| Phiên chết ở mốc "bật PP", HV gần 0, Vbat sụt sâu | Nghi MOSFET PP chập |
| PP bật mà HV không lên 250V / sau 150 ms HV vẫn thấp (Vbat còn tốt) | PP yếu / không lên áp (PP, SG3525, cầu chì) |
| Chết ngay sau khi bật PWM, Vbat còn ≥ 21V và có ngắn mạch | Nghi cầu H chập |
| Ngắn mạch: đã cắt mà dòng không về 0, hoặc HV sụt mạnh sau khi cắt | MOSFET cầu H chập / dẫn xuyên |
| Ngắn mạch: trễ ≥ 2 mẫu (≥ 300 µs), đỉnh ≥ 508 | Bảo vệ cắt chậm, dòng thật lớn hơn thang đo |
| Ngắn mạch < 150 ms sau khi bật PWM, RMS trước ≈ 0, tự phục hồi | Ngắn mạch giả do dòng nạp tụ / khởi động tải |
| Xung nhọn 1–2 mẫu rồi hết, tự phục hồi | Ngắn mạch giả (nhiễu) |
| Ngắn mạch kéo dài qua retry, chốt 0x04 / STOP | Ngắn mạch thật ở đầu ra |
| Bản ngắn mạch `[chưa đóng]` | Máy chết ngay trong đợt ngắn mạch |
| Ắc quy yếu 0x03 với ngưỡng 23,8V | Có thể báo giả (chế độ không tải) |
| Ắc quy yếu 0x03 sau < 10 phút xả, Vbat vẫn > 15V | Bình suy / hỏng |
| Reset LVD + phiên chưa đóng | Nguồn MCU sụt giữa phiên. Xem mốc cuối và bản lỗi đi kèm để biết là mất bình hay chập |
| Reset WDT | Firmware treo |
| Tổng xung cầu H ≥ 50 | MOSFET cầu H đã chịu stress tích lũy |

### 9.8. Khi sửa code log hoặc luật nhận định
- **Sửa `r_log.c`:**
  - chạy test PC `bash tools/test_log/run_tests.sh` (cần ziglang, xem 8.3), phải ra `TAT CA OK`;
  - kịch bản mới thì thêm vào `tools/test_log/sim.c` và `run_tests.sh`.
- **Sửa `ups_log.py`:**
  - chạy lại trên các file `.bin` trong `tools/logs/` để đối chiếu với lần trước;
  - đóng gói lại `UPS_Log.exe` (8.3);
  - nội dung hướng dẫn trong giao diện nằm ở `HELP_EVENTS` của `ups_log_gui.py`.
- Đổi định dạng bản ghi thì phải sửa đồng thời `r_log.c`, `ups_log.py` và `ke_hoach_log_flash.md`. Header dump có `FIRMWARE_VER` để phân biệt phiên bản.
