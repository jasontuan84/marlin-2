# Điều khiển Spindle: thiết kế và đấu nối

Yêu cầu gốc: điều khiển spindle cho hai trường hợp (chỉ on/off, và có cả speed), tự start khi
bắt đầu phay, dừng khi xong hoặc khi bấm STOP, và cho phép bật/tắt tay từ LCD. Kết nối phải
đơn giản nhất có thể.

## 1. Một define quyết định tất cả

Trong `Marlin/Configuration.h`, ngay dưới `MOTHERBOARD`:

```c
#define CNC_SPINDLE_WITH_VFD
//#define CNC_SPINDLE_RELAY_ONLY
```

Đổi giữa hai trường hợp là đổi đúng một dòng. Mọi thứ khác suy ra từ đó:

| | `CNC_SPINDLE_RELAY_ONLY` | `CNC_SPINDLE_WITH_VFD` |
|---|---|---|
| Chân dùng | `SPINDLE_LASER_ENA_PIN` | `SPINDLE_LASER_ENA_PIN` + `SPINDLE_LASER_PWM_PIN` |
| `SPINDLE_LASER_USE_PWM` | không định nghĩa | định nghĩa |
| `M3 S12000` | bật spindle, **bỏ qua** S | bật spindle ở 12000 RPM |
| `M5` | tắt spindle | tắt spindle |
| Menu LCD | chỉ có Toggle on/off | có thêm mục đặt RPM |
| Code PWM trong firmware | **không có** (đã kiểm chứng: symbol `upower_to_ocr` = 0) | có |

Điểm quan trọng: **G-code giống nhau ở cả hai trường hợp**. Một file phay viết cho máy có
biến tần chạy được luôn trên máy dùng relay, chỉ là tốc độ do núm trên spindle quyết định.

## 2. Đấu nối

### Case 1: relay (đơn giản nhất)

```
Board ENA pin  ->  IN của module relay
Board GND      ->  GND của module relay
Module relay   ->  đóng cắt dây nguồn AC của spindle
```

Chỉ hai dây từ board. Module relay opto phổ thông kích ở mức thấp, nên
`SPINDLE_LASER_ACTIVE_STATE` để `LOW`.

Lưu ý dòng: relay phải chịu được dòng khởi động của spindle, thường gấp vài lần dòng định
mức. Với spindle trên 1kW nên dùng contactor thay cho relay bo mạch.

### Case 2: biến tần (VFD)

```
Board ENA pin  ->  ngõ FWD (hoặc RUN) của biến tần
Board GND      ->  COM của biến tần
Board PWM pin  ->  module chuyển PWM sang 0-10V  ->  ngõ AVI/VI của biến tần
                                                     GND module -> ACM của biến tần
```

**Vì sao phải có module chuyển đổi:** ngõ analog của biến tần nhận 0-10V, còn chân PWM của
board xuất 5V (AVR) hoặc 3.3V (LPC/STM32). Đưa trực tiếp thì mức cao nhất chỉ đạt khoảng một
nửa thang, tức spindle không bao giờ lên hết tốc độ. Module PWM-to-0-10V giá rẻ và giải quyết
gọn. Cách khác là lọc RC rồi qua op-amp khuếch đại, nhưng lắp module nhanh hơn.

Cần cấu hình trên biến tần cho khớp:
- Nguồn lệnh chạy: chân điều khiển ngoài, không phải bàn phím
- Nguồn đặt tần số: ngõ analog AVI
- Dải tần số ứng với 0-10V phải khớp `SPEED_POWER_MIN` và `SPEED_POWER_MAX` trong firmware

### Cảnh báo về mức active

`SPINDLE_LASER_ACTIVE_STATE LOW` phù hợp cả hai trường hợp phổ biến: module relay opto và
ngõ FWD của biến tần đóng về COM.

Nếu đặt sai mức, spindle sẽ **chạy ngay khi cấp điện cho board**, trước khi firmware kịp khởi
tạo chân. Luôn thử với spindle rút phích cắm trước, đo bằng đồng hồ hoặc nhìn đèn relay.

## 3. Spindle tự start và tự dừng

### Start khi bắt đầu phay

Post-processor CAM (Fusion 360, Estlcam, FreeCAD) sinh `M3 S<rpm>` ở đầu chương trình. Không
cần gì thêm trong firmware.

Marlin chờ spindle lên tốc trước khi đi tiếp, nhờ `SPINDLE_LASER_POWERUP_DELAY 5000` (5 giây).
Đây là chi tiết quan trọng với CNC: cắt trong lúc spindle còn đang tăng tốc là gãy dao. Nếu
spindle của bạn lên tốc nhanh hơn thì giảm giá trị này, đừng bỏ hẳn.

`SPINDLE_LASER_POWERDOWN_DELAY 5000` tương tự cho lúc dừng.

### Dừng khi xong

Ba đường, đã kiểm tra từng đường trong code:

| Tình huống | Đường thực thi |
|---|---|
| Chương trình có `M5` (bình thường) | `M3-M5.cpp:153` gọi `cutter.set_enabled(false)` |
| **Chương trình kết thúc mà thiếu `M5`** | `M1001.cpp` gọi `cutter.disable()`, **đây là phần mình thêm vào** |
| Máy bị kill hoặc lỗi nhiệt | `MarlinCore.cpp:896` và `:932` gọi `cutter.kill()` |

Lỗ hổng đã bịt: `M1001` là handler chạy khi file SD kết thúc, và bản gốc của Marlin **không**
đụng gì tới cutter. Nếu post-processor quên `M5` hoặc file bị cắt cụt, spindle sẽ quay tiếp vô
thời hạn sau khi máy đã dừng chạy dao. Nay `M1001` luôn tắt cutter.

### Dừng khi bấm STOP

Chuỗi đầy đủ, đã truy trong code:

```
LCD menu "Stop print"  (menu_main.cpp:254)
  -> ui.abort_print
  -> card.abortFilePrintSoon()            (cardreader.h:170, đặt cờ)
  -> vòng lặp chính thấy cờ               (MarlinCore.cpp:1675)
  -> abortSDPrinting()                    (MarlinCore.cpp:361)
  -> cutter.kill()                        (MarlinCore.cpp:372)
```

`cutter.kill()` là tắt hoàn toàn, bao gồm cả tầng ISR, không chỉ đặt công suất về 0.

Hai đường dừng khẩn cấp khác cũng dẫn tới `cutter.kill()`:
- **Nút KILL vật lý** trên panel ST7920 (chân `KILL_PIN`) gọi `kill()`
- **`M112`** qua serial, nhờ `EMERGENCY_PARSER` đã bật nên được xử lý ngay lập tức, không phải
  chờ hàng đợi lệnh xử lý xong

Lưu ý phạm vi: mục "Stop print" trên LCD chỉ hiện khi đang chạy file từ thẻ SD. Nếu bạn stream
G-code từ máy tính qua USB thì đường dừng đáng tin là nút KILL vật lý hoặc `M112`.

**Firmware không phải thiết bị an toàn.** Vẫn phải có nút dừng khẩn cấp phần cứng cắt trực
tiếp nguồn spindle, không đi qua board điều khiển.

## 4. Bật/tắt tay từ LCD

Marlin có sẵn, chỉ cần `SPINDLE_FEATURE` là menu xuất hiện ở màn hình chính với tên
"Spindle Control" (`menu_spindle_laser.cpp`). Nội dung:

| Mục | Chỉ có ở case | Tác dụ|
|---|---|---|
| Speed (RPM) | VFD | Đặt RPM mà không bật spindle. Dùng `cutter.update_from_mpower` |
| Toggle Spindle | cả hai | Bật/tắt tay. Gọi `cutter.enable_same_dir()` và `cutter.disable()` |
| Forward / Reverse | khi bật `SPINDLE_CHANGE_DIR` | Chỉ hiện khi spindle đang tắt, tránh đảo chiều lúc đang quay |

Không phải viết thêm code cho phần này. Marlin đã tách đúng nhánh SPINDLE và LASER trong menu.

## 5. Cấu hình liên quan

| Tham số | Giá trị | Ở đâu |
|---|---|---|
| `SPINDLE_FEATURE` | bật | `Configuration_adv.h` |
| `CUTTER_POWER_UNIT` | `RPM` | `Configuration_adv.h` |
| `SPINDLE_LASER_ACTIVE_STATE` | `LOW` | `Configuration_adv.h` |
| `SPEED_POWER_MIN` / `MAX` / `STARTUP` | 6000 / 24000 / 12000 RPM | `Configuration_adv.h` |
| `SPINDLE_LASER_POWERUP_DELAY` / `POWERDOWN_DELAY` | 5000 / 5000 ms | `Configuration_adv.h` |
| `SPINDLE_LASER_FREQUENCY` | 2500 Hz, không định nghĩa khi build simulator | `Configuration_adv.h` |
| `SPINDLE_LASER_ENA_PIN` / `PWM_PIN` | theo board, simulator dùng 4 và 6 | `Configuration.h` |

`SPEED_POWER_MIN` và `MAX` phải khớp với nhãn spindle và dải đã cài trong biến tần. Đặt MAX
cao hơn thực tế sẽ làm mọi lệnh S cho ra tốc độ thấp hơn mong muốn.

## 6. Còn phải xác nhận

1. **Board thật** là gì (đang để RAMPS 1.4). Chân ENA và PWM sẽ đổi theo board.
2. **Biến tần model nào**, để chốt dải tần số và kiểu ngõ vào analog.
3. **Có cần M4 quay ngược** không, nếu có thì bật `SPINDLE_CHANGE_DIR` và đấu thêm chân REV.
4. **Bơm tưới nguội** có không, nếu có thì bật `COOLANT_CONTROL` (M7/M8/M9).
