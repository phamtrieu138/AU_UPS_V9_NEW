# Phân tích: phát hiện bình yếu, tự kiểm PP / cầu H, báo cho khách (UPS V9 C750)

Ngày: 2026-12-08. Trạng thái: **phân tích, chưa code**. Các chỗ cần anh quyết ghi ở mục 8.

## 1. Bài toán

- Hỏng hay gặp ngoài hiện trường: **bình yếu** (mất dung lượng, không phồng). Hiện tại chỉ lộ ra khi mất điện thật: cửa không chạy được hoặc UPS cắt sớm.
- PP chết, cầu H hỏng cũng chỉ lộ ra khi mất điện thật.
- UPS lắp trong hộp kỹ thuật của cửa cuốn: LED gần như không ai nhìn thấy.
- Mục tiêu: phát hiện **trước** khi mất điện, báo cho khách theo cách không gây phiền.

## 2. Phần cứng hiện có đo được gì

| Đại lượng | Có | Sai số / giới hạn |
|---|---|---|
| Vbat | Có (ADC 10 bit, 1 count ≈ 50 mV, lọc + trung bình) | Sai số tuyệt đối do cầu phân áp khoảng ±1–2 %, độ lặp tốt |
| Dòng AC đầu ra | Có (CT, RMS mỗi 20 ms) | Đã hiệu chuẩn 0,11075 A/count. Tải méo / PF thấp sai tới khoảng 10 % (anh nhận xét) |
| Dòng DC của bình | **Không** | Phải suy ra từ dòng AC |
| Áp AC đầu ra | **Không** | Không biết inverter có ra đủ áp hay không |
| Nhiệt độ | Cảm biến trong MCU, chỉ đo lúc nạp | Là nhiệt board, không phải nhiệt bình |
| HV (bus DC sau PP) | Có | Dùng để kiểm PP chết (< 35 V) |

## 3. Đo nội trở tương đối của bình

### 3.1. Nguyên lý

Bình VRLA mất dung lượng thì nội trở tăng. Khi motor cửa khởi động lúc đang chạy bằng bình:

```
R* = (Vtruoc − Vtai) / Iac
```

- `Vtruoc`: Vbat trung bình 1 s ngay trước khi motor chạy, lúc dòng còn nhỏ.
- `Vtai`, `Iac`: trung bình trong đoạn motor chạy ổn định, bỏ đoạn khởi động 0,5 s đầu, lấy khoảng 1–2 s tiếp theo.
- `R*` không phải nội trở thật tính bằng ohm. Nó gồm nội trở bình, dây, cầu chì, MOSFET PP, cộng với hệ số đổi từ dòng AC sang dòng DC (áp ra, PF, hiệu suất). Chỉ dùng để **so với chính nó lúc bình còn tốt**.

### 3.2. Vì sao sai số mạch tới 10 % vẫn dùng được

Chia sai số thành hai loại:

| Loại | Ví dụ | Ảnh hưởng tới phép so |
|---|---|---|
| **Cố định theo máy / theo cửa** | Hệ số CT, cầu phân áp Vbat, PF motor, hiệu suất inverter, điện trở dây | **Triệt tiêu**, vì cả số đo hiện tại lẫn số gốc đều nhân cùng một hệ số |
| **Thay đổi giữa các lần đo** | Tải cửa (gió, ma sát, chiều lên/xuống), nhiệt độ bình, SOC, nhiễu | Quyết định độ lặp, phải lọc |

Cái cần là **độ lặp**, không phải độ chính xác tuyệt đối. Số đo từ log có sẵn (`tools/logs/ovl_20261208/ovl_20261208_110505.csv`, motor cửa, cùng một bình):

| Lần | Vtruoc | Vtai | Iac | ΔV | R* (mΩ, giả định Idc ≈ 9,5 × Iac) |
|---|---|---|---|---|---|
| 1 | 26,34 | 23,29 | 3,64 | 3,05 | 88 (áp bề mặt sau nạp đầy, phải bỏ) |
| 2 | 25,37 | 23,03 | 3,76 | 2,34 | 65 |
| 3 | 25,44 | 23,15 | 3,80 | 2,30 | 64 |
| 4 | 25,51 | 23,09 | 3,75 | 2,42 | 68 |
| 5 | 25,50 | 23,05 | 3,76 | 2,45 | 69 |
| 6 | 25,42 | 22,88 | 3,79 | 2,54 | 70 |

- Từ lần 2 trở đi lệch khoảng ±5 % quanh 67.
- ΔV khoảng 2,3–2,5 V, tức khoảng 46–50 count ADC, nên lượng tử hóa dưới 1 %.
- Lần 1 cao giả do áp bề mặt ngay sau nạp đầy. Quy tắc: bỏ các lần đo khi bình mới rời float dưới khoảng 10 phút.

### 3.3. Các yếu tố làm R* thay đổi mà bình không yếu

| Yếu tố | Mức ảnh hưởng (ước lượng) | Cách xử lý |
|---|---|---|
| Nhiệt độ bình | Lạnh thì R tăng, khoảng 1 %/°C dưới 25 °C | Chuẩn hóa về 25 °C bằng nhiệt độ lọc chậm có sẵn (`tempSlow`); VN ít khi dưới 20 °C |
| SOC thấp | R tăng rõ khi SOC < khoảng 50 % | Chỉ lấy lần đo khi đã xả < khoảng 30 % (mất điện < vài giờ, hoặc lúc tự xả) |
| Áp bề mặt | +30 % (lần 1 ở trên) | Bỏ 10 phút đầu sau khi rời float |
| Tải cửa thay đổi | Iac 3,64–3,80 A trong log | Chia cho Iac đã bù phần lớn; chỉ nhận khi Iac trong ±15 % Iac gốc |
| Motor vừa khởi động | Dòng khởi động cao, Vbat dao động | Bỏ 0,5 s đầu, yêu cầu Iac ổn định (lệch < 10 % trong cửa sổ đo) |

### 3.4. Ngưỡng

- Tài liệu theo dõi bình VRLA (ví dụ IEEE 1188) thường coi nội trở tăng 20–50 % so với giá trị ban đầu là dấu hiệu cần theo dõi hoặc thay. Bình gần hết dung lượng thường gấp khoảng 2 lần.
- Với độ lặp ±5 % (thêm các yếu tố ở 3.3, coi như ±10 %), đề xuất:
  - **Cảnh báo bình yếu:** trung vị 3 lần đo hợp lệ gần nhất ≥ **1,5 × R* gốc**.
  - Ngưỡng này phải kiểm lại bằng một bộ bình yếu thật trước khi chốt (mục 8).

### 3.5. Chỉ số thứ hai, không cần số gốc: áp tối thiểu khi motor chạy

- Cái khách quan tâm là "bình có kéo được cửa không". Đo trực tiếp `Vtai` thấp nhất khi motor chạy, so với ngưỡng cắt 19,2 V.
- Lúc tự xả, bình mới xả khoảng 0,1–0,8 Ah nên SOC còn cao. Nếu lúc đó `Vtai` đã xuống dưới khoảng 21,5 V thì khi mất điện vài giờ, bình chắc chắn không kéo nổi cửa.
- Ưu điểm: không cần số gốc, dùng được ngay cho máy đang lắp sẵn bình cũ. Nhược điểm: phụ thuộc tải cửa (cửa nặng thì sụt nhiều hơn). Ngưỡng 21,5 V cũng phải lấy số đo thật để chốt.
- Đề xuất dùng **cả hai**: bình yếu nếu (R* ≥ 1,5 × gốc) **hoặc** (`Vtai` < ngưỡng tuyệt đối).

### 3.6. Lấy số gốc (baseline)

- Số gốc = trung vị 5 lần đo hợp lệ đầu tiên, lưu vào data flash.
- Phải lấy lại khi thay bình. Hai cách:
  - **Tự phát hiện:** 3 lần đo liên tiếp có R* ≤ 0,7 × gốc thì coi là bình mới, lấy lại gốc.
  - **Thợ ra lệnh:** ví dụ giữ nút 10 s lúc có lưới, hoặc lệnh UART.
- Máy chưa có số gốc thì chỉ dùng chỉ số ở 3.5.

## 4. Khi nào có số đo

- Lúc có lưới, motor chạy bằng lưới, bình không chịu tải nên **không đo được gì**.
- Có số đo khi motor chạy bằng bình:
  - **Mất điện thật:** có số đo, nhưng lúc đó đã muộn.
  - **Tự xả 12 h mỗi 90 ngày:** lưới vẫn có, cửa chạy bằng bình. Đây là cơ hội đo **trước** khi mất điện.
- Vấn đề: 90 ngày mới có 1 lần, và nếu 12 h đó không ai dùng cửa thì không có số đo.
- **Đề xuất: phiên đo ngắn hằng tuần.**
  - Mỗi 7 ngày chuyển sang chạy inverter (đúng trình tự tự xả: chỉ nhả relay khi dòng nhỏ), ở lại tới khi có **1 lần motor chạy hợp lệ** rồi về lưới ngay, tối đa 24 h.
  - Bình chỉ xả rất nông (60–70 mA chờ cộng 1 lần cửa chạy, dưới 2 % dung lượng), không ảnh hưởng tuổi thọ.
  - Relay đóng/cắt 2 lần mỗi tuần, đều lúc không có dòng.
  - Cùng lúc tự kiểm PP / cầu H (mục 5) mỗi tuần thay vì 90 ngày.
  - Đánh đổi: cửa chạy bằng inverter khoảng vài giờ mỗi tuần. Đã test mất lưới lúc đang tự xả không làm gián đoạn đầu ra (`kinh_nghiem.md` mục 17).

## 5. Tự kiểm PP và cầu H lúc tự xả

| Hỏng | Phát hiện được không | Cách |
|---|---|---|
| PP chết (không lên HV) | Được, đã có | `checkPP`: HV < 35 V → `LOG_AD_PP`. Hiện chỉ ghi log rồi về nạp, không báo |
| Cầu H chập / chập thẳng | Được, đã có | Bảo vệ ngắn mạch cắt ngay khi bật PWM → `LOG_AD_SHORT` |
| Cầu H đứt 1 MOSFET / driver hỏng một nửa | **Chỉ khi có tải** | Xem 5.1 |
| Inverter ra áp thấp | Không | Không đo áp AC đầu ra. Đề xuất phần cứng bản sau: thêm phân áp đo áp ra |

### 5.1. Đứt một nhánh cầu H

- Một nhánh hỏng thì đầu ra chỉ còn một bán kỳ. Dòng tải là nửa sóng. CT không truyền DC, nên sóng dòng sau CT lệch: đỉnh một phía khoảng (1 − 1/π) Ipk, phía kia khoảng Ipk/π, **tỷ lệ khoảng 2:1**.
- Bình thường motor đối xứng: đo ±65 count (`todo_doc_dong.md` mục 5).
- Cách làm: trong cửa sổ 20 ms, ISR đã có `dCur`. Thêm đỉnh dương / đỉnh âm (giống `dgPosPk` / `dgNegPk` của bản chẩn đoán), main xét tỷ lệ. Tỷ lệ > 1,6 liên tục khoảng 1 s khi dòng > 1 A thì kết luận lỗi cầu H.
- Không tải thì không phát hiện được (không có dòng).
- Phải thử trên bo bằng cách gỡ cổng một MOSFET để lấy tỷ lệ thật trước khi chốt ngưỡng.

### 5.2. Kết quả lỗi lúc tự xả

- Tự xả hoặc phiên đo kết thúc vì PP / ngắn mạch / lệch bán kỳ thì đặt cờ **"inverter lỗi"**, lưu data flash, báo như mục 6.
- Kết thúc vì quá tải thì không tính, vì đó là do tải.
- Cờ xóa khi một phiên sau chạy đủ không lỗi.

## 6. Báo cho khách

- **Lúc bình thường: im lặng.**
- **Khi có cờ** (bình yếu hoặc inverter lỗi), và lúc **có lưới mà motor bắt đầu chạy** (dòng vượt 0,5 A, đúng lúc khách đang đứng điều khiển cửa): kêu một chuỗi bíp riêng.
  - Ví dụ bình yếu: 3 bíp dài. Inverter lỗi: 5 bíp dài. Khác hẳn tiếng bíp xả / lỗi hiện có.
  - **Tối đa 1 lần mỗi ngày** (đếm theo `sysCom.clock`). Lần đầu sau khi có cờ thì kêu ngay ở lần cửa chạy kế tiếp.
- Lúc mất điện: thêm chuỗi đó sau tiếng bíp báo xả, 1 lần mỗi đợt mất điện.
- LED: thêm kiểu nháy riêng lúc float, cho thợ khi mở hộp.
- Log flash: ghi sự kiện đặt / xóa cờ và các số R*, `Vtai`, để thợ đọc qua UART (`F1`).
- Còi nằm trong hộp kỹ thuật nhưng vẫn nghe được khi đứng gần cửa. Nếu khách thấy phiền thì cần cách tắt: ví dụ bấm nút 1 lần lúc đang kêu thì tắt báo 30 ngày (mục 8).

## 7. Chi phí và rủi ro

- **ROM:** sau mục 3+4 còn trống khoảng 515 byte `.textf` và khoảng 480 byte vùng `.text` trước 0x2000. Tính năng này (đo R*, số gốc, phiên tuần, cờ, kiểu bíp, bản ghi log) ước khoảng 600–900 byte, **có thể không đủ**. Hướng gỡ:
  - Bỏ code `LED_D_UPDATE` / `ledDmoi` khi `D_TYPE` = 0 (dùng `#if`).
  - Xem lại cấu hình linker để dùng khoảng trống 0x1E1D–0x1FFF (`todo_doc_dong.md` mục 8).
  - Nếu vẫn thiếu thì làm theo đợt: đợt 1 chỉ có chỉ số `Vtai` (3.5) + cờ inverter lỗi + bíp; đợt 2 thêm R* và số gốc.
- **Data flash:** cờ và số gốc đổi tối đa vài lần mỗi năm, không đáng kể so với log hiện có.
- **Báo nhầm:** ngưỡng chưa có số đo bình yếu thật. Đề xuất bản đầu chỉ **ghi log, không bíp**, chạy thử vài máy rồi mới bật báo.

## 8. Cần anh quyết / cung cấp

1. Có bộ bình yếu không? Cần chạy motor cửa vài lần bằng bình yếu (rút lưới, có `relay_watch` hoặc `ovl_watch`) để chốt ngưỡng R* và `Vtai`.
2. Phiên đo ngắn hằng tuần (mục 4): đồng ý không, hay chỉ đo lúc tự xả 90 ngày?
3. Lấy số gốc khi thay bình: tự phát hiện, thợ ra lệnh, hay cả hai?
4. Kiểu báo: bíp lúc cửa chạy có lưới, tối đa 1 lần mỗi ngày. Có cần cách tắt báo bằng nút không?
5. Bản đầu chỉ ghi log hay bật báo luôn?
6. Phần cứng bản sau: có thêm đo áp AC đầu ra được không? Đây là cách chắc chắn nhất để kiểm inverter.
