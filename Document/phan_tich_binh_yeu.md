# Phân tích: phát hiện bình yếu, tự kiểm PP / cầu H, báo cho khách (UPS V9 C750)

Ngày: 2026-12-08 (cập nhật 2026-12-09: kết quả thử 3 cặp AQ, kết luận; 2026-12-10: làm báo AQ yếu / inverter hỏng). Trạng thái: **2026-12-10 anh quyết làm báo, ưu tiên "đã báo là đúng", chấp nhận bỏ sót. AQ yếu báo theo dung lượng ở dòng motor ("cắt `0x03` sớm"), không theo R\* (mục 12). Chưa kiểm trên bo.**

**Kết luận (2026-12-09):** đo được R\* với độ lặp tốt, nhưng mới thử 3 cặp AQ (2 kiểu hỏng), 1 mạch, 1 cửa mà đã cần 2–3 chỉ số chưa kiểm, phụ thuộc khách có dùng cửa đúng lúc. Thực tế (nhiều mạch, cửa, hãng bình, nhiệt độ) khác xa hơn, nên **độ tin cậy không đủ để báo cho khách**. Không làm báo / cờ / bíp trong bản này. Chỉ ghi số thô vào bản ghi phiên xả của log flash để thu dữ liệu hiện trường (mục 11). Phần cứng bản sau: đề xuất tải giả có khóa (mục 10).

**Đã chốt (2026-12-08):**
- **Chỉ dùng nội trở R\*** (mục 3) đo khi motor cửa chạy bằng bình. Bỏ chỉ số độ tụt áp ở tải chờ (mục 4.1).
- **Giữ tự xả 90 ngày** như đã chốt khi rà phần nạp (tăng tuổi thọ bình). Không làm phiên đo hằng tuần.
- Số gốc của bình phải **tự phát hiện** (thợ không thao tác gì).
- Kiểu báo ở mục 6: đồng ý.
- **Thứ tự làm:** thử phương án đo trước (mục 9). Đo được thì mới tính tiếp tự xả, báo, lưu. Không được thì dừng.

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
- R\* chỉ đo được khi **motor cửa chạy bằng bình**. Có hai nguồn:
  - **Tự xả 90 ngày** (giữ nguyên chu kỳ đã chốt khi rà phần nạp, để tăng tuổi thọ bình): nếu trong phiên có người dùng cửa. Phiên dài hơn (24 h thay vì 12 h) thì nhiều khả năng có lần cửa chạy hơn; chỉ rút thêm khoảng 0,8 Ah. Chưa quyết, tính sau.
  - **Mất điện thật:** lần nào có cửa chạy cũng đo được. Lần mất điện đó là muộn, nhưng phát hiện được bình yếu thì kịp báo **trước lần mất điện dài tiếp theo**. Mất điện ngắn khá thường xuyên nên đây có thể là nguồn số đo chính.
- Phát hiện sẽ chậm (phụ thuộc số lần mất điện có người dùng cửa), có thể vài tháng. Đổi lại bình không chịu thêm lần xả nào.

### 4.1. Các phương án đã bỏ

| Phương án | Vì sao bỏ |
|---|---|
| Phiên đo ngắn hằng tuần | Anh không chọn (thêm lần chuyển relay, thêm lần xả) |
| Rút chu kỳ tự xả về 30 ngày | Đi ngược quyết định 90 ngày để tăng tuổi thọ bình (`plan.md`). Ghi nhầm ở bản trước của file này |
| Chỉ số A: độ tụt áp ở tải chờ trong 24 h tự xả | Khó: phụ thuộc đường cong áp – SOC chưa đo, tải chờ khác nhau giữa các máy, áp bề mặt; độ tụt của bình tốt và bình yếu chỉ chênh vài trăm mV |
| Độ sụt Vbat lúc bật PP (lần nào vào xả cũng có, không cần cửa chạy) | Log flash 2026-12-08: độ sụt 0,05–0,30 V giữa các phiên, phụ thuộc HV còn sót trong tụ (178 V hay 290 V) chứ không phụ thuộc bình |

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

- **ROM (cập nhật sau khi gộp mục 1 + 3 + 4 vào `develop`, e76f56c):** `.textf` kết thúc ở 0x3F11, chỉ còn **khoảng 238 byte**; vùng `.text` trước 0x2000 còn khoảng 460 byte nhưng chỉ dùng được cho hàm `__near`. Tính năng này (R\*, số gốc, cờ, kiểu bíp, bản ghi log) ước khoảng 500–800 byte, **khả năng cao không đủ**. Hướng gỡ, theo thứ tự nên làm:
  - **License CC-RL:** hết hạn nên `-Odefault` bị hạ xuống `-Olite` (cảnh báo W0511187 mỗi lần build). Có license, mức tối ưu đầy đủ thường làm code nhỏ đi đáng kể (cỡ 10–20 %, khoảng 1–2 KB). Đây là cách gỡ lớn nhất và không phải sửa code.
  - Bỏ code `LED_D_UPDATE` / `ledDmoi` khi `D_TYPE` = 0 (dùng `#if`).
  - Chuyển thêm hàm nhỏ sang `__near` để dùng vùng `.text` trống (`todo_doc_dong.md` mục 8).
  - Nếu vẫn thiếu thì làm theo đợt: đợt 1 tự xả ngắt sớm (đã có) + cờ inverter lỗi + bíp; đợt 2 thêm R\*.
- **Data flash:** cờ và số gốc đổi tối đa vài lần mỗi năm, không đáng kể so với log hiện có.
- **Báo nhầm:** ngưỡng chưa có số đo bình yếu thật. Đề xuất bản đầu chỉ **ghi log, không bíp**, chạy thử vài máy rồi mới bật báo.

## 8. Cần anh quyết / cung cấp

Đã trả lời: không làm phiên tuần, giữ tự xả 90 ngày, chỉ dùng R\*, số gốc tự phát hiện, kiểu báo (đồng ý), làm thử đo trước.

Còn lại (sau khi có kết quả mục 9):

1. Bộ bình yếu cho thử 3 (mục 9.2).
2. Phiên tự xả 90 ngày: 24 h hay giữ 12 h (mục 4)?
3. Có cần cách tắt báo bằng nút không (mục 6)? Bản đầu chỉ ghi log hay bật báo luôn?
4. License CC-RL: có mua / gia hạn được không? Quyết định cách gỡ ROM (mục 7).
5. Phần cứng bản sau: có thêm đo áp AC đầu ra được không? Đây là cách chắc chắn nhất để kiểm inverter.

## 9. Thử nghiệm kiểm chứng R\* (đã làm 2026-12-09)

**Thứ tự đã thống nhất (2026-12-08):** thử phương án đo trước. Chỉ khi R\* phân biệt được bình tốt và bình yếu mới tính tiếp tự xả (24 h hay 12 h), báo khách, lưu data flash. Nếu không đạt thì dừng phương án, khỏi làm các phần kia.

**Không sửa firmware:** bản có `TEST_RELAY` đã gửi khung 20 ms (Vbat, dòng ra, state, relay). Ghi bằng `tools/relay_watch.py COMx`, tính trên PC bằng `tools/rint_calc.py`:

```
python tools/rint_calc.py tools/logs/relay_*.csv [--csv ketqua.csv]
```

`rint_calc.py` tự tìm các lần motor chạy bằng bình (state xả / tự xả, relay nhả; dòng < 0,5 A ít nhất 1 s rồi vượt 1,5 A), lấy `Vtruoc` = trung bình 1 s trước, `Vtai` và `Iac` = trung bình 0,5–2 s sau khi chạy (bỏ dòng khởi động, dòng phải ổn định lệch < 10 %). In thêm thời gian đã chạy bằng bình và thời gian nghỉ trước lần chạy.

### 9.1. Kết quả sơ bộ từ log có sẵn (cùng một bình, 7 lần)

| Đã chạy bằng bình | Nghỉ trước đó | R\* (mΩ) |
|---|---|---|
| 6–8 s (vừa rời lưới, 3 lần) | 4–7 s | 77,2 / 86,9 / 89,9 |
| 19–82 s (4 lần) | 2–3 s | 63,5 / 64,5 / 69,3 / 69,8 |

- Các lần đã chạy bình lâu hơn khá ổn định: khoảng ±5 % quanh 67 mΩ.
- Ngay sau khi rời lưới cao giả 15–35 % (áp bề mặt sau float).
- Thời gian nghỉ trong các log cũ chỉ 2–7 s, áp chưa hồi hẳn. Phải đo lại có kiểm soát.

### 9.2. Quy trình thử

| Thử | Cách làm | Mục đích / tiêu chí |
|---|---|---|
| **1. Độ lặp, bình tốt** | Rút lưới, chạy bình không tải 10 phút. Cho cửa chạy lên/xuống 8–10 lần, mỗi lần nghỉ ít nhất 1 phút | R\* lệch ≤ ±10 %. Xem riêng chiều lên / chiều xuống (dòng khác nhau) |
| **2. Bao lâu thì ổn định** | Bình đầy (float lâu), rút lưới, cho cửa chạy ở các mốc khoảng 0, 2, 5, 10, 20 phút | Biết phải bỏ bao lâu đầu phiên; quyết định mất điện ngắn có đo được không |
| **3. Bình yếu** | Như thử 1 với bộ bình yếu. Nếu được, ước dung lượng thật (chạy tải đèn tới khi máy cắt, tính Ah) | R\* bình yếu ≥ 1,5 × bình tốt |

**Phương án dùng được nếu:** thử 1 đạt (độ lặp ≤ ±10 %) **và** thử 3 đạt (tỷ lệ ≥ 1,5). Thử 2 quyết định quy tắc bỏ mẫu đầu phiên.

### 9.3. Kết quả

#### Thử 1 + 2, cặp AQ số 1, bình tốt (2026-12-09 sáng)

**Cặp AQ số 1.** Log `tools/logs/relay_20261209_082229.csv` (firmware `develop` 64f3c8b + `TEST_RELAY`). Bình đã float hơn 12 h, rút ra vài phút để nạp code, cắm lại float khoảng 6,5 phút rồi rút lưới thật. Chạy bằng bình khoảng 37 phút. Thử 2: mỗi lần cửa chạy khoảng 9–10 s. Thử 1: 10 lần, mỗi lần khoảng 29 s, cách nhau 90 s (nghỉ 60 s).

| Đã chạy bằng bình | Chiều | Nghỉ trước đó | Vtruoc | Iac | R\* (mΩ) | Ghi chú |
|---|---|---|---|---|---|---|
| 8 s | Lên | 6 s | 26,82 | 3,61 | 96,3 | Áp bề mặt sau float |
| 2,2 phút | Lên | 112 s | 26,21 | 3,62 | 80,0 | Thử 2 |
| 5,1 phút | Lên | 171 s | 26,26 | 3,60 | 80,2 | Thử 2 |
| 10,6 phút | Lên | 316 s | 26,21 | 3,60 | 82,0 | Thử 2 |
| 21,3 phút | Lên | 634 s | 26,20 | 3,60 | 80,9 | Thử 2 |
| 23,4 phút | Lên | 115 s | 26,11 | 3,61 | 80,1 | Thử 1, lần 1 |
| 24,9 phút | Lên | 61 s | 25,86 | 3,64 | 79,8 | |
| 26,4 phút | Xuống | 60 s | 25,67 | 3,67 | 80,2 | |
| 27,9 phút | Xuống | 61 s | 25,52 | 3,67 | 80,0 | |
| 29,4 phút | Lên | 61 s | 25,37 | 3,64 | 84,6 | |
| 30,9 phút | Lên | 61 s | 25,22 | 3,64 | 83,7 | |
| 32,4 phút | Xuống | 60 s | 25,02 | 3,73 | 83,3 | |
| 33,9 phút | Xuống | 61 s | 24,87 | 3,76 | 84,1 | |
| 35,4 phút | Lên | 60 s | 24,72 | 3,72 | 86,7 | |
| 36,9 phút | Lên | 60 s | 24,54 | 3,74 | 88,2 | |

**Thử 2, áp bề mặt:**
- Lần chạy ngay khi rời float cao giả +20 %.
- Từ mốc 2 phút trở đi R\* đã ổn định. Không có mốc 30 s / 1 phút nên chưa biết chính xác điểm chuyển.
- Quy tắc tạm: **bỏ 2 phút đầu** sau khi rời float (thay cho 10 phút ở mục 3.2). Mất điện ngắn trên 2 phút có cửa chạy là đo được.

**Thử 1, độ lặp:**
- Khi bình chưa xả nhiều (Vtruoc ≥ 25,5 V, 8 lần từ 2 phút tới 28 phút): R\* = 79,8–82,0 mΩ, tức **±1,5 %**. Đạt xa so với tiêu chí ±10 %.
- Xả sâu hơn thì R\* tăng dần: 84–88 mΩ khi Vtruoc 25,4 → 24,5 V, **+10 %** sau khi xả cỡ 3–4 Ah. Đây là ước lượng thô, không phải coulomb counting: cộng dồn dòng AC × K = 9,5 (giả định, chưa đo) được 3,35 Ah phần motor, cộng thêm không tải 60 mA (anh đo, 2026-12-09) × 41 phút khoảng 0,04 Ah, không đáng kể. Phần chưa chắc còn lại là K. Đúng như dự đoán ở mục 3.3 (SOC thấp thì R tăng). Một phần có thể do nghỉ 60 s chưa hồi đủ áp: dữ liệu này chưa tách được hai nguyên nhân.
- Quy tắc tạm: chỉ nhận lần đo khi **Vtruoc ≥ 25,5 V** (hoặc đếm Ah đã xả), và **nghỉ ≥ 60 s** trước lần chạy.
- Chiều cửa (anh ghi tay: 7 lần đầu lên, sau đó xuống xuống lên lên xuống xuống lên lên): **không thấy R\* chênh theo chiều**. Hai cặp xuống (80,2 / 80,0 và 83,3 / 84,1) nằm đúng xu hướng chung của các lần lên đứng trước và sau; bước tăng 80 → 84,6 rơi vào một lần lên. Iac chiều xuống nhỉnh hơn khoảng 1–2 % (3,67 / 3,67 / 3,73 / 3,76 so với 3,64 / 3,64 / 3,72 / 3,74), nhưng phép chia cho Iac đã bù. Kết luận: không cần tách số gốc theo chiều, ít nhất với cửa này.

**So với log cũ (2026-12-08, khoảng 67 mΩ):** các lần đo cũ chỉ nghỉ 2–7 s nên Vtruoc chưa hồi, ΔV nhỏ đi và R\* thấp giả. Xác nhận phải có điều kiện thời gian nghỉ.

**Sửa công cụ:** `rint_calc.py` trước đây bỏ sót lần chạy ở mốc 21 phút, vì khung 20 ms đầu chỉ chứa một phần lần khởi động (1,04 A < 1,5 A). Đã sửa: bắt đầu từ khi dòng vượt 0,5 A, điều kiện > 1,5 A chỉ xét trong cửa sổ đo.

**Kết luận thử 1:** đạt. Còn thử 3 (bình yếu) để xem R\* có tăng ≥ 1,5 lần không. Thử 3 phải dùng cùng quy tắc: bỏ 2 phút đầu, Vtruoc ≥ 25,5 V, nghỉ ≥ 60 s.

#### Thử 3, cặp AQ số 2, bình yếu (2026-12-09 chiều)

Cặp AQ số 2 là cặp anh đã biết là kém, đã nạp đầy trước khi lắp. Log: `tools/logs/relay_20261209_082229.csv` (từ 14:39) và `tools/logs/relay_20261209_145426.csv`.

**Diễn biến:**
- 14:39 lắp cặp số 2, nạp thêm khoảng 4 phút. 14:44 rút lưới, chạy bằng bình.
- Inverter chạy không tải 7 phút: Vbat tụt 26,8 → 23,8 V. Cặp số 1 sau 20 phút vẫn còn 26,2 V.
- 14:51:02 và 14:51:18 cho motor cửa chạy: **Vbat sập xuống 17,5 V trong khoảng 1 s**, UPS cắt với `errCode = 0x03` (bảo vệ AQ yếu, Vbat < `vbatMIN`). Không kéo nổi cửa nên không có số R\* với motor.
- Sau đó chạy bóng đèn 100 W (Iac 0,43 A, PF khoảng 1) 3 lần, mỗi lần 7–10 s.

**R\* với tải bóng đèn** (`rint_calc.py --idle 0.2 --run 0.3 --k 10.9`, K = 230 / 24 / 0,88 cho tải trở). Từ 15:01 anh bật 2 rồi 3 bóng:

| Giờ | Tải | Nghỉ trước đó | Vtruoc | Vtai | Iac | Vmin | R\* (mΩ) |
|---|---|---|---|---|---|---|---|
| 14:51:36 | 100 W | khoảng 8 s (vừa sập motor) | 23,43 | 22,23 | 0,43 | | 255 |
| 14:54:33 | 100 W | 2,8 phút | 23,63 | 22,36 | 0,43 | 21,89 | 270 |
| 14:57:08 | 100 W | 2,5 phút | 23,63 | 22,31 | 0,43 | 21,76 | 280 |
| 14:59:41 | 100 W | 2,4 phút | 23,63 | 22,30 | 0,43 | 21,78 | 284 |
| 15:01:15 | 200 W | 1,4 phút | 23,63 | 21,23 | 0,84 | 20,55 | 263 |
| 15:03:53 | 300 W | 2,5 phút | 23,63 | 20,16 | 1,28 | 19,41 | 250 |
| 15:05:51 | 300 W | 1,9 phút | 23,58 | 20,07 | 1,27 | 18,85 | 253, **cắt `0x03`** sau 6 s |

- Cùng một tải, R\* lặp lại trong khoảng ±3 % (100 W: 270–284).
- Tải tăng gấp 3 lần thì R\* chỉ giảm khoảng 10 % (284 → 250). Hợp lý vì độ sụt áp của ắc quy không tỉ lệ thẳng với dòng. Như vậy so giữa tải khác nhau vẫn có nghĩa, sai lệch cỡ 10–20 %.
- Sau khi tắt tải, Vbat hồi về 23,58 V trong khoảng 60 s ở mọi lần: nghỉ ≥ 60 s là đủ, giống cặp số 1.
- Cặp số 2 chỉ chịu được khoảng 300 W trong vài giây (Vmin 18,85 V rồi cắt). Motor cửa (khoảng 3,6 A AC) vượt xa mức này.

**So với cặp số 1:** cặp số 1 có R\* khoảng 80 mΩ (motor, K = 9,5), cặp số 2 khoảng **250–284 mΩ**, tức **khoảng 3,1–3,6 lần** (so ở dòng gần nhất: 300 W, 1,28 A, 250 mΩ, khoảng 3,1 lần). Kể cả khi K của mỗi loại tải sai ±20 %, tỷ lệ vẫn nằm trong khoảng 2,7–4,3 lần, cao hơn hẳn ngưỡng 1,5.

**Giới hạn của phép so:**
- Hai cặp đo với tải khác nhau (motor 3,6 A và đèn 0,43 A). Độ sụt áp của ắc quy không tỉ lệ thẳng với dòng, và K mỗi loại tải là giả định. Nên đo thêm cặp số 1 bằng cùng bóng 100 W để có phép so cùng tải.
- Vtruoc của cặp số 2 chỉ khoảng 23,6 V, thấp hơn quy tắc ≥ 25,5 V. Với bình yếu, Vbat tụt nhanh ngay cả khi không tải, nên điều kiện này không thể đạt. Ngưỡng Vtruoc trong firmware phải tính lại, nếu không sẽ loại đúng những bình cần phát hiện.
- Mới có 1 cặp bình yếu.

**Dấu hiệu phụ:** độ tụt Vbat khi inverter chạy không tải (3 V trong 7 phút, cặp số 1 gần như không tụt) và việc máy cắt `0x03` ngay khi motor chạy đều đã đủ cho thấy cặp bình yếu. Có thể dùng thêm hai dấu hiệu này trong firmware.

**Công cụ:** `rint_calc.py` thêm tùy chọn `--idle`, `--run` (ngưỡng dòng, A) và `--k` để tính được cho tải nhỏ.

**Kết luận thử 3 (sơ bộ):** đạt. R\* cặp yếu khoảng 3,1–3,6 lần cặp tốt. Cần thêm: cặp số 1 đo bằng bóng 100 W, và vài cặp AQ khác.

#### Thử 3, cặp AQ số 3 (2026-12-09 chiều)

Log `tools/logs/relay_20261209_150854.csv`. Lúc bắt đầu log máy đang nạp (`chargeState` = 1, Vbat 28,76 V, giống cặp số 1 lúc 08:22). 15:09:25 rút lưới. Đo bóng đèn trước, motor sau.

**Bóng đèn** (`--idle 0.2 --run 0.3 --k 10.9`):

| Tải | R\* (mΩ) | Ghi chú |
|---|---|---|
| 100 W | 156 / 137 | ΔV chỉ khoảng 0,6–0,7 V (12–14 count ADC) nên kém chính xác. Không dùng 100 W để so |
| 300 W | 110 / 108 / 107 | Cặp số 2 ở 300 W: 250 / 253, tức **khoảng 2,3 lần** cặp số 3 |

**Motor** (mặc định, K = 9,5):

| Giờ | Nghỉ trước đó | Vtruoc | Vmin trong lần chạy | R\* (mΩ) |
|---|---|---|---|---|
| 15:27:33 | 95 s | 26,11 | 22,98 | 82,0 |
| 15:29:51 | 128 s | 26,06 | 22,77 | 81,9 |
| 15:31:38 | 100 s | 25,96 | 22,50 | 84,7 |
| 15:33:34 | 106 s | 25,81 | 22,38 | 88,2 |
| 15:35:52 | 131 s | 25,71 | 20,20 (cuối lần chạy 13,8 s) | 90,0 |
| 15:38:26 | 141 s | 25,62 | 18,78 | 128,0, **cắt `0x03`** |

**Nhận xét:**
- **R\* motor lúc đầu phiên (82 mΩ) gần bằng cặp số 1 (80 mΩ).** Nếu chỉ đo vài lần đầu khi mất điện thì R\* không phân biệt được cặp số 3 với cặp tốt.
- Nhưng cặp số 3 **hết rất nhanh:** tổng xả chỉ khoảng **0,75 Ah** (cộng từ log: motor 61 s khoảng 0,59 Ah, 300 W 29 s khoảng 0,11 Ah, 100 W 27 s khoảng 0,03 Ah, không tải 31,5 phút × 60 mA khoảng 0,03 Ah; K giả định), máy đã cắt `0x03` khi **Vtruoc vẫn còn 25,62 V**. Cặp số 1 xả khoảng 3,4 Ah, Vtruoc xuống 24,5 V mà R\* mới 88, không cắt.
- R\* của cặp số 3 tăng nhanh theo lượng xả: 82 → 90 trong khoảng 0,5 Ah, rồi nhảy lên 128 trong một lần. Cặp số 1 giữ ở 80 suốt khoảng 1,5 Ah đầu.
- Áp tụt đột ngột khi Vtruoc còn cao giống kiểu **một trong hai bình 12 V của cặp đã cạn trước** (cặp nối tiếp mất cân bằng), trong khi tổng áp vẫn trông bình thường. Cần đo riêng từng bình 12 V để xác nhận.

**Lưu ý về Ah (anh nhắc, 2026-12-09):** dung lượng AQ phụ thuộc rất nhiều vào dòng xả (Peukert). 9–12 Ah ghi trên bình là ở C20 (khoảng 0,5 A), còn motor kéo khoảng 35 A DC (khoảng 3–4C), và máy cắt theo áp dưới tải nên chạm ngưỡng sớm. Vì vậy **không quy Ah đếm được ra % dung lượng danh định**. Chỉ so giữa các cặp ở cùng kiểu tải: motor, cặp số 1 khoảng 3,35 Ah không cắt, cặp số 3 khoảng 0,59 Ah đã cắt, chênh ít nhất khoảng 4,5 lần. Với khách, đại lượng có ý nghĩa là số lần kéo được cửa, tức Ah ở dòng motor, chứ không phải dung lượng C20.

**Hệ quả cho phương án:**
- R\* đo lúc bình đầy bắt được bình hỏng nặng (cặp số 2, khoảng 3 lần) nhưng **không bắt được bình mất dung lượng** (cặp số 3).
- Thêm hai dấu hiệu, cả hai đều đo được bằng phần cứng hiện có:
  1. **Cắt `0x03` khi Vtruoc vẫn ≥ khoảng 25 V:** bình chắc chắn yếu, không cần số gốc. Firmware đã có sẵn sự kiện này, chỉ cần ghi lại Vbat trước đó và đặt cờ.
  2. **Độ dốc R\* theo lượng xả trong cùng một lần mất điện:** bình tốt gần như phẳng, cặp số 3 tăng khoảng 10 % sau khoảng 0,5 Ah. Dòng không tải chỉ khoảng 60 mA nên Ah xả gần như chỉ là phần có tải, đếm được từ dòng AC. Cần đếm Ah gần đúng (dòng AC × K × thời gian).

## 10. Tổng kết các phương án (2026-12-09)

### 10.1. Các hãng làm thế nào

| Hãng / lĩnh vực | Cách làm |
|---|---|
| APC | Tự kiểm khi bật máy và mỗi 14 ngày: chạy bằng bình khoảng 10 s với tải thật, so độ sụt áp với mẫu bình hỏng. APC thừa nhận bình có thể qua self-test mà không giữ tải lâu được. Runtime calibration (xả sâu) do người dùng chạy, khi thay bình hoặc mỗi năm |
| Eaton ABM | Tự kiểm định kỳ (chu kỳ khoảng 28 ngày): xả nhẹ khoảng 15 % tải tối đa 6 phút, rồi xung 50 % tải 45 s, so áp với ngưỡng theo tải. Có cảnh báo tuổi bình |
| Tài liệu ngành (EPRI, Battcon, IEEE 1188) | Nội trở / độ dẫn bắt được bình hỏng nặng; không tương quan trực tiếp với dung lượng ở giai đoạn đầu mất dung lượng. Khuyên kết hợp kiểm dung lượng định kỳ. Thay khi dung lượng < 80 % |
| Động cơ cổng tự động | Thử tải bằng tay: cho cổng chạy bằng bình, áp tụt quá khoảng 0,5 V mỗi bình 12 V là yếu. Khuyên làm hằng tháng |
| Ô tô (cảm biến IBS) | Shunt đo dòng, SOC từ áp hở mạch, SOH từ độ giảm SOC theo Ah |

Điểm chung: hãng UPS **tự xả bình theo lịch với tải đã biết**. Máy này không có tải giả, tải nặng duy nhất là motor cửa của khách.

### 10.2. Ba kiểu bình đã gặp

| | R\* đầu phiên | Áp nghỉ | Khi xả bằng motor |
|---|---|---|---|
| Cặp 1 (tốt) | 80 mΩ | 24,82 V sau 3,4 Ah | 3,35 Ah không cắt |
| Cặp 2 (hỏng nặng) | khoảng 3 lần cặp 1 | Tụt 2,7 V trong 6 phút không tải | Cắt ngay lần đầu |
| Cặp 3 (không chịu dòng lớn) | 82 mΩ, như cặp 1 | 25,57 V sau 0,77 Ah, như bình đầy | 0,59 Ah thì cắt `0x03` |

### 10.3. Các phương án

| # | Phương án | Bắt cặp 2 | Bắt cặp 3 | Nhược |
|---|---|---|---|---|
| 1 | R\* đầu phiên so với số gốc | Có | Không | Cần số gốc, cần cửa chạy lúc mất điện |
| 2 | Áp nghỉ cuối phiên tự xả (`VEND`) | Có | Không | Chậm 90 ngày |
| 3 | Cắt sớm trong tự xả (`VMIN` khi Ah nhỏ) | Có | Có, nếu cửa chạy đủ | Chậm 90 ngày, phụ thuộc cửa chạy |
| 4 | R\* sau khi đã xả nhẹ (kiểu Eaton) | Có | Có thể | Chưa thử, phụ thuộc cửa chạy |
| 5 | R\* tăng nhanh theo Ah | Có | Có thể | 1 mẫu, cần nhiều lần cửa chạy trong 1 phiên |
| 6 | Tuổi bình | Gián tiếp | Gián tiếp | Chỉ ước lượng theo thời gian |
| 7 | **Phần cứng sau:** tải giả có khóa (điện trở + MOSFET, khoảng 30–40 A trong 10–45 s) | Có | Có, nếu xả nhẹ trước | Thêm linh kiện, tản nhiệt |
| 8 | **Phần cứng sau:** shunt đo dòng DC, đo áp AC đầu ra | | | Đếm Ah chính xác, kiểm được inverter |

Đã loại: cắt sớm khi mất điện thật (mất điện kiệt bình rất hiếm, có khi cả năm 1 lần), phiên đo hằng tuần, tự xả 30 ngày, độ tụt áp tải chờ, độ sụt lúc bật PP.

## 11. Ghi số liệu vào log flash để phân tích sau (đã chốt 2026-12-09)

**Mục đích:** không báo gì cho khách. Khi thợ đọc log (`F1`) ở máy hỏng bình hoặc kiểm định kỳ, xem các phiên xả gần nhất để trả lời: *nếu có các chỉ số ở mục 10 thì có báo trước được không, sớm bao lâu*. Gom từ nhiều máy để chốt hoặc bỏ hẳn phương án.

**Chỗ ghi:** bản ghi phiên xả `LOG_T_SESSION` có sẵn (mỗi lần mất điện và mỗi phiên tự xả, 64 B), còn trống byte 43–61. Không thêm kiểu bản ghi.

| Byte | Trường | Ghi khi nào | Phục vụ |
|---|---|---|---|
| 43–44 | Ah đã xả: Σ dòng AC × thời gian, đơn vị A·s AC (PC nhân K) | Cộng mỗi cửa sổ 20 ms trên bình, ghi khi đóng phiên | 2, 3, 5 |
| 45 | Số lần tải chạy (dòng ≥ 0,5 A liên tục ≥ 0,9 s) | Mỗi lần chạy | Biết phiên có dùng cửa |
| 46 | Vbat cuối phiên (mã 1 byte `logVbCode`) | Khi đóng phiên | 2 |
| 47–51 | Lần chạy đầu sau ≥ 2 phút trên bình: Vtruoc, Vtai (mã 1 byte), Iac (0,02 A), nghỉ trước đó (đơn vị 256 cửa sổ = 5,12 s, tối đa khoảng 22 phút), phút trong phiên | Lần chạy đầu thỏa điều kiện | 1 |
| 52–58 | Lần chạy cuối: 5 byte như trên + Ah lúc đó (2 byte) | Ghi đè mỗi lần chạy | 3, 4, 5 |
| 59–61 | Dự phòng | | |

- Vtruoc = `Vbat_data.RMS` (đã lọc) lúc dòng vượt 0,5 A. Vtai, Iac = giá trị lúc 1,5 s sau khi bắt đầu chạy. Lần chạy ngắn hơn 1,5 s thì không ghi.
- R\*, điều kiện hợp lệ (nghỉ ≥ 60 s, ≥ 2 phút trên bình) đều tính trên PC (`ups_log.py`).
- Giới hạn: vòng 48 bản ghi dùng chung nên chỉ giữ các phiên gần nhất. K và hệ số CT khác nhau giữa các máy nên chỉ so trên cùng một máy.
- Đếm theo cửa sổ RMS 20 ms (`logCycIdx`), không theo vòng main. "Phút trong phiên" lấy theo `bootMin` có sẵn (đếm vòng main) nên có thể lệch so với phút thật.
- ROM: phần ghi tốn khoảng 370 byte (-Olite). Để vừa, bỏ build `LED_D_UPDATE` / `ledDmoi` khi `D_TYPE` = 0 (khoảng 456 byte, cách gỡ đã nêu ở mục 7). Bản thường còn trống khoảng 385 byte, bản `TEST_RELAY` khoảng 178 byte.
- Kiểm chứng: build `TEST_RELAY`, chạy motor vài lần và một lần cắt, so các trường dump `F1` với số tính từ `relay_watch` cùng lần chạy.

## 12. Báo AQ yếu và inverter hỏng (làm 2026-12-10, nhánh `feature/bao-binh-yeu`)

**Anh quyết (2026-12-10):**
- Làm cả hai báo. AQ yếu: được phép bỏ sót, nhưng **đã báo thì phải đúng**.
- Báo bằng đèn đỏ + còi khi cửa chạy, cả lúc mất điện lẫn có điện.
- Không đo, không đổi cờ khi ở chế độ test (`EE` / P1.0).
- ROM: bỏ code test không cần thiết.

### 12.1. Vì sao bỏ báo theo R\*

Bản đầu của nhánh này báo theo R\* (trung vị 3 lần ≥ 2 × gốc). Bỏ vì 3 lý do:
- **R\* phụ thuộc tải.** Cùng cặp 3: đèn 100 W cho R\* khoảng 2,0 lần motor, đèn 300 W khoảng 1,5 lần. Nguyên nhân:
  - áp sụt của ắc quy không tỷ lệ thuận với dòng;
  - firmware đo dòng AC, không đo dòng DC; PF và hiệu suất mỗi loại tải khác nhau;
  - tải nhỏ thì ΔV chỉ còn vài bước ADC.
- **Số gốc dễ lấy sai.** Lần đo đầu mà là tải khác (khách thử, nhà máy thử) thì số gốc sai mãi.
- **Không bắt được cặp 3.**

R\* vẫn được ghi vào log (Vtruoc, Vtai, Iac của lần chạy đầu / cuối, mục 11) để phân tích trên PC.

### 12.2. AQ yếu: dung lượng ở dòng motor ("cắt `0x03` sớm")

**Nguyên lý:** bình tốt phải cho ra nhiều điện mới cạn, bình yếu dùng một chút đã cạn. Máy đếm lượng điện đã dùng trong phiên xả (A·s AC, có sẵn cho log, mục 11). Khi bị bảo vệ AQ yếu cắt, máy xem đã dùng bao nhiêu.

- **Bật cờ AQ yếu** (`battCut` trong `r_log.c`) khi bị cắt, gồm:
  - mất điện: `0x03`, Vbat < `vbatMIN` liên tục 1 s;
  - tự xả: `LOG_AD_VMIN`, `longRMS` < 23,0 V.

  Và thỏa hết các điều kiện sau:

| Điều kiện | Chặn cái gì |
|---|---|
| Phiên bắt đầu khi `chargeState` = 2 (float, hoặc tự xả) | Bình chưa đầy thì cạn sớm là bình thường |
| Mới dùng < `BATT_WEAK_AS` = 568 A·s AC (1,5 Ah DC với K = 9,5) | Bình tốt mất điện lâu nên cạn |
| Dòng lúc cắt ≤ 120 % `OUTPUT_DIS_OVERLOAD2` (4,47 A) | Cửa kẹt, motor bị ghì: dòng vọt làm áp sụt. Dòng ≥ 140 % bị cắt quá tải `0x01` trong 0,5 s, trước `0x03` (1 s) |
| Log đang bật (không ở chế độ test) | |

- **Đạt, xóa cờ:** một phiên dùng ≥ 568 A·s mà chưa bị cắt, và có ít nhất 1 lần tải chạy (Iac ≥ 0,5 A liên tục ≥ 0,9 s; trước 2026-12-10 code để nhầm 1,5 A).
  - Không cần bình đầy lúc bắt đầu phiên.
  - Phải có motor chạy, vì kiểu cặp 3 chỉ hỏng ở dòng lớn; không có điều kiện này thì cờ sẽ bật / tắt liên tục.
  - Đây là cách xóa cờ sau khi thay bình. Lệnh xóa log (`F2`) cũng xóa cờ.
- **C750 = 0 (C1200):** `BATT_WEAK_AS` = 0, chỉ ghi log, không bật cờ, vì chưa có số liệu bình.
- **Ngưỡng 1,5 Ah** (anh chọn), dựa trên số đo ở dòng motor:

| Cặp | Dùng bao nhiêu thì bị cắt | So với bình mới |
|---|---|---|
| 4 (mới, thử 2026-12-10, `tools/logs/relay_20261210_082706.csv`) | khoảng 5,1 Ah (1945 A·s AC, 25 lần chạy, 126 phút) | 100 % |
| 1 (tốt) | ≥ 3,35 Ah, chưa bị cắt. Ở 3,35 Ah áp nghỉ bằng cặp 4 (24,54 / 24,57 V), nên nhiều khả năng cũng khoảng 5 Ah | ≥ 65 % |
| 3 | 0,77 Ah (phiên, có cả tải đèn); 0,59 Ah phần motor | khoảng 12–15 % |
| 2 | khoảng 0,07 Ah (lần chạy motor đầu tiên) | khoảng 0 % |

- **Sai số đếm:** hệ số K là giả định, nên ±20 %. Ngưỡng 1,5 Ah thực tế khoảng 1,2–1,8 Ah, vẫn cách xa cả hai nhóm.
- **Giới hạn:**
  - Chỉ báo sau lần cạn đầu tiên (khách đã gặp 1 lần cửa không chạy hết). Mục đích là kịp thay bình trước lần mất điện sau.
  - Tự xả chỉ có tải chờ khoảng 60 mA, nên gần như chỉ bắt được bình hỏng kiểu cặp 2.
  - Muốn báo trước khi hỏng thì cần tải giả trên phần cứng bản sau (mục 10).

### 12.3. Inverter hỏng

- **PP chết:** sự kiện PP (`0x05` khi mất điện, `LOG_AD_PP` khi tự xả) và Vbat ≥ 20 V.
- **Ngắn mạch, lúc mất điện** (`SYS_DIS`): chốt lỗi `0x04` (đã thử lại 2 lần, giữ cầu H tắt 5 ms) mà xung đầu xảy ra:
  - < 500 ms sau khi bật PWM, hoặc
  - **lúc relay đã nhả, PP bật mà PWM chưa bật** (cầu H tắt mà vẫn có dòng ra, tức cầu H đã chết).
- **Ngắn mạch, lúc tự xả:**
  - Nay cũng thử lại giống lúc mất điện (`shortRetryTask()` dùng chung, PP được giữ trong lúc thử lại), nhưng **chỉ 1 đợt**: hết lượt thì dừng tự xả và về nạp, không chạy lại sau 7 s.
  - Nếu đợt chốt rơi vào 1 trong 2 trường hợp trên thì **chờ phân xử phía lưới**:
    - relay hút lưới **10 s không lỗi**: cầu H hỏng, đặt cờ;
    - phía lưới cũng lỗi (`SYS_CHARGE_ERR`): lỗi ở tải, không đặt cờ;
    - mất lưới trong lúc chờ: bỏ.
- **Không tính:** ngắn mạch khi relay còn hút lưới, ngắn mạch tự phục hồi, ngắn mạch bắt đầu sau 500 ms.
- **Rủi ro còn lại:** dòng nạp tụ của tải làm cắt đủ 3 lần liên tiếp. Trường hợp đó UPS cũng không lên được.
- **Xóa cờ:** PWM chạy liên tục 60 s không lỗi (không xét khi ở chế độ test).

### 12.4. Báo cho khách (`warnTask` trong `r_main.c`)

- **Khi nào báo:** khi có cờ và cửa đang chạy (dòng ≥ 0,5 A trong 1 s gần nhất), gồm:
  - chạy bằng lưới (`SYS_CHARGE`, relay hút), hoặc
  - chạy bằng inverter (`SYS_DIS` / `SYS_AUTO_DIS`, PWM bật).
- **Kiểu báo:**
  - 2 nhịp (AQ yếu) hoặc 3 nhịp (inverter hỏng; có cả hai cờ thì báo kiểu inverter);
  - mỗi nhịp đèn đỏ sáng và còi kêu 150 ms, tắt 150 ms;
  - nghỉ 10 s rồi lặp, cho tới khi cửa dừng được 1 s.
- **Đèn xanh / vàng** vẫn theo trạng thái máy. Kiểu nháy đỏ kèm nghỉ 10 s không trùng với các kiểu báo lỗi (`LED_ERRSTATE` nháy 400 ms, `LED_CHARGE_ERR` nháy 200 ms liên tục).
- Còi kêu sau tiếng bíp vào trạng thái (`BUZZ_DIS` / `BUZZ_CHARGE`).

### 12.5. Lưu trữ

- Bản ghi bộ đếm (block 3) tăng 32 → 64 B (16 bản). Byte 30 là cờ (`LOG_F_WEAK` 1, `LOG_F_INV` 2); byte 31–61 dự phòng.
  - Khởi động lần đầu với FW mới: không có bản 64 B thì lấy 30 byte của bản 32 B mới nhất, rồi xóa block lúc nạp ổn định và ghi định dạng mới. Bộ đếm không mất.
- Bản ghi phiên xả: byte 59 là cờ lúc đóng phiên, byte 60 là kết quả xét AQ (1 yếu, 2 bị cắt nhưng không kết luận, 3 đạt). `ups_log.py` in đủ.

### 12.6. ROM

- Bản phát hành còn trống: far 160 byte, near 11 byte.
- Để vừa:
  - khung UART 500 ms chỉ build khi bật `UART_MONITOR`;
  - `disSOCCalcu` chỉ build khi `D_TYPE` ≠ 0;
  - `cntFind`, `warnTask` đặt vào vùng near.
- **Bản `TEST_RELAY` vẫn không vừa** (thiếu khoảng 290 byte).

### 12.7. Kiểm chứng đã làm (trên PC, chưa trên bo)

- **`tools/test_log/run_tests.sh`**, tất cả đạt cùng các kịch bản cũ:
  - `bweak`: cắt sớm thì bật cờ;
  - `bdeep`: đạt thì xóa cờ; cắt sau khi đã dùng đủ thì không bật; cờ còn sau khi khởi động lại;
  - `bexcl`: bình chưa đầy / dòng lớn / chế độ test đều không bật;
  - `bauto`: tự xả VMIN sớm thì bật cờ; dùng đủ mà không có motor thì không xóa cờ;
  - `inv`: PP, ngắn mạch lúc vừa bật PWM, lúc PWM chưa bật, lúc relay hút;
  - `invauto`: tự xả chốt ngắn mạch, rồi phía lưới lỗi / không lỗi;
  - `migrate`: chuyển bộ đếm 32 → 64 B.
- **Phát lại log bàn thử** qua `r_log.c` thật (`sim csv`, `FORCE_FLOAT=1`):

| Cặp | Kết quả |
|---|---|
| 1 | không bị cắt, không bật cờ |
| 2 | bật cờ lúc bị cắt 14:51:03 |
| 3 | bật cờ lúc bị cắt 15:38:39 |
| 4 | bị cắt sau 1945 A·s: "bị cắt nhưng không kết luận", không bật cờ |

- **A·s firmware đếm khớp PC** (1945 / 1946 A·s, cặp 4, dump `tools/ups_log_20261210_103335.bin` #114). Phần đếm của log phiên xả đã kiểm trên bo.
- **Phần chưa mô phỏng được** (nằm trong `r_main.c`): thử lại khi tự xả, đèn / còi. Phải thử trên bo.

### 12.8. Còn phải làm

1. **Thử trên bo, bản phát hành:**
   - cặp yếu từ float, chạy motor tới khi bị cắt: bật cờ; sau đó đèn / còi báo khi cửa chạy, cả có lưới lẫn mất điện;
   - thay cặp tốt, chạy ≥ 1,5 Ah: xóa cờ;
   - cửa kẹt / ghì motor với cặp tốt: xem bị cắt `0x01` hay `0x03`;
   - gỡ PP: bật cờ inverter;
   - tự xả có ngắn mạch (nếu tạo được an toàn).
2. Cho cặp 1 chạy tới khi bị cắt để có thêm một mốc dung lượng bình tốt.
3. C750 = 0: thu số liệu bình rồi đặt `BATT_WEAK_AS`.
