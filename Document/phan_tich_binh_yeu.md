# Phân tích: phát hiện bình yếu, tự kiểm PP / cầu H, báo cho khách (UPS V9 C750)

Ngày: 2026-12-08. Trạng thái: **phân tích, chưa code**. Các chỗ cần anh quyết ghi ở mục 8.

**Đã chốt (2026-12-08):**
- Không làm phiên đo hằng tuần. Dùng lại tự xả như bản cũ: **mỗi tháng, chạy 24 h**, và kiểm tra bình trong lúc tự xả (mục 4).
- Số gốc của bình phải **tự phát hiện** (thợ không thao tác gì).
- Kiểu báo ở mục 6: đồng ý.
- Còn mở: cách xác định bình yếu khi tự xả (mục 4.2), chu kỳ tự xả (mục 4.3).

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
- ~~Phiên đo ngắn hằng tuần~~: anh không chọn. Chốt: tự xả mỗi tháng, 24 h (như bản cũ).

### 4.1. Trong 24 h tự xả có gì để đo

- Tải chờ (bộ nhận cửa + inverter chạy không tải) khoảng 60–70 mA DC (`plan.md`). 24 h rút khoảng **1,5–1,7 Ah**, tức 13–18 % bình 9 Ah, 11–14 % bình 12 Ah. Xả nông, gần như không hại bình.
- Cửa thường được dùng vài lần trong 24 h, mỗi lần khoảng 10–20 A DC trong 10–30 s, tổng cộng chỉ khoảng 0,05–0,2 Ah, nhỏ so với tải chờ.
- Vậy trong mỗi lần tự xả có **hai loại số đo**:
  - **Áp tụt theo thời gian ở tải chờ** (mục 4.2, chỉ số A). Lần nào cũng có.
  - **Nội trở R\*** khi cửa chạy (mục 3, chỉ số B). Chỉ có nếu trong 24 h có người dùng cửa.

### 4.2. Cách xác định bình yếu khi tự xả

**Chỉ số A: độ tụt áp ở tải chờ (ΔV24)**

- Bình còn tốt: rút 1,6 Ah thì SOC còn khoảng 80–85 %, áp nghỉ chỉ tụt khoảng 0,2–0,3 V.
- Bình đã mất dung lượng: cùng 1,6 Ah là phần lớn dung lượng còn lại, SOC xuống thấp, áp tụt nhiều hơn hẳn.

Ước lượng theo đường cong áp nghỉ – SOC điển hình của VRLA 24 V (100 % khoảng 25,7 V, 50 % khoảng 24,7 V, 0 % khoảng 23,6 V; cần đo lại với bình thật):

| Dung lượng còn lại | SOC sau khi rút 1,6 Ah | Áp cuối (ước) | ΔV24 (ước) |
|---|---|---|---|
| 9 Ah (mới) | khoảng 82 % | khoảng 25,3 V | khoảng 0,25 V |
| 4,5 Ah (50 %) | khoảng 64 % | khoảng 25,0 V | khoảng 0,55 V |
| 3 Ah (33 %) | khoảng 47 % | khoảng 24,6 V | khoảng 0,9 V |
| 2 Ah (22 %) | khoảng 20 % | khoảng 24,0 V | khoảng 1,5 V, thường bị ngắt sớm bởi `AUTO_DIS_VEND` |

Cách đo để tránh các sai số lớn:

- **Không lấy áp ngay đầu phiên:** vừa rời float, áp bề mặt còn cao (lần đo motor đầu tiên đã thấy cao giả khoảng 30 %). Lấy `V2h` = `longRMS` ở giờ thứ 2, `Vcuoi` = `longRMS` ở cuối phiên. ΔV24 = `V2h − Vcuoi`.
- **Chỉ lấy mẫu khi cửa đã đứng yên ít nhất 30 phút**, để áp hồi lại sau lần chạy motor. Nếu đúng giờ thứ 2 hoặc giờ cuối cửa vừa chạy thì dời mốc tới lúc đủ 30 phút yên.
- **Sai số cầu phân áp (khoảng 1–2 %) gần như không ảnh hưởng:** ΔV là hiệu hai lần đo cùng một kênh, 1 % của 0,5 V chỉ là 5 mV. Sai số tuyệt đối 0,25–0,5 V chỉ ảnh hưởng ngưỡng tuyệt đối (dưới đây), nên ngưỡng tuyệt đối đặt rộng.
- **So với số gốc của chính máy đó:** tải chờ mỗi máy khác nhau (bộ nhận cửa khác nhau), nên ΔV24 của bình tốt cũng khác nhau giữa các máy. Số gốc = trung vị ΔV24 của 3 lần tự xả đầu tiên sau khi phát hiện bình mới (mục 3.6).

**Chỉ số B: nội trở R\*** (mục 3), nếu trong phiên có cửa chạy. Lấy trung vị các lần đo trong phiên.

**Luật kết luận:**

| Mức | Điều kiện | Hành động |
|---|---|---|
| **Yếu chắc chắn** | Tự xả bị ngắt sớm vì áp thấp (`LOG_AD_VEND`: tải nhỏ + áp < 24,3 V liên tục 4 phút; hoặc `LOG_AD_VMIN`: áp < 23,0 V) | Bật cờ bình yếu ngay |
| **Yếu chắc chắn** | `Vcuoi` < 24,4 V (ngưỡng tuyệt đối, rộng để bao sai số đo) | Bật cờ ngay |
| **Nghi yếu** | ΔV24 ≥ 2 × số gốc, **hoặc** R\* ≥ 1,5 × số gốc | Cần **2 lần tự xả liên tiếp** đều nghi yếu mới bật cờ (chống báo nhầm do nhiệt độ, tải chờ thay đổi) |
| Bình tốt | Không rơi vào các dòng trên | Xóa cờ (nếu có) |

- Nhiệt độ: áp nghỉ thay đổi rất ít theo nhiệt (cỡ vài mV/°C cho cả bộ), ΔV24 gần như không cần bù. R\* thì cần bù (mục 3.3).
- **Ngưỡng 2× và 24,4 V là ước lượng**, phải chốt bằng số đo thật: một lần tự xả 24 h với bình tốt và một lần với bình yếu (mục 8).

**Tự phát hiện bình mới (thợ không thao tác):**

- Thay bình thì UPS hầu như luôn bị rút bình. Khi có lại bình và lần nạp đầu tiên đi qua bulk dài (bình mới thường chưa đầy), đánh dấu "có thể là bình mới".
- Lần tự xả kế tiếp: nếu ΔV24 ≤ 0,6 × số gốc **hoặc** R\* ≤ 0,7 × số gốc thì coi là bình mới: xóa cờ bình yếu, lấy lại số gốc từ 3 lần tự xả tiếp theo.
- Máy mới xuất xưởng (chưa có số gốc): chỉ dùng các dòng "yếu chắc chắn" cho tới khi có đủ 3 lần.
- Lưu ý: nếu máy đi kèm bình đã yếu từ đầu thì số gốc cũng là của bình yếu. Các dòng tuyệt đối vẫn bắt được bình rất yếu.

### 4.3. Bao lâu tự xả một lần

| Chu kỳ | Phát hiện bình yếu chậm nhất (luật 2 lần liên tiếp) | Ảnh hưởng tuổi thọ bình | Ghi chú |
|---|---|---|---|
| 14 ngày | khoảng 1 tháng | 26 lần hấp thụ 4 h / năm | Hấp thụ ở 29 V nhiều hơn, tăng ăn mòn cực dương |
| **30 ngày (đề xuất)** | **khoảng 2 tháng** | 12 lần / năm | Bằng bản cũ (anh chọn). Mỗi lần chỉ xả 13–18 % |
| 90 ngày (bản hiện tại) | khoảng 6 tháng | 4 lần / năm | Quá chậm để báo trước |

- Bình VRLA mất dung lượng dần trong nhiều tháng, nên chu kỳ 30 ngày với luật 2 lần liên tiếp là đủ để báo trước khi bình hết hẳn.
- Mỗi lần tự xả xong, bình nạp lại bulk + hấp thụ 4 h (29 V ở 25 °C, có bù nhiệt). Đây là phần hao mòn chính của tự xả, nhưng 12 lần / năm vẫn nằm trong khuyến cáo nạp cân bằng định kỳ của các hãng.
- Nếu mất điện ngay sau tự xả, bình còn khoảng 80–85 %. Với tải chờ 65 mA, 48 h cần khoảng 3,1 Ah, vẫn đủ với bình 9 Ah còn tốt.
- **Đề xuất:** `AUTO_DIS_PERIOD_DAY` 90 → **30**, `AUTO_DIS_MAX_MIN` 720 → **1440** (24 h). Các điều kiện ngắt sớm (`AUTO_DIS_VEND`, `AUTO_DIS_VMIN_LOAD`) giữ nguyên, nay dùng luôn làm tín hiệu bình yếu.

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

- **ROM (cập nhật sau khi gộp mục 1 + 3 + 4 vào `develop`, e76f56c):** `.textf` kết thúc ở 0x3F11, chỉ còn **khoảng 238 byte**; vùng `.text` trước 0x2000 còn khoảng 460 byte nhưng chỉ dùng được cho hàm `__near`. Tính năng này (ΔV24, R\*, số gốc, cờ, kiểu bíp, bản ghi log) ước khoảng 600–900 byte, **chắc chắn không đủ**. Hướng gỡ, theo thứ tự nên làm:
  - **License CC-RL:** hết hạn nên `-Odefault` bị hạ xuống `-Olite` (cảnh báo W0511187 mỗi lần build). Có license, mức tối ưu đầy đủ thường làm code nhỏ đi đáng kể (cỡ 10–20 %, khoảng 1–2 KB). Đây là cách gỡ lớn nhất và không phải sửa code.
  - Bỏ code `LED_D_UPDATE` / `ledDmoi` khi `D_TYPE` = 0 (dùng `#if`).
  - Chuyển thêm hàm nhỏ sang `__near` để dùng vùng `.text` trống (`todo_doc_dong.md` mục 8).
  - Nếu vẫn thiếu thì làm theo đợt: đợt 1 chỉ số A (ΔV24) + ngắt sớm + cờ inverter lỗi + bíp; đợt 2 thêm R\*.
- **Data flash:** cờ và số gốc đổi tối đa vài lần mỗi năm, không đáng kể so với log hiện có.
- **Báo nhầm:** ngưỡng chưa có số đo bình yếu thật. Đề xuất bản đầu chỉ **ghi log, không bíp**, chạy thử vài máy rồi mới bật báo.

## 8. Cần anh quyết / cung cấp

Đã trả lời: phiên tuần (không, tự xả 30 ngày / 24 h), số gốc (tự phát hiện), kiểu báo (đồng ý).

Còn lại:

1. **Số đo thật để chốt ngưỡng (quan trọng nhất):** chạy 1 lần tự xả 24 h với bình tốt và 1 lần với bình yếu (nếu có). Dùng bản `TEST_RELAY` (lệnh `E6` ép tự xả ngay), ghi `relay_watch` hoặc khung UART thường, có vài lần chạy cửa trong phiên. Từ đó lấy ΔV24, `Vcuoi`, R\* thật.
2. Đồng ý chu kỳ 30 ngày / 24 h (mục 4.3) và luật kết luận (mục 4.2)?
3. Có cần cách tắt báo bằng nút không (mục 6)?
4. Bản đầu chỉ ghi log hay bật báo luôn?
5. License CC-RL: có mua / gia hạn được không? Quyết định cách gỡ ROM (mục 7).
6. Phần cứng bản sau: có thêm đo áp AC đầu ra được không? Đây là cách chắc chắn nhất để kiểm inverter.
