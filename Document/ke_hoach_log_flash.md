# Kế hoạch: lưu log lỗi vào data flash (UPS V9)

Mục tiêu: khi máy về bảo hành, đọc log ra là phán đoán được nguyên nhân. Tập trung vào 3 lỗi:
1. Ngắn mạch giả (bảo vệ tác động khi không có ngắn mạch thật).
2. Ngắn mạch thật nhưng cắt chậm, làm chết MOSFET cầu H.
3. Chết push-pull (PP).

MCU R5F104AA: data flash 4 KB = 4 block × 1 KB (0xF1000–0xF1FFF), ghi từng byte, xóa theo block, khoảng 1 triệu lần xóa mỗi block.

---

## 1. Bố trí 4 KB

```
Block 0 ┐
Block 1 │ Sự kiện: 64 B/bản, tối đa 48 bản, luôn giữ được ít nhất 32 bản
Block 2 ┘
Block 3   Bộ đếm: 32 B/bản, ghi nối tiếp, chỉ bản mới nhất có giá trị
```

- **Sự kiện** = nhật ký từng lần lỗi, có đủ chi tiết, nhưng chỉ giữ những bản gần nhất.
- **Bộ đếm** = tổng số lần của từng loại lỗi, tính từ lúc xuất xưởng, không bao giờ mất do tràn.

### Khi tràn

- **Sự kiện:** ghi xoay vòng qua block 0 → 1 → 2 → 0. Block kế tiếp luôn được xóa sẵn từ trước, lúc máy rảnh, nên khi có lỗi thì ghi ngay, không phải chờ xóa.
- **Bộ đếm:** block 3 chứa được 32 lần cập nhật. Khi đầy, chỉ xóa rồi ghi lại khi máy đang nạp (có lưới, nguồn ổn định). Nếu block đầy đúng lúc đang xả, giữ số trong RAM và đợi đến lúc nạp mới xóa.
- **Giữ chỗ cho lỗi hiếm:** ngắn mạch đã phục hồi sau retry chỉ ghi bản chi tiết tối đa 1 lần/giờ; các lần khác chỉ cộng bộ đếm. Các lỗi chốt lỗi, PP, chết đột ngột và khởi động bất thường thì luôn được ghi.

### An toàn khi mất điện

- Mỗi bản có CRC. Byte "loại bản ghi" được ghi sau cùng, dùng làm dấu commit; 0xFF nghĩa là bản chưa ghi xong và sẽ bị bỏ qua.
- Bản phiên xả được ghi dần từng byte mốc (milestone). Máy có chết giữa chừng thì vẫn biết phiên đã chạy tới đâu.
- Lúc khởi động, firmware quét flash, tìm bản có số thứ tự lớn nhất để biết chỗ ghi tiếp, rồi kiểm tra phiên xả trước đã được đóng chưa.

### Thời điểm ghi

Thao tác flash chạy nền, ngắt ADC và UART vẫn giữ nhịp, nên được ghi ở mọi trạng thái, kể cả khi PWM đang chạy. Nguồn MCU giữ được đủ lâu sau sự cố (anh đã xác nhận), nên lỗi được ghi ngay khi xảy ra, không cần chờ.

| Bản ghi | Ghi lúc nào |
|---|---|
| Ngắn mạch | Ngay sau lần cắt đầu (khoảng 2 ms); mỗi xung retry ghi thêm 2 B; khi kết thúc đợt ghi kết quả và CRC |
| Phiên xả: mở | Vừa vào `SYS_DIS` (`DIS_WAIT`) hoặc `SYS_AUTO_DIS` (`autoDisState = 0`), lúc PP và cầu H còn tắt |
| Phiên xả: mốc | Ngay khi đạt mốc, mỗi mốc 1 byte, chỉ ghi lần đầu đạt mốc đó trong phiên |
| Phiên xả: đường HV/Vbat | 150 ms sau khi bật PP |
| Phiên xả: đóng | Khi rời phiên sang `SYS_CHARGE`, `SYS_STOP` hoặc `SYS_OFF`. `SYS_DIS_ERR` rồi quay lại `SYS_DIS` vẫn tính là cùng một phiên |
| Lỗi PP | Ngay khi `checkPP()` báo lỗi |
| Lỗi khác | Ngay khi chuyển sang trạng thái lỗi |
| Khởi động bất thường | Khi `SYS_STARTUP` kết thúc (khoảng 0,5 s sau khi bật, lúc đã biết có ở chế độ test hay không) |
| Bộ đếm | Sau mỗi bản ghi sự kiện, khi đóng phiên xả, và cứ 6 giờ chạy một lần |

Bản ghi được dựng trong RAM trước (hàng đợi 2 bản × 64 B), rồi main ghi dần sang flash vài byte mỗi vòng 1 ms.

### Thời điểm xóa

| Xóa gì | Lúc nào |
|---|---|
| Block sự kiện kế tiếp (xóa sẵn) | Ngay khi con trỏ ghi chuyển sang block mới thì đánh dấu "cần xóa block kế tiếp". Xóa ở lúc rảnh đầu tiên (`SYS_CHARGE`, `SYS_OFF`, `SYS_STOP`). Nếu chưa kịp xóa mà đã cần ghi, xóa ngay lúc đó, còn bản ghi chờ trong hàng đợi RAM |
| Block bộ đếm (khi đầy) | Chỉ khi đang `SYS_CHARGE` và relay đã đóng ổn định. Xóa xong ghi lại bộ đếm ngay. Nếu đầy lúc đang xả thì giữ số trong RAM, đợi đến lúc nạp |
| Toàn bộ 4 block | Chỉ khi nhận lệnh `F2 5A`. Xóa xong ghi một bản bộ đếm toàn số 0 |

Không bao giờ ghi hoặc xóa trong lúc đang dump (`F1`) và khi ở chế độ test.

---

## 2. Định dạng bản ghi sự kiện (64 B)

```
[ header 8 B ][ dữ liệu 54 B ][ CRC 2 B ]
```

| Header | Byte |
|---|---|
| Loại bản ghi (ghi sau cùng = commit) | 1 |
| Số thứ tự `seq` | 2 |
| Số phút chạy tích lũy (board không có RTC) | 3 |
| `sysState` (4 bit) và trạng thái con (4 bit): `disState`, `autoDisState` hoặc `chargeState` | 1 |
| Checksum header | 1 |

Quy ước mã hóa 1 byte:
- Mẫu dòng: `(ADC−512)/4`, kiểu int8 có dấu.
- Vbat: `(Vbat−1800)/5`, độ phân giải 50 mV, dải 18–30,7 V.
- HV: `HV_data.RMS/2`.

### Loại 1: Ngắn mạch (mỗi đợt một bản)

Một đợt gồm lần cắt đầu tiên và các lần retry.
- Ngay sau lần cắt đầu (khi đã đủ 8 mẫu sau cắt, khoảng 2 ms): ghi header, dữ liệu xung đầu và byte loại.
- Mỗi xung retry: ghi bổ sung 2 byte của xung đó.
- Khi đợt kết thúc (phục hồi = yên 1 s, chốt 0x04, hoặc `CHARGE_ERR`): ghi byte kết quả và CRC.
- CRC vẫn là 0xFFFF nghĩa là **máy chết ngay giữa đợt ngắn mạch**. Bản thân điều này đã là dấu hiệu quan trọng.

| Dữ liệu | Byte |
|---|---|
| Chế độ (xả / tự xả / nạp) | 1 |
| Mức đã cắt (0–4) | 1 |
| Độ trễ: số mẫu từ lúc dòng ≥ 220 đến lúc cắt | 1 |
| Đỉnh dòng (ADC; ≥ 508 nghĩa là đã bão hòa) | 2 |
| Số ms từ lúc bật PWM | 2 |
| Số ms từ lúc đổi relay | 2 |
| Vbat; HV trước khi cắt; HV 1 ms sau khi cắt | 6 |
| RMS dòng của chu kỳ trước | 2 |
| Vị trí trong nửa chu kỳ (giá trị thô bộ đếm TRD1) | 2 |
| 16 mẫu dòng trước khi cắt (2,4 ms) | 16 |
| 3 mẫu xác nhận 50 µs | 3 |
| 8 mẫu dòng sau khi cắt (1,2 ms) | 8 |
| Số xung trong đợt; với xung 2–3: Δt (ms) và đỉnh | 5 |
| Kết quả đợt (ghi khi kết thúc đợt) | 1 |
| Dự phòng (để dành cho comparator phần cứng sau này) | 2 |

### Loại 2: Phiên xả (mỗi lần xả hoặc tự xả một bản)

| Dữ liệu | Byte | Ghi khi nào |
|---|---|---|
| Loại phiên (xả / tự xả), Vbat lúc bắt đầu, nhiệt độ | 4 | Lúc mở phiên ở `DIS_WAIT` (PP và cầu H còn tắt) |
| 6 mốc: relay, PP bật, HV đạt, PWM bật, chạy ổn 1 s, ngắn mạch lần đầu | 6 | Ghi từng byte khi đạt mốc |
| HV tại 5 / 10 / 20 / 50 / 100 / 150 ms sau khi bật PP | 6 | Sau 150 ms |
| Vbat tại các mốc thời gian đó | 6 | Sau 150 ms |
| Lý do kết thúc, thời lượng (phút) | 3 | Lúc đóng phiên |
| Vbat thấp nhất, HV thấp nhất khi có tải, HV cao nhất, RMS lớn nhất | 8 | Lúc đóng phiên |
| Số xung ngắn mạch đã phục hồi | 1 | Lúc đóng phiên |
| *(phần còn lại để trống)* | 20 | |

CRC của bản phiên xả được ghi lúc đóng phiên. Nếu CRC vẫn là 0xFFFF thì phiên chưa được đóng, tức máy đã chết hoặc mất nguồn giữa chừng.

### Loại 3: Lỗi PP (0x05, kể cả khi tự xả)

| Dữ liệu | Byte |
|---|---|
| Thời gian PP đã chạy (giây) | 3 |
| Vbat, HV lúc lỗi | 4 |
| Có retry ngắn mạch trong 1 s trước đó không | 1 |
| 15 điểm cách nhau 10 ms (150 ms trước lỗi): HV, Vbat, dòng, mỗi giá trị 1 B | 45 |
| Dự phòng | 1 |

### Loại 4: Khởi động bất thường

Chỉ ghi khi reset do WDT, LVD, lệnh lạ…, hoặc khi phiên xả trước chưa được đóng. Bật nguồn bình thường thì chỉ cộng bộ đếm.

Ngoại lệ: reset LVD do tắt máy bằng nút không tính là bất thường. Ở `SYS_OFF` máy nhả `clearPowerMCU_ON()`, 5V của MCU tụt từ từ nên chắc chắn có reset LVD. Khi ở `SYS_OFF`, firmware đặt dấu `logOffMark = LOG_OFF_MAGIC` trong RAM không khởi tạo (`LOG_NOINIT`). Khi khởi động, nếu `RESF == 0x01` (chỉ có LVD) và dấu còn thì coi như bật nguồn bình thường: không cộng bộ đếm LVD, không ghi bản. Dấu còn đọc được vì LVIRF = 1 nghĩa là VDD chưa xuống dưới POR nên RAM vẫn giữ. Dấu được giữ qua `SYS_STARTUP`/`SYS_INIT`, vì khi 5V đang tụt máy có thể reset LVD nhiều lần. Dấu bị xóa ngay khi máy vào trạng thái chạy thật (nạp, xả…), nên sụt nguồn thật sau đó vẫn được ghi.

| Dữ liệu | Byte |
|---|---|
| `RESF` (nguyên nhân reset) | 1 |
| Số thứ tự của phiên chưa đóng, mốc cuối mà phiên đó đã đạt | 3 |
| Vbat lúc khởi động, lúc đó có lưới hay không | 3 |
| *(phần còn lại để trống)* | 47 |

### Loại 5: Lỗi khác (quá tải 0x01, ắc quy yếu 0x03, xả quá giờ 0x06, quá tải khi có lưới)

| Dữ liệu | Byte |
|---|---|
| Mã lỗi, chế độ, bậc quá tải (0–7) | 3 |
| Vbat, HV, RMS dòng lúc lỗi | 6 |
| RMS dòng của 16 chu kỳ gần nhất (320 ms) | 16 |
| Vbat của 16 chu kỳ đó | 16 |
| Bộ đếm `overRMScnt[0..7]` lúc lỗi | 8 |
| `longRMS` của Vbat | 2 |
| Thời gian đã xả (phút) | 2 |
| Ngưỡng ắc quy yếu đang áp dụng (19,2 V hay 23,8 V) | 1 |

---

## 3. Định dạng bộ đếm (32 B)

Tất cả bộ đếm dừng ở giá trị lớn nhất, không quay vòng về 0.

| Dữ liệu | Byte |
|---|---|
| Dấu bản ghi, số thứ tự | 3 |
| Số phút chạy tích lũy | 3 |
| Số phút xả tích lũy | 3 |
| Số lần bật PP | 2 |
| Số đợt ngắn mạch đã phục hồi (khi xả) | 2 |
| Số lần ngắn mạch khi nạp | 1 |
| Số lần chốt lỗi 0x04 | 1 |
| Số lần khóa STOP do ngắn mạch | 1 |
| **Tổng số xung ngắn mạch cầu H đã chịu** | 2 |
| Số lần mẫu xác nhận mức 0 bị loại (nhiễu hoặc nạp tụ đã được lọc) | 2 |
| Số lần lỗi PP, 0x01, 0x03, 0x06, quá tải khi có lưới | 5 |
| Số lần reset do WDT, do LVD, do nguyên nhân khác | 3 |
| Số phiên xả chết đột ngột | 1 |
| Đỉnh dòng ADC lớn nhất từng gặp (/2) | 1 |
| CRC | 2 |

Bộ đếm được ghi khi có sự kiện lỗi, khi đóng phiên xả, và cứ 6 giờ một lần (để cập nhật số phút chạy).

---

## 4. Khi nào không ghi (chế độ test)

Không ghi gì vào flash, kể cả sự kiện lẫn bộ đếm, khi có một trong hai điều kiện:

- **`timeOfChargeState == 0`.** Điều kiện này bao cả 2 cách vào chế độ test đã có sẵn:
  - kéo P1.0 xuống thấp lúc khởi động;
  - gửi lệnh UART `AA BB CC DD EE`.
- **`#define LOG_DISABLE`** trong `r_cg_userdefine.h`, dùng cho bản build chỉ để test. Bản phát hành phải tắt define này.

Ghi chú:
- Bản ghi khởi động bất thường chỉ được ghi sau khi `SYS_STARTUP` kết thúc, tức đã biết P1.0 có được kéo xuống hay không.
- Với lệnh `EE`: những gì xảy ra trước khi lệnh tới vẫn bị ghi. Muốn không ghi gì từ đầu thì dùng P1.0 hoặc `LOG_DISABLE`.
- Chế độ test nằm trong RAM; reset là máy trở lại ghi log bình thường.
- Ở chế độ test vẫn đọc được log.

---

## 5. Đọc log

Toàn bộ lệnh UART (chung UART0, khung `AA BB CC DD <lệnh>`):

| Lệnh | Việc | Có trong bản phát hành? |
|---|---|---|
| `EE` | Vào chế độ test (không ghi log) | Có (đã có sẵn) |
| `E1 <T>` | Giả lập nhiệt độ | Không (`TEMP_TEST_OVERRIDE`) |
| `E2 <n>` / `E3 <n>` / `E4 <n>` | Ép `chargeState` / Kp / Ki | Không (`TEST_FORCE_FLOAT`) |
| **`F1`** | **Dump 4 KB** (sự kiện và bộ đếm), khoảng 0,4 s ở 115200 | **Có (mới)** |
| **`F2 5A`** | **Xóa toàn bộ log** (dùng khi xuất xưởng) | **Có (mới)** |

- `F1` và `F2`: chạy được ở mọi trạng thái, miễn cầu H không chạy PWM (`sysDis.PWMflag == FALSE`). Dump tạo 4096 ngắt UART trong khoảng 0,4 s, nên không cho chen vào ngắt ADC bảo vệ ngắn mạch lúc cầu H đang chạy. Nếu PWM bật lên giữa lúc dump thì dừng dump ngay. Trong lúc dump, khung UART test (cả `UART_FAST_VBAT`) và việc ghi flash tạm dừng; dump quá 2 s thì tự bỏ.
- Khung test 500 ms thêm 1 byte trạng thái log: đang tắt ghi (lý do: test hoặc define) và lỗi flash.
- Script Python trên PC: tách sự kiện và bộ đếm, kiểm CRC, sắp xếp theo số thứ tự, in bảng và kết luận gợi ý theo mục 6.

---

## 6. Cách phán đoán (script in ra gợi ý)

| Lỗi | Dấu hiệu |
|---|---|
| **Ngắn mạch giả** | Retry phục hồi được, RMS sau đó bình thường. Chỉ 1–2 mẫu vọt rồi giảm. Cắt ngay sau sườn xung. Cắt trong 100 ms đầu sau khi bật PWM, RMS trước gần 0. Số mẫu xác nhận bị loại tăng nhanh. Ở chế độ nạp: cắt ngay sau khi đổi relay. |
| **Ngắn mạch thật, cắt chậm** | Độ trễ ≥ 2 mẫu (≥ 300 µs), đỉnh 508. **Đã cắt mà dòng không về 0, hoặc HV sụt sau khi cắt.** Bộ đếm "xung cầu H đã chịu" cao. Phiên sau cắt mức 0 ngay khi bật PWM dù không tải, hoặc chết đột ngột ở mốc PWM bật. |
| **Chết PP** | HV không lên hoặc lên chậm sau khi bật PP. Phiên chết đột ngột ở mốc "PP bật" (kèm reset do LVD). Vbat sụt sâu khi bật PP. PP chết khi đang chạy mà ngay trước đó có retry ngắn mạch (PP vẫn được giữ bật trong lúc retry). |
| **Ắc quy yếu giả** | Thời gian xả ngắn và Vbat không sụt mạnh theo dòng, nhưng đang dùng ngưỡng 23,8 V (chế độ không tải). |

---

## 7. Danh sách việc

### Bước 0: dọn code cũ không dùng
- [ ] Xóa các prototype không có thân: `sendToDataFlashBuffer`, `readDataFlashBlock`, `dataFlashHandle1`, `startWriteToEEP1`, `startReadFromEEP1`, `setDataOut` (`r_cg_userdefine.h`, `r_main.c`).
- [ ] Xóa kiểu `comDataFlash_t`, `uartData_t` và biến `receivedData`.
- [ ] Xóa các mảng RAM `currentRMSsave`, `currentAVEsave`, `currentADCsave`, `vbattRMSsave`, `vbattAVEsave`, `vppAVEsave` cùng bộ đếm của chúng và các khối ghi trong ISR ADC. Tiết kiệm khoảng 340 B RAM.
- [ ] Xóa `currentAve`, `trieuHV`, `mySqrt`.
- [ ] Build, kiểm tra 0 lỗi và logic bảo vệ không đổi.

### Bước 1: thư viện FDL
- [ ] Tích hợp RL78 Data Flash Library Type 04 (pico) cho CC-RL (anh tải từ Renesas).
- [ ] Viết lớp thấp gồm đọc, ghi byte, xóa block, chạy theo máy trạng thái không chặn và được gọi mỗi vòng main 1 ms.
- [ ] Đo trên oscilloscope: thời gian ghi 1 byte và xóa 1 block. Kiểm tra nhịp ADC 50 µs/150 µs không đổi và `__halt()` trong vòng main không ảnh hưởng thao tác flash.

### Bước 2: lớp log
- [ ] Quét flash lúc khởi động: tìm `seq` lớn nhất, chỗ ghi tiếp, bản bộ đếm mới nhất, phiên chưa đóng.
- [ ] Vòng ghi sự kiện 3 block, luôn xóa sẵn block kế tiếp.
- [ ] Bộ đếm ở block 3, chỉ xóa khi đang `SYS_CHARGE`.
- [ ] CRC, byte commit, giới hạn 1 bản/giờ cho ngắn mạch đã phục hồi.
- [ ] Điều kiện không ghi: `timeOfChargeState == 0` hoặc `LOG_DISABLE`.

### Bước 3: chụp dữ liệu
- [ ] ISR ADC: vòng 16 mẫu dòng có dấu, 3 mẫu xác nhận, 8 mẫu sau khi cắt, độ trễ, đỉnh, vị trí TRD1, HV sau khi cắt.
- [ ] Main: vòng 15 điểm × 10 ms (HV, Vbat, dòng); vòng 16 chu kỳ (RMS, Vbat); 6 điểm HV/Vbat sau khi bật PP.

### Bước 4: các bản ghi
- [ ] Ngắn mạch (xả, tự xả, nạp).
- [ ] Phiên xả có mốc (`SYS_DIS`, `SYS_AUTO_DIS`).
- [ ] Lỗi PP (kể cả nhánh `backToChargeSystem()` trong `SYS_AUTO_DIS`).
- [ ] Khởi động bất thường (đọc `RESF` ngay đầu chương trình, ghi sau `SYS_STARTUP`).
- [ ] Lỗi khác (0x01, 0x03, 0x06, quá tải khi có lưới).

### Bước 5: UART và script PC
- [ ] Lệnh `F1` (dump) và `F2 <mã>` (xóa).
- [ ] Thêm byte trạng thái log vào khung test (`dataUartOut[23]`, gửi 24 byte).
- [ ] Script Python giải mã và in gợi ý.

---

## 8. Kế hoạch test

1. **Build:** 0 lỗi, kiểm tra cảnh báo mới, ROM/RAM còn dư.
2. **Nhịp ADC và UART:** đo trên oscilloscope trong lúc ghi và xóa flash. Khung test 500 ms không mất byte.
3. **Ngắn mạch thật** (chập dây ở đầu ra) khi xả và khi nạp: bản ghi đúng mức, đúng số xung, đúng kết quả.
4. **Ngắn mạch giả** (tải tụ, adapter, motor có tụ đề): đọc được thời điểm sau khi bật PWM, vị trí TRD1, hình dạng mẫu dòng.
5. **Chết đột ngột:** ngắt nguồn trong lúc đang xả, ở từng mốc (PP, PWM). Lần khởi động sau phải có bản khởi động bất thường đúng mốc.
6. **Mất điện khi đang ghi hoặc xóa flash:** bản đang ghi bị bỏ, các bản khác và bộ đếm còn nguyên.
7. **Tràn vòng:** ghi trên 48 sự kiện và trên 32 lần cập nhật bộ đếm. Thứ tự đúng, giữ được ít nhất 32 sự kiện, bộ đếm không mất.
8. **Chế độ test:** vào bằng P1.0, bằng `EE`, và bằng `LOG_DISABLE`: không có gì được ghi. `F1` vẫn đọc được.
9. **Hồi quy bảo vệ:** ngắn mạch, quá tải, ắc quy yếu, PP; chuyển lưới ↔ xả.

---

## 9. Trạng thái triển khai (04/12/2026)

Đã code xong bước 0–5, build CC-RL 0 lỗi, chưa chạy trên board.

Đã test logic trên PC (`tools/test_log/run_tests.sh`): dịch nguyên `r_log.c` với flash và PFDL giả lập. Flash giả lập báo lỗi nếu ghi đè byte chưa xóa, chạy lệnh mới khi lệnh cũ chưa xong, hoặc đọc flash khi đang chạy lệnh. 14 kịch bản đều qua, 0 vi phạm: xả bình thường có ngắn mạch giả, ngắn mạch thật 3 đợt tới STOP, PP chết giữa phiên rồi khởi động lại (LVD), lỗi PP/quá tải/ắc quy yếu/tự xả, 140 lỗi liên tiếp (vòng giữ 40 bản), mất nguồn giữa lúc ghi, chế độ test, dump, xóa. Test đã bắt và sửa 3 lỗi: xóa block bộ đếm 2 lần, vòng chỉ giữ 24 bản, đỉnh dòng lưu sai tỉ lệ.

Vòng sự kiện: block cũ nhất chỉ được xóa sẵn khi block hiện tại đã đầy, nên luôn giữ 32–48 bản.

| File | Nội dung |
|---|---|
| `src/r_log.c`, `src/r_log.h` | Toàn bộ log: PFDL, vòng sự kiện, bộ đếm, 5 loại bản ghi, dump, xóa. `#define LOG_DISABLE` nằm trong `r_log.h` |
| `src/r_cg_adc_user.c` | Đã xóa các mảng RAM cũ. ISR chụp: 16 mẫu trước, 3 mẫu xác nhận, 8 mẫu sau khi cắt, độ trễ, TRD1, HV; vòng RMS/Vbat 16 chu kỳ |
| `src/r_main.c` | `logInit()` trước `EI()`, `logTask()` mỗi vòng 1 ms, không `__halt()` khi flash đang chạy lệnh, `logAutoDisEnd()` trước mỗi `backToChargeSystem()` của tự xả. Khung UART thêm kênh 13 = trạng thái log |
| `src/r_cg_serial_user.c` | Lệnh `F1` (dump), `F2 5A` (xóa) |
| `src/r_cg_cgc_user.c` | Lưu `RESF` vào biến không bị cstart xóa (`LOG_NOINIT`) |
| `tools/ups_log.py` | Đọc qua UART hoặc file `.bin`, giải mã và in gợi ý |

Dung lượng (CC-RL bị ép `-Olite` do hết license): code tăng khoảng 5 KB, ROM còn trống khoảng 1,7 KB. RAM dùng 909 B / 2,5 KB.

Thêm file mới vào project e2studio: managed build tự nhận `src/r_log.c`. Nếu build bằng tay, `HardwareDebug/src/subdir.mk` và `LinkerFC750_V9.tmp` đã được thêm `r_log`.

---

## 10. Đã xác nhận (04/12/2026)

- **Thời gian MCU còn sống sau sự cố:** đủ lâu. Lỗi được ghi ngay khi xảy ra, không cần cơ chế ghi khẩn.
- **LVD (option byte `0x33`):** chế độ reset. Không ghi được gì lúc nguồn sập; trường hợp này dựa vào mốc đã ghi và bản ghi khởi động bất thường (`RESF` có bit LVD). Reset LVD sau khi tắt máy bằng nút (`SYS_OFF`) bị bỏ qua nhờ dấu `logOffMark` (xem phần bản ghi khởi động).
- **Mã xác nhận cho `F2`:** `0x5A`, tức lệnh xóa là `AA BB CC DD F2 5A`.
