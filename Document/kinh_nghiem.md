# Kinh nghiệm project UPS V9 C750 (FW 922): nạp ắc quy, đọc dòng, bảo vệ ngắn mạch, log lỗi

**Mục lục theo chủ đề:**
- Nạp ắc quy VRLA: mục 1–7, tóm tắt thay đổi ở mục 10.
- Log lỗi data flash: mục 8, 9.
- Bảo vệ ngắn mạch (các lần điều chỉnh): mục 11.
- Test bảo vệ ngắn mạch bằng máy phát sóng (bước 1): mục 12.
- Đọc dòng ra (offset, hệ số, RMS, nhịp vòng main): `Document/todo_doc_dong.md`.

Đơn vị điện áp trong code: 10 mV cho cả bộ 24V (2730 = 27,30V).
Ngày test phần nạp: 2026-12-04, trên board có nguồn lưới. Dữ liệu và log nằm trong `Document/` và `Document/abs_sweep/`.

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

## 10. Nạp ắc quy: tóm tắt các thay đổi so với bản 9.2.1

Chi tiết và số đo ở mục 1–7. Bảng này để tra nhanh khi sửa code nạp (`r_cg_userdefine.h`, `r_main.c`).

| Hạng mục | Bản cũ (9.2.1) | Bản 922 | Lý do |
|---|---|---|---|
| Áp float | 2730 cố định | `VFLOAT_25C 2730`, bù −3,6/°C | Datasheet VRLA: −3 mV/°C/cell |
| Áp hấp thụ / cân bằng | 3000 (30,0V) cố định, 5h (`timeOfChargeState 15` × 20 phút) | `VABS_25C 2900`, bù −6,0/°C, 4h (`ABS_TIME_20MIN 12`) | 30V vượt dải cycle, PI cũ dao động ở 29,9V |
| Mốc nhiệt, kẹp | không bù | 25°C, kẹp 10–40°C | |
| Cảm biến nhiệt | không có | cảm biến trong MCU, chỉ đo ở `SYS_CHARGE` | Board và bình chung hộp kim loại |
| Lọc nhiệt cho bù | — | IIR 1/2048 (~20 phút) + trễ 0,3°C | Không chạy theo đợt nóng ngắn của board |
| Ngưỡng nạp lại từ bulk | 2650 | `Vfloat(T) − 80` | Ở 40°C float chỉ 2676 |
| Bulk → hấp thụ | khi `longRMS ≥ 2900` | khi `longRMS ≥ Vabs(T) − 40` | Ngưỡng cũ bằng đúng áp hấp thụ mới |
| PI | Kp 1/2, Ki 1/6, float, reset khi đổi state | số nguyên Kp 1/8, Ki 1/12, chống bão hòa, không reset khi đổi state | Hết dao động 4,5 Hz, hết vọt 30,77V |
| Điểm đặt | nhảy bậc | ramp 0,1 V/s (`VSET_RAMP_STEP 1`) | Chuyển state không vọt |
| Vào `SYS_CHARGE` | TDR03 = 0 | giữ TDR03 = 0 (nạp max) | Không nạp max thì mạch nạp không khởi động |
| Tự xả định kỳ | sau 30 ngày float | sau 90 ngày float (`AUTO_DIS_PERIOD_DAY`), tối đa 12h | |
| Ngắt tự xả | | tải nhỏ (RMS < 20) ổn định 2 phút rồi `longRMS < 24,3V` liên tục 4 phút; bất kể tải: `< 23,0V` trong 2 s; hoặc hết 12h | |
| Test mode (P1.0 = 0 hoặc `AA BB CC DD EE`) | float 2730 | float 2730 cố định, không bù nhiệt, ngưỡng nạp lại 2650 | |

**Quyết định đã chốt, không đề xuất lại nếu không được hỏi:** chấp nhận vọt khoảng 30,5V lúc vào nạp (mục 5); bỏ khởi động mềm TDR03 = 0x320.

## 11. Bảo vệ ngắn mạch: các lần điều chỉnh

Code nằm trong ISR ADC (`r_adc_interrupt`, khe dòng, `r_cg_adc_user.c`) và `SYS_DIS` / `SYS_DIS_ERR` trong `r_main.c`. Đơn vị: count ADC quanh mức 0 `currZero`, 1 count ≈ 0,111 A (`CURR_GAIN_X1000 11075`). Dòng được lấy mẫu mỗi 150 µs (vòng khe ADC dòng → HV → Vbat, mỗi khe 50 µs).

### 11.1. Lịch sử
- **9.2.1 (port từ 9.1.7):** 5 mức ngưỡng (`SHORT_LEVEL_NUM`), thêm mức 340 / 2 mẫu khi xả. ISR cắt ngay output Timer RD và `SD_PP` khi phát hiện, main khóa PP/PWM khi `outputShortFlag` còn set.
- **9.2.2 (port từ V11.0.1, chưa thử trên board lúc port):**
  - Mức 0 khi xả: xác nhận nhanh 3 mẫu liên tiếp cách nhau 50 µs (`SHORT_CONFIRM_SAMPLES 3`), giữ ADC ở kênh dòng. Mẫu xác nhận nào dưới ngưỡng thì bỏ (`logRejectTotal`), để lọc xung nạp tụ của adapter AC/DC.
  - Số mẫu mỗi mức khi xả `{1, 3, 4, 5, 8}`, khi nạp `{3, 3, 6, 9, 15}`.
  - Gom việc cắt vào `shortCutNow()`. Khi xả thì giữ push-pull để thử lại nhanh, khi nạp thì tắt luôn PP.
  - Thử lại cầu H: cắt, giữ tắt 5 ms (`SHORT_RETRY_HOLD_MS`), bật lại. Tối đa 2 lần thử lại (`SHORT_RETRY_MAX`), tức 3 xung mỗi đợt. Lần thứ 3 thì chốt lỗi 0x04 (`SYS_DIS_ERR`, 5 tiếng bíp). Sau 1 s không cắt (`SHORT_RETRY_QUIET_MS`) thì đếm lại từ đầu.
  - Chốt 0x04 đủ 3 đợt (`SHORT_LATCH_MAX`, bộ đếm riêng `shortLatchCnt`) thì ép `errCnt = 4`. Hết 7 s ở `SYS_DIS_ERR` thì vào `SYS_STOP`, rồi `SYS_OFF` (tắt nguồn MCU). Chưa đủ 3 đợt thì sau 7 s tự về `SYS_DIS`.
- **Đổi phần cứng R26 10k → 4,7k (05/12/2026):** offset U4B từ 2,5V xuống 1,599V (`CURR_ZERO_ADC` 512 → 327), để LM358 không cắt đỉnh bán kỳ dương. Biên độ bảo đảm ±287 count kể cả khi nóng. Ngưỡng hạ theo:
  - Xả `{280, 275, 260, 250, 220}` (cũ `{340, 290, 275, 250, 220}`).
  - Nạp `{280, 280, 270, 260, 250}` (cũ `{330, 330, 290, 280, 260}`).
  - FW này chỉ dùng cho board đã đổi R26. Nạp nhầm cho board cũ thì FW tự báo lỗi 0x07. Chi tiết ở `Document/todo_doc_dong.md`, mục 5.
- **Mức 0 dùng chung (05/12/2026):** ngắn mạch, RMS và log cùng dùng `currZero` tự bám (đóng băng khi đỉnh cửa sổ ≥ 100 hoặc đang ngắn mạch).

### 11.2. Hướng đã bỏ và hướng tiếp theo
- **Đã bỏ:** phát hiện ngắn mạch bằng sụt áp HV (C19 0,1 µF trên HV_FB, PP bơm lại bus nên không tin cậy); phân loại theo dạng dòng (chưa có dữ liệu oscilloscope).
- **Giới hạn của cách làm bằng FW:** lấy mẫu 150 µs, xác nhận thêm 150 µs nên cắt sau 150–300 µs. MOSFET cầu H (FMH16N50E) chỉ được hạn dòng bằng NTC1 + NTC2 (2 × 2,5 Ω). Mỗi đợt có 3 xung, nên chịu tối đa 9 xung trước khi khóa.
- **Hướng phần cứng ưu tiên:** comparator cửa sổ trên I_out (RC khoảng 10 µs) → P137 / INTP0 (đang trống) → cắt cưỡng bức Timer RD. Không dùng được comparator trong RL78 vì chân IVCMP0/1 trùng chân PWM P17/P13.

### 11.3. Điều cần biết khi đọc kết quả bảo vệ (rút ra từ test ở mục 12)
- **Mỗi lần cắt, bộ đếm các mức về 0** (`memset(overSHORTcnt)`). Nếu dòng vẫn cao, ISR tiếp tục cắt sau mỗi 3–8 mẫu, kể cả khi cầu H đã tắt và cả trong `SYS_DIS_ERR`. Việc cắt lặp này vô hại, cứ để nguyên. Trước 2026-12-08 mỗi lần cắt lặp đều được đếm vào `logCutTotal` / `dgCutN`, nên số xung trong log bị phồng (5, 15 thay vì 3). **Đã sửa:** chỉ đếm và chụp mẫu khi cầu H đang chạy thật (mục 12.5).
- **Với dòng tăng chậm (sin đỉnh khoảng 300), các mức đếm mẫu (mức 3: 250 / 5 mẫu, hoặc mức 4: 220 / 8 mẫu) cắt trước mức 0.** Log flash bản #47 ghi mức 3: mẫu tăng dần 144 → 272 rồi cắt, chưa tới 280. Mức 0 chỉ cắt trước khi dòng tăng nhanh (ngắn mạch cứng).
- **Lần cắt đầu ở mức 1–4 không đi qua xác nhận 50 µs.** Sau khi cắt, `outputShortFlag = 1` nên ISR không mở xác nhận nhanh nữa cho tới lần bật lại.

## 12. Test bảo vệ ngắn mạch bước 1: bơm tín hiệu vào CT2 (2026-12-08)

Mục đích: kiểm tra đường phát hiện và cắt của FW mà không có dòng lớn. Board xả không tải.

### 12.1. Cách đấu và công cụ
- **Máy phát UNI-T UTG932E** (báo `UTG900E`, fw 3.06), USB, điều khiển qua NI-VISA (`C:\Windows\System32\visa64.dll`; pyvisa không tự tìm thấy, phải chỉ đường dẫn). Lệnh SCPI dùng được: `:CHANnel1:BASE:WAVe SINe|SQUare|PULSe`, `:BASE:FREQuency`, `:BASE:AMPLitude` (Vpp), `:BASE:OFFSet`, `:BASE:DUTY` (vuông, nhận 1–99 %), `:CHANnel1:OUTPut ON|OFF`, `:CHANnel1:MODe CONTinue`. **Không dò ra lệnh burst** (`:BURSt:*` đều lỗi).
- **Đấu:** máy phát → trở nối tiếp → net CT2 (đầu trên R24 47 Ω), GND máy phát chung GND board.
  - Với 330 Ω: 10,9 / 11,3 count/Vpp (dương / âm). Mức tối đa ±10V chỉ được khoảng 220 count, **không tới ngưỡng 280**.
  - Với 330 Ω // 330 Ω (165 Ω): **18,3 count/Vpp** cả hai cực tính. 300 count ứng với xung khoảng 8,2V hoặc sin 16,4 Vpp.
- **FW test** (bật `CURR_DIAG`, tự bật `CURR_SCOPE`):
  - Khung 500 ms (0xAA): đỉnh dương / âm, số lần cắt, mẫu làm cắt (dấu = bán kỳ), trạng thái, mã lỗi.
  - Khung scope (`AB CD`): chụp 128 mẫu dòng thô quanh lúc |d| ≥ `SCOPE_TRIG` (150): 32 mẫu trước, 96 mẫu sau (khoảng 4,8 ms + 14 ms). Mỗi mẫu = d × 4 | cờ; cờ b0 = mẫu xác nhận 50 µs, b1 = mẫu làm cắt. Cuối khung có tổng 16 bit.
  - Tốn khoảng 260 byte RAM. Flash còn trống 38 byte (`.RLIB` kết thúc ở 0x3FD9). **Bản phát hành phải tắt `CURR_DIAG`.**
- **Tool** `tools/sc_inject.py COMx <lệnh>`:
  - `noise`: đo nhiễu nền khi tắt máy phát.
  - `gain`: sin 50 Hz biên độ nhỏ để đo count/Vpp, lưu `tools/sc_gain.json`.
  - `pulse --pol +|- --peak N`: xung vuông, offset cân để trung bình = 0 (CT không truyền DC). Mặc định 1 ms, lặp 10 Hz.
  - `ramp`: tăng dần đỉnh xung tới khi cắt.
  - `sine --peak N`: sin 50 Hz liên tục.
  - `listen`: chỉ nghe, dùng cho bước 2–3 với tải thật.
  - Mọi lệnh đều tắt output máy phát khi kết thúc, kể cả khi Ctrl+C. Log ghi ra `sc_inject_*.csv` (khung 500 ms) và `sc_scope_*.csv` (từng mẫu).
- **Log của lần test này:** `tools/logs/sc_buoc1_20261208/`.

### 12.2. Lưu ý khi bơm tín hiệu
- **Bảo vệ quá tải RMS báo trước nếu bơm sin lâu:** 100 % = 3,73 A ≈ 34 count RMS, nên sin đỉnh khoảng 48 count giữ vài trăm ms là báo lỗi 0x01. Vì vậy:
  - đo hệ số bằng sin nhỏ (đỉnh ≤ 40 count), bật từng bước rồi tắt;
  - test cắt bằng xung hẹp (duty 1 %, RMS thấp).
- **Muốn tách riêng mức 0 thì phải dùng xung 0,3 ms** (tối đa 2 mẫu 150 µs). Với xung 1 ms, các mức 2/3 (4–5 mẫu) sẽ cắt trước khi đỉnh khoảng 260.
- Xung cân offset trung bình bằng 0 nên mức nền lệch nhẹ, làm `currZero` lệch 3–6 count sau khi bơm. Đây là do dạng sóng thử, không phải lỗi FW.
- **Đã chốt 3 đợt thì máy tắt hẳn (`SYS_OFF`),** phải bật lại bằng nút. Mỗi lần bật nguồn chỉ thử được 2 đợt chốt còn giữ máy chạy.

### 12.3. Kết quả

| Bài | Tín hiệu | Kết quả |
|---|---|---|
| Nhiễu nền | tắt máy phát | đỉnh ±3 count, mức 0 = 328 (danh định 327) |
| Tín hiệu có vào ADC | sin 50 Hz 0,1–3,8 Vpp | tuyến tính, lệch hai cực tính 0–4 % → **đạt** |
| Mức 4 | xung âm 3 ms, đỉnh −228 (trở 330 Ω) | cắt ở mẫu thứ 8 ≥ 220 (sau 1050 µs), chỉ bán kỳ ÂM, 7/7 khung; chốt 0x04 sau xung thứ 3 → **đạt** |
| Mức 0, bán kỳ dương | xung dương 1 ms, đỉnh 304–308 | 23/23 khung cắt ở bán kỳ DƯƠNG: mẫu đầu ≥ 280 + 3 mẫu xác nhận 50 µs → cắt **150 µs** sau mẫu đầu; chốt 0x04 → **đạt** |
| Mức 0, bán kỳ âm | xung âm 1 ms, đỉnh −307 … −311 | 24/24 khung cắt ở bán kỳ ÂM, 150 µs; chốt 0x04 → **đạt** |
| Mức 2/3 | xung dương 1 ms, đỉnh 259–265 | cắt sau 450–600 µs (4–5 mẫu), đúng bảng mức → **đạt** |
| Ngưỡng mức 0, dương | xung 0,3 ms, quét 264 → 284 | đỉnh ≤ 280: không cắt (mẫu 280 mở xác nhận nhưng mẫu xác nhận 279 nên bị bỏ); đỉnh 282–284: cắt 16/17 khung → **ngưỡng đúng 280** |
| Ngưỡng mức 0, âm | xung 0,3 ms, quét −276 → −283 | −279: không cắt; −281 … −283: cắt 17/17 → **ngưỡng đúng 280** |
| Lọc xung ngắn | xung 0,3 ms, mẫu đầu rơi muộn | mẫu xác nhận thứ 3 rơi sau khi xung hết → không cắt (1/17 khung), đúng chức năng lọc |
| Chuỗi chốt → tắt máy | sin 50 Hz liên tục, đỉnh ±300 | đây là đợt chốt thứ 3 trong lần bật nguồn: XA → XA_LOI (0x04) → sau khoảng 3 s vào STOP → máy tắt → **đạt** |

**Chưa làm ở bước 1:**
- Đo bằng oscilloscope thời gian thật từ lúc vượt ngưỡng tới lúc `P1.7` / `SD_PP` tắt. Tính theo FW là 150 µs cộng 0–150 µs chờ khe lấy mẫu.
- Chạy sin liên tục từ lúc vừa bật nguồn để thấy đủ 3 đợt chốt (lần này board đã chốt 2 đợt trước đó).
- ~~Đọc log flash sau test~~: đã làm, xem mục 12.4.

### 12.4. Log flash sau test (đọc 2026-12-08, `tools/logs/sc_buoc1_20261208/ups_log_report.txt` và `.bin`)
- **Mẹo đọc log khi máy đang xả:** FW không trả log khi PWM cầu H đang chạy. Bơm vài xung 300 count để máy vào XA_LOI (PWM tắt khoảng 7 s) rồi đọc ngay trong khoảng đó. Lần này lúc đọc máy đã ở NẠP nên không cần.
- **Đối chiếu bản ghi ngắn mạch với các bài test:**

| Bản | Mức cắt, đỉnh | Bài test | Số xung log ghi | Kết quả log |
|---|---|---|---|---|
| #41 | mức 4, −228, trễ 8 mẫu | xung âm 3 ms (330 Ω) | 5 | chốt 0x04 |
| #43 | mức 0, +304, 3 mẫu xác nhận 304 304 300 | xung dương 1 ms | 5 | chốt 0x04 |
| #44 | mức 3, +260, trễ 5 mẫu | ramp xung 1 ms, đỉnh khoảng 260 | 3 | chốt lần 3 → khóa STOP |
| #46 | mức 0, +280 (log làm tròn 4 count), xác nhận 280 280 280 | ramp xung 0,3 ms, đỉnh 282–284 | 3 | chốt 0x04 |
| #47 | mức 3, mẫu tăng dần 144 → 272 | sin 50 Hz liên tục | 15 | chốt lần 3 → khóa STOP |
| #48 | mức 0, −296, ở trạng thái khởi tạo | sin vẫn đang bơm khi máy khởi động lại sau SYS_OFF | 1 | kết thúc khi rời chế độ xả |

- **Bài xung âm 1 ms và ramp âm không có bản ghi riêng:** đúng luật `SHORT_HOLD_MIN` (cùng kết quả trong 60 phút thì chỉ ghi chi tiết 1 lần, các lần sau chỉ cộng bộ đếm). Bộ đếm tích lũy: chốt 0x04 19 lần, mẫu xác nhận bị loại 340 (phần lớn từ ramp quanh ngưỡng 280).
- **Số xung mỗi đợt bị đếm phồng** (đã nói ở mục 11.3): log ghi 5 và 15 xung, trong khi cầu H chỉ bật lại tối đa 3 lần mỗi đợt. Lý do: `SH_NPULSE` tính từ `logCutTotal`, mà ISR vẫn cắt lặp khi dòng còn cao. Dòng "Tổng số xung ngắn mạch cầu H đã chịu" (48) cũng bị phồng theo. **Đã sửa cùng ngày, xem mục 12.5.**
- **Chẩn đoán "nghi MOSFET cầu H chập" ở #41, #47, #48 là sai khi test bằng máy phát:** tín hiệu bơm vào CT vẫn còn sau khi cắt, nên dòng "không về 0". Khi ngắn mạch thật (bước 2–3) thì luật này vẫn đúng. Khi đọc log của bài bơm tín hiệu thì bỏ qua dòng chẩn đoán này.
- Đã sửa nhãn báo cáo `ups_log.py` từ "ADC−512" thành "count quanh mức 0" (mức 0 bây giờ là `currZero` khoảng 327).

### 12.5. Sửa lỗi đếm phồng số xung ngắn mạch và thử lại (2026-12-08)
- **Sửa** (`shortCutNow()`, `r_cg_adc_user.c`): việc cắt vẫn làm mỗi lần ISR phát hiện. Nhưng chỉ cộng `logCutTotal` / `dgCutN` và chụp mẫu cho log khi `outputShortFlag == 0` và:
  - `TRDOER1 != 0xFF` (output Timer RD đang bật, tức cầu H đang chạy), **hoặc**
  - `shortFastConfirm == 0` (chế độ nạp: giữ cách đếm cũ, 1 lần cho mỗi lần main xóa cờ).
- **Lý do không chỉ xét `outputShortFlag`:** ở `SYS_DIS_ERR` main xóa `outputShortFlag = 0` mỗi vòng, trong khi cầu H đã tắt. Nếu chỉ xét cờ thì vẫn đếm thêm khoảng 1 lần mỗi ms.
- **ROM:** `.RLIB` kết thúc ở 0x3FE9, còn 22 byte (khi bật `CURR_DIAG` + `CURR_SCOPE`).
- **Thử lại trên board** (trở 165 Ω, log `tools/logs/sc_buoc1_20261208/retest_*.txt`):

| Bài | Trước khi sửa | Sau khi sửa |
|---|---|---|
| Xung dương 1 ms, đỉnh 300, bơm 3 s | bộ đếm cắt +49, log 5 xung | **+3** (1 cắt + 2 thử lại), chốt 0x04, bộ đếm đứng yên suốt XA_LOI dù máy phát vẫn bơm; log #52: **3 xung** (xung 2 sau 99 ms, xung 3 sau 195 ms) |
| Sin 50 Hz liên tục, bơm 2 s | khoảng 900 lần mỗi 500 ms, log 15 xung | **+3**, chốt 0x04, bộ đếm đứng yên (không có bản ghi riêng vì `SHORT_HOLD_MIN`) |

- Scope (`CURR_SCOPE`) vẫn đánh dấu mọi lần ISR cắt, nên số khung có cắt trên scope nhiều hơn số đếm. Đây là chủ ý, để thấy hành vi ISR.
- Bộ đếm tích lũy "tổng số xung cầu H đã chịu" của board này (66) vẫn còn phần phồng từ các test trước khi sửa. Muốn số liệu sạch thì xóa log (`ups_log.py COMx --clear`) trước bước 2.

## 13. Test bảo vệ ngắn mạch bước 2: tải điện trở công suất (2026-12-08)

Chuẩn bị chung: tháo máy phát và trở nối tiếp khỏi CT2 trước khi làm. Nếu để nguyên, 165 Ω song song R24 47 Ω làm burden còn khoảng 38,6 Ω, FW đọc dòng thấp khoảng 18 %. Xóa log flash trước để số liệu sạch (bản sao lưu: `tools/logs/ups_log_20261208_093551.bin`).

### 13.1. Lần 1: tải khoảng 7 Ω, nguồn DC 24V có giới hạn dòng (CC/CV) thay ắc quy
- **Kết quả** (log `tools/logs/sc_buoc2_20261208/ups_log_7R.txt`): **bảo vệ ngắn mạch không tác động lần nào**. Có 3 lần lỗi PP 0x05 (#3–#5), sau đó MCU reset do LVD (#2, #6).
  - Khi đóng tải: HV 296V → 12–26V trong 20–30 ms; Vbat 24V → sàn 18V, lúc báo lỗi còn khoảng 9,9V; RMS chỉ khoảng 7A (khoảng 63 count). Không có mẫu dòng nào ≥ 220 (đỉnh dòng log ghi 0).
  - Ngay lúc khởi động (nạp tụ HV khi bật PP), 150 ms sau khi bật PP Vbat đã chạm 18V, tức nguồn đã vào chế độ giới hạn dòng.
- **Nguyên nhân:**
  - Tải 7 Ω ở 230V cần khoảng 4 kW, nguồn chỉ cấp được khoảng 120 W (24V × 5A). Bus HV chỉ còn năng lượng của tụ, sập trong khoảng 20 ms trước khi dòng kịp lên, nên FW báo lỗi PP (HV thấp) chứ không phải ngắn mạch.
  - Giới hạn dòng của nguồn DC không hạn được đỉnh dòng qua cầu H trong 150–300 µs đầu, vì dòng đó lấy từ tụ HV. Nó chỉ hạn được công suất kéo dài khi bảo vệ không cắt.
- **Bài học:**
  - **Nguồn DC giới hạn dòng không dùng được để test ngắn mạch.** Nó chỉ kiểm được đường bảo vệ "HV sụt → lỗi PP 0x05" (đường này chạy đúng). Muốn test ngắn mạch phải dùng ắc quy thật (nối tiếp cầu chì DC khoảng 40–60A) hoặc nguồn chịu được trên 100A.
  - **Chọn trở tải:** nếu đường ra có NTC1 + NTC2 (2 × 2,5 Ω khi nguội) nối tiếp, đỉnh dòng tối đa ≈ 296V / (R tải + 5 Ω). Với 7 Ω là khoảng 25A ≈ 223 count, chỉ chạm ngưỡng thấp nhất 220 (cần 8 mẫu), chưa tới 280. Muốn vượt 280 count (khoảng 31A) thì cần R tải khoảng 3,3–4,7 Ω. Giả thiết NTC cần kiểm lại bằng đỉnh dòng đo được.
  - **Khi đóng tải, chạy `sc_inject.py COMx listen`** để scope FW chụp dòng thật (|d| ≥ 150). Log flash chỉ lưu mẫu dòng khi có cắt ngắn mạch, nên lần không cắt thì log không cho biết dòng lên tới đâu.

### 13.2. Lần 2: tải 4,7 Ω, ắc quy thật, đóng tải 3 lần
Log `tools/logs/sc_buoc2_20261208/ups_log_aq.txt`. Các bản #7–#9 là lúc đổi nguồn DC sang ắc quy (mất bình → LVD), bỏ qua.

| Lần | Kết quả | Bản log |
|---|---|---|
| 1 | Ngắn mạch, mức 0 | #11 |
| 2 | Quá tải 0x01 mức 0 (320 %) | #12 |
| 3 | Ngắn mạch, chốt 0x04 | chỉ cộng bộ đếm (`SHORT_HOLD_MIN`, cùng kết quả trong 60 phút) |

Bộ đếm: chốt 0x04 hai lần, 6 xung (= 2 × 3, đúng sau khi sửa lỗi đếm), quá tải 1.

- **Lần 1 (#11), đóng tải gần đỉnh sin:**
  - Dòng nhảy từ khoảng 16 lên **296 count trong 1 mẫu**. Ba mẫu xác nhận 292 / 284 / 280, cắt ở **mức 0** khoảng 150 µs sau mẫu đầu.
  - Thử lại: xung 2 sau 17 ms (đỉnh 340), xung 3 sau 34 ms (đỉnh 352), rồi chốt 0x04. HV 315V trước cắt, 300V 1 ms sau cắt.
  - Đỉnh 352 count ≈ 39A ở HV khoảng 315V cho tổng trở khoảng 8 Ω, tức ngoài tải 4,7 Ω còn khoảng 3,4 Ω nối tiếp (NTC đã ấm + dây). Giả thiết NTC ở mục 13.1 gần đúng.
  - LM358 ra tới 352 count khi nguội. Giới hạn ±287 trong code là mức bảo đảm khi nóng.
- **Lần 2 (#12), quá tải:**
  - Vbat 26,3 → 25,8 → 19,4 → 18,2V qua 3 chu kỳ, HV sụt còn khoảng 134V, RMS 8,0 / 10,2 / 10,2A (đỉnh khoảng 14A ≈ 130 count, dưới ngưỡng ngắn mạch 220). Quá tải mức 0 cắt sau khoảng 40–60 ms.
  - Ắc quy và push-pull không giữ nổi HV khi bị kéo khoảng 1,3 kW (dòng bình khoảng 65A, sụt 8V → nội trở bình + cầu chì + dây khoảng 0,12 Ω), nên dòng không lên tới ngưỡng ngắn mạch.
- **Bài học:**
  - **Cùng một tải, kết quả phụ thuộc pha lúc đóng.** Đóng gần đỉnh: tụ HV đầy, dòng nhảy vọt, mức 0 cắt sau 150 µs. Đóng gần điểm 0: dòng tăng dần trong lúc HV sụt, có thể không chạm 220 và chỉ bảo vệ quá tải cắt sau 40–60 ms. Cầu H khi đó chịu khoảng 10A RMS, vẫn trong khả năng FMH16N50E (16A liên tục).
  - **Ngoài hiện trường:** chập qua trở trung bình (vài Ω) có thể hiện ra là **quá tải 0x01 mức 0**, không phải 0x04.
  - **Ắc quy sụt sâu trong lúc thử lại** (FW giữ push-pull chạy khi xả): bình yếu có thể làm MCU reset LVD giữa lúc ngắn mạch.
  - Trước lúc ngắn mạch, dòng đứng yên ở +16 count suốt 2,4 ms (sin thật thì phải dao động). Có thể là mức 0 lệch khoảng 16 count, cần xem lại bằng `listen`.
- **Chưa làm:** đo nhiệt MOSFET sau các lần chốt; chụp scope (`sc_inject.py COMx listen`) lúc đóng tải ở nhiều pha; bước 3 (chập thẳng).

## 14. Test bảo vệ ngắn mạch bước 3: chập thẳng đầu ra, ắc quy thật (2026-12-08)

Chập đầu ra 3 lần (log `tools/logs/sc_buoc3_20261208/ups_log_chap.txt`). Bộ đếm so với sau bước 2: chốt 0x04 2 → 5 (+3), khóa STOP 0 → 1, tổng xung 6 → 15 (+9 = 3 × 3). **Đúng thiết kế:** mỗi lần chập 3 xung (1 cắt + 2 thử lại) rồi chốt 0x04, lần chốt thứ 3 khóa STOP. Chỉ lần đầu có bản ghi chi tiết (#14), các lần sau chỉ cộng bộ đếm (`SHORT_HOLD_MIN`).

- **#14 (lần chập đầu tiên):**
  - Bán kỳ âm. Dòng từ khoảng 0 lên **−328 count trong 1 mẫu (< 150 µs)**. −328 là ADC = 0: LM358 chạm 0V, **bão hòa thang đo**, dòng thật còn lớn hơn và không đo được.
  - Ba mẫu xác nhận −328 / −328 / −328, cắt ở **mức 0** khoảng 150 µs sau mẫu đầu. Sau khi cắt dòng về 0 (8 mẫu bằng 0), tức cầu H đã tắt sạch.
  - Thử lại: xung 2 sau 18 ms (đỉnh **428**), xung 3 sau 34 ms (đỉnh **420**) ở bán kỳ dương, khoảng 47A tại thời điểm lấy mẫu. Đỉnh thật giữa 2 mẫu có thể cao hơn. Bán kỳ dương chưa bão hòa (giới hạn ADC khoảng 1023 − 327 = 696 count).
  - HV 320V trước khi cắt, 296V 1 ms sau khi cắt.
- **Nhận xét:**
  - Chập cứng nên di/dt rất lớn: dòng vượt thang đo ngay mẫu đầu. Thời gian cắt do FW quyết định (150 µs xác nhận + 0–150 µs chờ khe lấy mẫu), không phụ thuộc dòng lớn bao nhiêu.
  - Các xung thử lại có dòng lớn hơn xung đầu, vì lúc thử lại tụ HV đã được push-pull nạp lại.
  - Mỗi lần chập cầu H chịu 3 xung, tối đa 9 xung trước khi khóa STOP. Muốn giảm stress thì hướng là comparator phần cứng → INTP0 (mục 11.2) và/hoặc giảm số lần thử lại.
  - Lưu ý ngoài lề: chẩn đoán "PP yếu / lên áp chậm" (HV sau 150 ms mới khoảng 60–114V) xuất hiện ở gần như mọi phiên xả, kể cả phiên không có lỗi, trong khi mốc "HV đạt" vẫn ở 2,35 s. Có thể ngưỡng của luật trong `ups_log.py` quá chặt; nên xem lại trước khi tin dòng chẩn đoán này.
- **Cần kiểm sau test:** nhiệt và tình trạng MOSFET cầu H + push-pull; cho máy xả lại không tải rồi có tải để chắc cầu H còn tốt.

## 15. Bảo vệ quá tải: sửa bộ đếm, kéo dài thời gian cắt, test tải động cơ (2026-12-08, nhánh `fix/qua-tai`)

- **Lỗi cũ đã sửa:**
  - `memset(overRMScnt, 0, 7)` chỉ xóa 7/8 bậc: bộ đếm bậc 105 % không bao giờ về 0 khi đổi trạng thái. Có lưới chạy tải lớn rồi mất lưới thì có thể cắt 0x01 sau 1 cửa sổ thay vì 12. Đổi thành `sizeof(overRMScnt)`.
  - Vòng `for` kiểm 8 bậc không `break` sau khi cắt: 2 bậc cùng đạt trong 1 cửa sổ thì `errCnt` tăng 2 (vào STOP sớm), nhánh tự xả ghi log `LOG_AD_OVERLOAD` 2 lần.
- **Đổi thời gian cắt** (`overRMScntMAX`, cửa sổ 20 ms, ngưỡng giữ nguyên): `{2, 4, 6, 7, 8, 9, 11, 12}` (40–240 ms) → `{2, 4, 15, 25, 40, 60, 80, 100}`, tức 320 % 40 ms, 210 % 80 ms, 155 % 0,3 s, 140 % 0,5 s, 130 % 0,8 s, 120 % 1,2 s, 110 % 1,6 s, 105 % 2 s. Anh chốt tối đa khoảng 2 s.
  - Lý do giới hạn 2 s: lúc xả FW không đo nhiệt MOSFET / biến áp (cảm biến nhiệt trong MCU chỉ đọc lúc nạp), nên thời gian cho phép của từng bậc là bảo vệ nhiệt duy nhất. Phía 24 V ước lượng ~50 A ở 100 %, ~78 A ở 155 %.
  - Bảng dùng chung cho xả, tự xả và có lưới.
- **Công cụ test:** `#define UART_OVL` (bản phát hành tắt) gửi mỗi cửa sổ 20 ms một khung [seq, RMS, state, mã lỗi, `errCnt`, Vbat, `overRMScnt[8]`], đọc bằng `tools/ovl_watch.py COMx`. Khung gửi ở vòng main sau vòng tính RMS để bộ đếm đã được cập nhật.
- **Test tải động cơ cửa, xả (log `tools/logs/ovl_20261208/`):** 113 s, 7 lần khởi động, 0 lần cắt, 0 mất khung.
  - Dòng khởi động nhẹ: đỉnh 4,1–4,55 A (110–122 %), chỉ 60–80 ms. Bộ đếm cao nhất: 105 % 4/100, 110 % 3/80, 120 % 1/60. Với bảng cũ động cơ này cũng không bị cắt.
  - Chạy ổn định 3,70–3,82 A, **sát mức 100 % (3,73 A)**, cách bậc 105 % (3,92 A) chỉ 3–5 %. RMS từng cửa sổ dao động vài % nên bộ đếm 105 % nhảy lên 1–4 rồi tự trừ. Bảng cũ (12 cửa sổ) dễ cắt oan hơn nhiều khi tải này nóng lên.
- **Chưa test:** tải 4,2–4,5 A liên tục (phải cắt 0x01 sau ~1,2–1,6 s); có lưới chạy tải lớn rồi rút lưới (bản sửa memset). Đã merge vào `develop` ngày 2026-12-08 (e220354).

## 16. Bảo vệ relay chuyển nguồn K1: chỉ chuyển khi không có dòng (2026-12-08, nhánh `feature/bao-ve-relay`)

- **Phân tích:**
  - K1 là relay 2 tiếp điểm: hút thì OUT nối lưới (L/N), nhả thì OUT nối inverter (IVT_OUT1/2). Lưới và inverter chỉ chập nhau được qua hồ quang lúc relay đang đảo.
  - Thứ tự FW cũ đã đúng: PWM/PP luôn tắt trước rồi mới đảo relay, cách 1,4–2,5 s. Cầu H khi tắt (`P1.5 = P1.2 = 1`) là cả 4 MOSFET đều khóa, vì gate driver 2ED2103 đảo mức logic.
  - Cửa cuốn mất điện khoảng 1 s là motor không tự chạy lại. Mọi lần relay **đóng** đều xảy ra sau khi đầu ra đã mất điện từ 1,3 s trở lên, nên lúc đóng không có dòng.
  - Relay chỉ phải **cắt dòng** ở những chỗ nhả khỏi lưới trong lúc lưới còn điện: vào tự xả, lưới sụt (`LINE_IN` = 0 mà lưới vẫn còn), và lỗi khi sạc.
  - Lỗi cũ nặng nhất: quá tải hoặc ngắn mạch phía lưới thì `SYS_CHARGE_ERR` (5 s) → `SYS_CHARGE` (2,5 s) → hút relay lại, lặp mãi. Cứ khoảng 7,5 s relay lại đóng rồi cắt dòng lỗi một lần, có thể là nguyên nhân chết relay ngoài hiện trường.
- **Sửa:**
  - `currIdleWin`: đếm số cửa sổ RMS 20 ms liên tục có dòng < `RELAY_IDLE_CURR` = 50 (0,5 A, mức này cắt không gây hồ quang).
  - **Lỗi khi sạc:** thời gian chờ trước khi hút relay lại gấp đôi sau mỗi lần lỗi, tính từ lúc nhả relay: 5, 10, 20, … 1280 s; từ lần lỗi thứ 10 cố định 30 phút. Đếm theo `sysCom.clock.sec`, không đếm vòng main. Trong lúc chờ: vẫn ở `SYS_CHARGE`, relay nhả, vẫn sạc ắc quy, đèn `LED_CHARGE_ERR`, mất lưới thì chuyển sang xả. Mức về 0 khi relay hút ổn định 10 phút hoặc khi mất lưới. Bấm nút thì thử lại ngay nhưng không hạ mức.
  - **Vào tự xả** chỉ khi relay đang hút và dòng nhỏ liên tục 5 s (`RELAY_IDLE_WIN_AUTO` = 250). Ở case 2 kiểm tra lại: nếu cửa vừa chạy thì quay về `SYS_CHARGE`, giữ `chargeState`, relay không đổi trạng thái. Chỗ reset `timeOnline` dời từ case 0 sang lúc nhả relay.
  - **`DIS_WAIT` (lưới sụt):** relay còn hút thì chờ dòng nhỏ liên tục 1 s mới nhả, tối đa `RELAY_WAIT_MAX` = 30000 vòng (khoảng 30 s, một hành trình cửa) rồi nhả bắt buộc. Khi nhả, đặt lại `cnt = SYS_DELAY_RELAY_DIS` để PP vẫn bật sau 1,4 s và PWM sau 2 s. **Bắt buộc phải đặt lại mốc này**: nếu không, relay nhả muộn thì PP/PWM bật ngay sau đó, đúng lúc tiếp điểm còn đang rời khỏi lưới.
  - Trong lúc chờ ở `DIS_WAIT`: dùng ngưỡng quá tải lưới (4,5 A) thay cho ngưỡng xả (3,73 A), vì tải đang chạy bằng lưới, và motor 3,8 A sát ngưỡng xả. Lưới có lại thì quay về `SYS_CHARGE` luôn, relay không đổi trạng thái. `SYS_DIS_ERR` giờ đặt `relayFlag = FALSE`.
  - Ban đầu đặt chờ tối đa 2 s. Test thấy motor 3,8 A chạy lâu hơn nên relay vẫn cắt dòng, vì vậy nâng lên 30 s.
- **Công cụ test** (bản phát hành tắt):
  - `#define TEST_GRID_OVL_LOW`: ngưỡng quá tải lưới 0,5 A, để có tải bất kỳ là cắt.
  - `#define TEST_RELAY`: lệnh UART `AA BB CC DD E5 01/00` giả mất lưới trong khi lưới vẫn có điện (đúng tình huống lưới sụt), `E6` ép vào tự xả; khung UART mỗi 20 ms. Đọc bằng `tools/relay_watch.py COMx` (phím `l` / `k` / `a`).
- **Kết quả test trên bo (log `tools/logs/relay_20261208_145155.csv`):**
  - Lỗi khi sạc (bản `TEST_GRID_OVL_LOW`, tải liên tục): relay hút lại sau khoảng 7,5 / 10 / 20 / 40 / 80 / 160 s. Bấm nút thì hút ngay, lần chờ sau vẫn gấp đôi. Mất lưới hoặc chạy ổn định 10 phút thì về mức 0. Đạt.
  - Giả mất lưới lúc cửa đứng yên: relay nhả ở 0,8 s, dòng khoảng 0. PP bật sau 1,4 s, PWM sau 2,0 s.
  - Giả mất lưới lúc motor chạy 3,57 A: relay giữ hút 5,7 s cho tới khi motor dừng, nhả lúc dòng 0,28 A. Không báo quá tải trong lúc chờ.
  - Tải liên tục 1,27 A: nhả bắt buộc sau 30,9 s. Lưới có lại trong lúc chờ: về sạc, relay không đổi trạng thái, motor không bị ngắt.
  - Ép tự xả lúc motor chạy hoặc lúc có tải liên tục: không vào. Motor dừng được 5 s mới vào, nhả relay lúc dòng khoảng 0.
  - Rút lưới thật: relay nhả ở 0,8 s như cũ.
  - Lúc relay đổi trạng thái, RMS lên khoảng 0,26–0,28 A trong 1 cửa sổ do nhiễu đóng/ngắt. Vẫn dưới ngưỡng 0,5 A nên không ảnh hưởng.
  - Bản chạy thật (đã tắt define test): user chạy thử cắm/rút lưới, cho cửa chạy bằng lưới và bằng inverter, báo OK.
- **Hệ quả cần biết:**
  - Nếu đầu ra UPS có tải chạy liên tục trên 0,5 A thì không bao giờ vào tự xả, và lúc lưới sụt relay phải chờ đủ 30 s mới nhả.
  - Trong 30 s chờ ở `DIS_WAIT`, còi và đèn đã báo đang xả dù tải vẫn chạy bằng lưới.
  - Bỏ tự xả ở case 2 sẽ để lại trong log flash một phiên xả ngắn khoảng 0,3 s. Hiếm gặp.
  - Lỗi trong lúc chờ ở `DIS_WAIT` (`SYS_DIS_ERR` nhả relay) mới chỉ rà code, chưa test.
- **Để sau:**
  - Với lỗi khi sạc, relay buộc phải cắt dòng lỗi. Có thể ra lệnh nhả sao cho tiếp điểm mở đúng lúc dòng qua 0, nhưng cần đo thời gian nhả của K1 trước. Có diode D9 kẹp cuộn dây thì thời gian này dao động vài ms.
  - Phần cứng: mắc zener nối tiếp D9 để relay nhả nhanh hơn; RC snubber hoặc varistor song song tiếp điểm phía lưới; chọn relay chịu được tải motor.

## 17. Trần thời gian bulk, mất lưới khi đang tự xả, bảo vệ lưới khi relay còn hút (2026-12-08, nhánh `fix/bulk-va-tu-xa`)

- **Vấn đề:**
  - Bulk (state 0) chỉ thoát khi `longRMS ≥ Vabs(T) − 40`. Bình hỏng (chập cell, sunfat nặng) không bao giờ lên tới mức này, nên mạch nạp max 1 A mãi.
  - Đang tự xả (`SYS_AUTO_DIS`, inverter chạy, relay đã nhả) mà mất lưới thì máy sang `SYS_DIS` từ `DIS_WAIT`: tắt PP/PWM rồi chạy lại cả trình tự. Đầu ra mất khoảng 2,8 s, cửa đang chạy sẽ dừng.
  - Lưới có lại trong lúc `DIS_WAIT` còn giữ relay thì máy về `SYS_CHARGE`, relay vẫn hút, nhưng 2,5 s đầu (`cnt < SYS_DELAY_RELAY_CHARGE`) main xóa cờ ngắn mạch và không xét quá tải.
- **Sửa:**
  - `BULK_MAX_20MIN` = 60 (20 h). Hết trần mà chưa lên ngưỡng hấp thụ thì sang float (state 2), đặt `bulkTimeout`. Khi `bulkTimeout` = 1 thì bỏ điều kiện nạp lại từ bulk (`Vfloat − 80` trong 60 s), tránh vòng bulk 20 h lặp mãi. Cờ xóa khi mất lưới (vào `SYS_DIS`) hoặc khi bình lên được ngưỡng hấp thụ. Mốc thời gian bulk lấy lại mỗi lần vào `SYS_CHARGE`, nên không cộng thời gian xả. Đếm theo `per20minutes`, nên thời điểm cắt sai lệch tối đa 20 phút.
  - `SYS_AUTO_DIS` case 3, PWM đã bật, mất lưới: đặt `disResume`. Lần vào `SYS_DIS` kế tiếp đi thẳng `DIS_CHECK_LINE` (`cnt = SYS_DELAY_CHECK_LINE`), giữ nguyên PP/PWM/`checkPPflag`. Ngưỡng ngắn mạch và quá tải lúc tự xả đã là của chế độ xả nên không phải nạp lại. Case 0–2 (relay còn hút) và case 3 khi PWM chưa bật vẫn đi `DIS_WAIT` như cũ. `SYS_DIS_ERR` xóa `disResume` (ví dụ lỗi 0x07 ghi đè state cùng vòng).
  - Tách bảo vệ lưới của `SYS_CHARGE` (ngắn mạch + quá tải ngưỡng lưới) thành `chargeGridProtect()`. Gọi cả trong 2,5 s đầu nếu `relayFlag` đang TRUE (từ `cnt > 1`, sau khi đã nạp ngưỡng chế độ nạp).
- **Test trên bo (bản `TEST_RELAY`, log `tools/logs/relay_20261208_154717.csv`):**
  - Ép tự xả, không tải, chờ PWM bật rồi giả mất lưới (2 lần): 7/3 → 1/5 (`DIS_CHECK_LINE`) ngay. Trong ±1,5 s quanh lúc chuyển không mất khung nào và không có khung nào tắt PWM. Không lỗi. Đạt.
  - Như trên nhưng motor cửa đang chạy bằng inverter (3,5 A): dòng giữ 3,49–3,54 A suốt lúc chuyển, motor chạy tiếp, không báo quá tải (Vbat sụt còn 22,9 V do tải). Đạt.
  - Giả mất lưới khi đang tự xả nhưng PWM chưa bật: đi đủ trình tự cũ 0 → 5. Đạt.
  - Motor chạy bằng lưới, giả mất lưới (`DIS_WAIT` giữ relay), bỏ giả mất lưới trước khi motor dừng: về nạp, relay vẫn hút, motor chạy tiếp 3,54 A, không cắt oan dù bảo vệ lưới giờ chạy ngay. Đạt. Chưa thử phía cắt thật trong 2,5 s này (cần bản `TEST_GRID_OVL_LOW`).
  - Trần bulk: test với `BULK_MAX_20MIN` = 1 (20 phút), bình vơi (cùng log). Bật máy 15:51:32 vào bulk ở 25,91 V, nạp max nhưng áp chỉ lên chậm tới 26,66 V. Đúng 16:11:32 (20 phút, mốc `per20minutes` tính từ lúc khởi động) chuyển 0 → 2, không qua hấp thụ. Đạt. Chưa kiểm được phần "không quay lại bulk": sau khi cắt, Vbat 26,66 V vẫn trên ngưỡng nạp lại (`Vfloat − 80` khoảng 26,3 V), nên điều kiện nạp lại không xảy ra dù có cờ hay không. Phần xóa cờ khi mất lưới cũng chưa test. Hai phần này mới chỉ rà code.
- **Hệ quả cần biết:**
  - Bình bị cắt bulk vì hết trần vẫn hiện đèn đầy (float). Báo bình yếu/hỏng làm ở bước sau (`Document/phan_tich_binh_yeu.md`).
  - Mất lưới lúc tự xả mà chưa bật PWM (khoảng 2 s đầu case 3) vẫn ngắt đầu ra khoảng 2,8 s như cũ.

## 18. Giữ nguồn khi reset lúc đang xả (2026-12-08, nhánh `fix/giu-nguon-khi-reset`)

- **Vấn đề:** khi mất lưới, MCU sống nhờ chốt `ON_24V_MCU` (P0.0). Reset bất kỳ (WDT, lệnh lạ, nhiễu) làm chân này thả, `main()` lại ghi `ON_24V_MCU = 0`, máy đứng ở `SYS_INIT` chờ nút, 5V tắt sau khoảng 200 ms. Kết quả: UPS tắt ngang lúc đang cấp điện cho cửa, phải có người bấm nút.
- **Sửa:**
  - Ba biến trong RAM không khởi tạo (`LOG_NOINIT`, `r_log.c`, cùng chỗ `logResf` / `logOffMark`): `disMark` (= `DIS_MARK_MAGIC` 0xD15A khi đang xả), `disRsCnt` / `disRsCntN` (số lần đã tự chạy lại và bản đảo). `cstart` không xóa vùng này, nên giá trị còn qua reset nếu VDD chưa xuống mức POR.
  - `disMarkTask()` mỗi vòng main: ở `SYS_DIS` / `SYS_DIS_ERR` thì đặt dấu (và khởi tạo cặp đếm nếu không hợp lệ). Ở nạp, tự xả, `SYS_STOP`, `SYS_OFF` thì xóa dấu và cặp đếm. Ở `SYS_STARTUP` / `SYS_INIT` không làm gì. Xả ổn định 10 phút (`DIS_RESUME_OK_MS`) thì đếm về 0.
  - Đầu `R_MAIN_UserInit` (việc đầu tiên sau `hdwinit` + `cstart`): tự chạy lại khi **đủ tất cả** điều kiện:
    - RESF có WDT / lệnh lạ / parity RAM / truy cập trái phép (`RESF_RESUME_BITS` 0x96).
    - **Không** có LVD (`RESF_LVD` 0x01).
    - Nút **không** đang bấm (`PB == 0`).
    - Dấu đúng, cặp đếm hợp lệ, `disRsCnt < DIS_RESUME_MAX` (3).
  - Khi tự chạy lại: `ON_24V_MCU = 1`, xóa dấu (dùng một lần, `SYS_DIS` đặt lại), tăng đếm, bỏ `SYS_STARTUP` / `SYS_INIT`, vào thẳng `SYS_DIS` (đủ trình tự `DIS_WAIT` → PWM, vì reset đã tắt PP / PWM / relay). Ở `DIS_WAIT` lúc `cnt` = 100: Vbat < `DIS_RESUME_VMIN` (18 V) thì sang `SYS_STOP`.
  - Log: bit 0x40 trong byte RESF của bản ghi khởi động = đã tự chạy lại. `tools/ups_log.py` in dòng "Reset lúc đang xả: máy tự giữ nguồn…".
  - Test: `#define TEST_WDT_RESET`, lệnh UART `AA BB CC DD E7` làm main treo (ngắt vẫn chạy) → reset WDT. `tools/relay_watch.py` phím `9` (hoặc `w`).
- **Các lỗi gặp khi test (đều do code, đã sửa):**
  1. Cặp đếm `disRsCnt` / `disRsCntN` là RAM rác sau POR, chỉ được khởi tạo khi đi qua nạp / tắt. Bật bằng nút lúc mất lưới thì vào thẳng `SYS_DIS` với cặp đếm sai → lần reset sau không tự chạy lại, máy tắt. Sửa: `SYS_DIS` khởi tạo cặp đếm nếu không hợp lệ.
  2. **Nguy hiểm:** bản đầu nhận mọi RESF ≠ 0, kể cả LVD. Dấu còn trong RAM (máy tắt giữa lúc xả khi test, VDD không về 0 do 5V tụt chậm / USB-TTL cấp ngược). Lần bấm nút bật sau đó MCU thấy reset LVD + dấu → đi đường tự chạy lại, bỏ `STARTUP` / `INIT`. Ở `SYS_DIS`, vòng đầu nút chưa qua lọc nhiễu (đọc là đã thả, `released = TRUE`), nút giữ thêm 0,5 s bị hiểu là bấm tắt → `SYS_STOP`: máy "bấm không lên", lần sau mới bấm được. Bản cũ (`develop`) nạp cùng quy trình thì lên bình thường. Sửa: loại LVD, thêm điều kiện nút không bấm, dấu dùng một lần.
  - Bài học: biến trong RAM không khởi tạo phải coi là rác ở **mọi** đường vào (không chỉ POR), và mọi đường tắt có chủ đích phải xóa dấu. Đường khởi động khác thường phải kiểm cả tình huống người đang bấm nút.
  - Khi test: USB-TTL chỉ nối TX / RX / GND. Chân TX của adapter khi cổng COM chưa mở có thể cấp ngược vào MCU, làm MCU kẹt nửa vời và RAM còn giữ.
- **Test trên bo (bản e521a0b + `TEST_RELAY` + `TEST_WDT_RESET`, log `tools/logs/relay_20261208_164555.csv`):**
  - Bật bằng nút lần đầu sau khi nạp (rút E2 Lite, không USB-TTL): 2/2 lần lên. Đạt.
  - Reset WDT lúc đang xả không tải: khung UART có lại sau khoảng 60 ms, vào thẳng `XA` / `WAIT` (không qua `STARTUP`), PWM bật lại sau khoảng 2,9 s. Đạt.
  - Sau khi tự chạy lại, bấm nút tắt rồi bật: tắt bình thường, bật đi qua `STARTUP` → `INIT`. Đạt.
  - Reset 4 lần liên tiếp: 3 lần tự chạy lại, lần 4 khởi động thường, 5V mất, máy tắt. Bấm nút bật lại bình thường. Đạt.
  - Reset WDT lúc có lưới (5 lần): luôn `STARTUP` → `INIT` → `NAP`. Đạt.
  - Log flash (`tools/ups_log_20261208_165154.bin`): mọi lần tự chạy lại có bản "KHỞI ĐỘNG BẤT THƯỜNG" RESF 0x50 (WDT + bit 0x40) và dòng "Reset lúc đang xả: máy tự giữ nguồn…". Reset lúc có lưới (0x10) và LVD (0x01) không có bit 0x40. Đạt.
  - Reset lúc motor đang chạy bằng inverter: tự chạy lại, motor dừng vài giây (đầu ra mất khoảng 2,9 s), RMS lớn nhất 4,40 A, không lỗi. Đạt (đúng giới hạn đã biết).
  - Lỗi phụ ở log: khi tự chạy lại, máy vào xả ngay vòng đầu nên bản ghi khởi động có Vbat 0,00 V, phiên xả ghi Vbat đầu phiên / thấp nhất 14,4–14,8 V (bộ lọc Vbat chưa lên, dễ đọc nhầm là bình sụt). Sửa: chờ khoảng 50 ms (50 nhịp 1 ms, có `R_WDT_Restart`) trước vòng main khi tự chạy lại. Test lại (`tools/ups_log_20261208_165601.bin`, #88–#89): Vbat 25,18 V, đầu phiên 25,23 V. Đạt.
  - Chưa test: reset do lệnh lạ / lỗi RAM (chỉ rà code).
- **Hệ quả cần biết:**
  - Đầu ra vẫn ngắt khoảng 2,9 s khi tự chạy lại; cửa đang chạy sẽ dừng (cửa cuốn không tự chạy lại sau khoảng 1 s mất điện). Tính năng chỉ tránh UPS tắt hẳn.
  - Reset do LVD lúc đang xả (bình sụt làm 5V tụt) không tự chạy lại: cố ý, vì lúc đó nguồn không đủ.
  - Mất trạng thái quy tắc 4 h không tải (`battMinCal`) và `errCnt` sau khi tự chạy lại.
  - Lúc reset, các chân cầu H / PP thả nổi trong vài ms khi bus HV đang có áp. Test không thấy hiện tượng lạ, nhưng nên kiểm điện trở kéo trên sơ đồ.

## 19. Báo AQ yếu bằng R\*: chụp số đo phải trước lúc máy cắt `0x03` (2026-12-10, nhánh `feature/bao-binh-yeu`)

- **Hiện tượng:** phát lại log bàn thử (`tools/logs/relay_20261209_*.csv`) qua `r_log.c` thật trong bộ mô phỏng PC. Bản đầu chụp Vtai / Iac ở 1,5 s sau khi motor chạy, và **không có lần đo nào cho cặp AQ hỏng nặng (cặp 2)**.
- **Nguyên nhân:** bình hỏng nặng sụt dưới `vbatMIN` (19,2 V) ngay khi motor chạy. Bảo vệ AQ yếu cắt `0x03` sau 1 s, nên lần chạy chỉ dài 0,96 s. Mốc 1,5 s (lấy theo `rint_calc.py`, vốn đo bình tốt) không bao giờ tới. Tức là phép đo bỏ sót đúng loại bình cần bắt.
- **Sửa:** chụp ở 0,9 s, trung bình 0,4–0,9 s. Cặp 2 đo được R\* 110 (2,6 lần gốc). Cặp tốt vẫn ổn định ±1,2 %.
- **Bài học:**
  - Mốc thời gian của phép đo phải xét cùng thời gian của các bảo vệ sẽ cắt trong đúng tình huống cần đo.
  - Phải thử thuật toán trên log của mẫu hỏng, không chỉ trên mẫu tốt.
- **Phụ:**
  - Bộ test PC (`tools/test_log`) đã không build được từ khi thêm `disResumeBoot` (`sim.c` thiếu biến). Đã sửa. Mỗi lần thêm biến ngoài cho `r_log.c` phải chạy lại `run_tests.sh`.
  - Cần `ziglang` (`pip install --target <thư mục> ziglang`, rồi đặt `PYTHONPATH`).
- **Lưu ý khi thử trên bo:** firmware chỉ đo khi phiên xả bắt đầu từ float (`chargeState` = 2). Vừa nạp code thì máy chạy bulk / hấp thu khoảng 4 h. Rút lưới lúc đó thì không có số đo nào, không phải lỗi.

## 20. Bỏ báo AQ yếu theo R\*, chuyển sang dung lượng ở dòng motor (2026-12-10, nhánh `feature/bao-binh-yeu`)

- **Vì sao bỏ R\*:**
  - R\* phụ thuộc tải. Cùng một bình (cặp 3), đèn 100 W cho R\* khoảng 2 lần motor, tức chạm ngưỡng báo dù bình không đổi.
  - Số gốc lấy nhầm tải (khách thử, nhà máy thử) thì hỏng cả phép so.
  - R\* không bắt được cặp 3.
- **Thay bằng "cắt `0x03` sớm":** bị bảo vệ AQ yếu cắt khi mới dùng < 1,5 Ah ở dòng motor thì báo. Không cần số gốc, không phụ thuộc loại tải.
  - Mốc bình mới (cặp 4) khoảng 5,1 Ah. Cặp 2 và cặp 3 bị cắt dưới 0,8 Ah.
- **Bài học:**
  - Chỉ số dùng để báo phải so được giữa các lần đo **mà không cần biết tải**, hoặc tải phải cố định (tải giả).
  - Trước khi chốt một chỉ số, thử thay loại tải trên cùng một bình xem chỉ số đổi bao nhiêu.
- **Phụ:** bộ phát lại CSV (`sim csv`) từng đọc nhầm cột `day` thành `err`, nên mọi lần cắt `0x03` bị bỏ qua. Khi kết quả phát lại "không có gì xảy ra", kiểm lại bộ đọc trước khi kết luận về firmware.

## 21. NGHIÊM TRỌNG: đọc RAM không khởi tạo → reset do parity RAM, bấm nút không lên máy (2026-12-16, nhánh `fix/parity-ram-noinit`)

- **Hiện tượng:** cắm bình 27 V, không lưới, bấm nút: không có còi, 3 LED nháy theo nhịp khoảng 1,4 s, máy như bị reset liên tục. Bản `829109f` (trước bước giảm ROM) cũng bị, nên không phải do bước 0 / `-far_rom`. Tắt LVD (bản D) vẫn bị.
- **Cách tìm:** bản chẩn đoán F đẩy mã ra TOOL0 (`AA 52 <RESF>`, `I` sau `logInit`, `E` hết init, `S <state>`), đọc bằng USB-TTL. Lần đầu RESF 0x00 (POR). Sau đó cứ khoảng 1,4 s lại reset với **RESF 0x04 = lỗi parity RAM**, luôn đúng lúc bấm nút chuyển `SYS_INIT` → `SYS_DIS`.
- **Nguyên nhân:** `disMarkTask()` (`r_main.c`) ở `SYS_DIS` đọc `disRsCnt` / `disRsCntN` để kiểm cặp đảo bit (`disRsCnt != ~disRsCntN`). Hai biến này nằm ở section `LOG_NOINIT` (cstart không xoá), sau POR chưa từng được ghi. **RL78 đọc một ô RAM chưa từng ghi thì bit parity sai → reset (RPERF, RESF bit 2)**, trước khi kịp so sánh. Nút vẫn đang giữ nên sau reset lại vào `SYS_DIS` và lại reset: vòng lặp.
  - Đoạn kiểm này thêm ở `2a90a78` (mục 18) chính để chống "RAM rác", nhưng chỉ đúng với vi điều khiển không có parity RAM. Trên RL78, đọc RAM rác đã là lỗi.
  - Test ngày 08/12 vẫn đạt vì RAM được giữ qua các lần tắt (USB-TTL / E2 Lite cấp ngược nguồn vào MCU, xem mục 18). Hôm nay tắt nguồn hẳn → RAM rác thật → lộ lỗi.
  - Cùng loại lỗi: `logOffMark` (đọc trong `logTask` khi RESF = 0x01, mà lần cấp nguồn đầu thường có cờ LVD) và `disMark` / `disRsCnt` (đọc trong `R_MAIN_UserInit` sau reset WDT / lệnh lạ / parity).
- **Mức nguy hiểm:** ra hiện trường thì sau một lần mất nguồn hoàn toàn (bình tháo ra, cầu chì đứt, bình cạn) **máy có thể bấm không lên khi mất lưới**, đúng lúc cần UPS. Lỗi parity còn là 1 trong các cờ "được tự chạy lại" của mục 18, nên có thể chồng lỗi.
- **Sửa:** `logNoinitCheck()` (`r_log.c`) gọi đầu tiên trong `R_MAIN_UserInit`, trước mọi lần đọc: đặt `RPECTL = 0x80` (`RPERDIS = 1`: lỗi parity chỉ bật cờ `RPEF`, không reset), đọc thử cả 4 biến bằng con trỏ `volatile` (đọc đủ mọi byte), nếu `RPEF = 1` thì ghi lại mặc định (`logOffMark = 0`, `disMark = 0`, `disRsCnt = 0`, `disRsCntN = 0xFF`), rồi `RPECTL = 0x00` (bật lại reset parity cho phần RAM còn lại). Ghi xong thì parity đúng, các lần đọc sau an toàn. Kiểm magic / cặp đảo bit cũ vẫn giữ để bắt RAM rác có parity tình cờ đúng.
- **Thử trên bo (2026-12-16, bản test `T_rac`: còi kêu dài 0,4 s khi `RPEF` bật, và mỗi lần khởi động cố tình ghi rác giá trị: `disMark = DIS_MARK_MAGIC`, `disRsCnt = 0x37` / `disRsCntN = 0x00`, `logOffMark = LOG_OFF_MAGIC`):**
  - Lần bật đầu sau khi bo mất nguồn lâu: kêu dài (RAM rác parity thật), máy lên bình thường. Đạt.
  - Tắt máy bằng nút rồi bật lại, hay nạp lại firmware: **không** có RAM rác. VDD để thả nổi khi tắt, SRAM giữ dữ liệu ở áp rất thấp (dưới ngưỡng POR) trong thời gian dài. Muốn có RAM rác phải xả hẳn 5V.
  - Chập 5V xuống GND khi máy đang chạy (bất đắc dĩ, có rủi ro cho ổn áp / tầng công suất): lần nào cũng kêu dài và máy vẫn chạy. Đạt.
  - Rác giá trị có parity đúng (mọi lần bật của bản test): máy lên, chạy bình thường, không treo. Đạt.
- **Bài học:**
  - **Trên RL78 (có parity RAM), không bao giờ đọc một biến chưa ghi**, kể cả để "kiểm xem có phải rác không". Biến ở section không khởi tạo phải được kiểm một lần lúc khởi động với `RPERDIS = 1` rồi xem `RPEF`.
  - Test tính năng dùng RAM giữ qua reset phải có bước **tắt nguồn hẳn**: rút E2 Lite, rút USB-TTL, tháo bình vài giây, rồi mới bấm nút.
  - Reset lặp không rõ lý do: đọc RESF đầu tiên (đẩy ra TOOL0), đừng đoán theo hiện tượng LED. Mất cả buổi thử bản A/B/C/D theo phỏng đoán trước khi đọc RESF.

## 22. Giảm ROM để bản D vừa 16 KB (2026-12-16, nhánh `fix/thieu-rom-ban-d` → `fix/khung-uart-fct` → `fix/den-ban-d`)

- **Bối cảnh:** sau tính năng báo AQ yếu, D1000 / D2000 tràn ROM (~534 / 454 B), P1000 chỉ còn 75 B.
- **Đã làm (ROM trống bản phát hành, P1000 / D1000):** gốc 75 / tràn → hiện tại 1332 / 877 B.
  - Bỏ `-far_rom` trong `.cproject` (đặt từ 2022, không cần cho chip 16 KB): khoảng 1 KB, lợi lớn nhất.
  - Gọn `r_log.c`: bỏ chuyển đổi bộ đếm 32 B (chưa bản phát hành nào có), gộp hàm trùng, bỏ phép `%`; bỏ bitmap byte đã ghi, đọc thẳng data flash (`img` khác `0xFF` mà flash còn `0xFF` = cần ghi). Định dạng và thứ tự ghi giữ nguyên: 19 ảnh flash mô phỏng giống hệt từng byte.
  - Bỏ hàm / biến không ai dùng (~120 B), viết gọn đèn bản D (151 B, chạy song song bản cũ trên PC 3 triệu lần gọi, `D0`–`D2` giống hệt).
- **Không làm:** ghi bản ghi log một lần (mất mốc cuối phiên chết / ngắn mạch khi máy chết), bỏ dữ liệu log (bước 2), tối ưu linker `-optimize=branch,symbol_delete` (~208 B, đổi mã máy toàn chương trình). Để dành khi cần thêm chỗ.
- **Phát hiện phụ:**
  - **Khung UART0 500 ms là giao diện máy test FCT**: `ab79de9` đã tắt nhầm để lấy ROM (và `LOG_DUMP_P40` bỏ `R_UART0_Send`) → bản mới làm FCT không đọc được. Đã khôi phục nguyên dạng V9.2.1 (13 byte, không checksum), đọc trên bo đúng, chu kỳ ~500 ms.
  - **Bản D: `warnTask` ghi `LED_RED = 1` mà `LED_RED` là chân `D0` của mạch quét đèn D** → khi báo AQ yếu sáng sai đèn. Lỗi nằm im vì bản D tràn ROM nên chưa từng build. Sửa: bản D đặt cờ `ledWarnD`, `ledDmoi` bật đèn đỏ trong vòng quét.
- **Thử trên bo P1000:** log cũ đọc đúng, phiên xả có motor, quá tải, ngắn mạch đầu ra (phát hiện 1 mẫu ~150 µs, retry 3 lần rồi chốt `0x04`), máy chết giữa phiên giữ mốc cuối, xoá log bằng nút, khung FCT. Đạt. **Chưa thử: bo D, máy FCT thật.**
- **Bài học:**
  - Trước khi bỏ một chức năng để lấy ROM, hỏi chức năng đó có ai bên ngoài dùng không (máy test, phần mềm). Khung UART "để theo dõi" hoá ra là giao diện FCT.
  - Option biên dịch cũ (`-far_rom`) có thể tốn cả KB: đo trước khi sửa code.
  - Mỗi biến thể build (P/D, 1000/2000) phải build được ở mọi commit; biến thể không build được thì lỗi của nó nằm im (đèn D).
  - Chân dùng chung (đèn thường / mạch quét D) phải được ghi qua một chỗ duy nhất.
