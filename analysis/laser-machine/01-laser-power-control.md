# Điều khiển module Laser Diode kèm Power: phân tích phương án

Trạng thái: **đã chốt 2026-07-28**.

| Hạng mục | Quyết định |
|---|---|
| Phương án | **B**: PWM vào ngõ TTL + relay/SSR cắt nguồn phía dương |
| Module laser | Loại có ngõ TTL/PWM riêng |
| Phần mềm CAM | LightBurn |
| Board | SKR. Cấu hình đang để `BOARD_BTT_SKR_V1_4_TURBO` (LPC1769), cần xác nhận đúng biến thể |
| Chân trên SKR v1.4 | `SPINDLE_LASER_PWM_PIN` = `P2_00` (header SERVO0, hardware PWM), `SPINDLE_LASER_ENA_PIN` = `P2_07` (MOSFET HE0, kích relay) |

Build cho board thật đã kiểm chứng: `pio run -e LPC1769` PASS, RAM 23.3%, Flash 26.4%.

## Cảnh báo mức logic 3.3V trên SKR

Đây là điểm khác biệt quan trọng so với RAMPS. LPC1769 xuất mức logic **3.3V**, trong khi ngõ
TTL của module laser thường ghi 5V. Nhiều module chấp nhận 3.3V, nhưng không phải tất cả.
Cần kiểm tra datasheet module. Nếu module đòi đúng 5V thì chèn một level shifter 3.3V lên 5V
trên đường PWM. Triệu chứng khi thiếu: laser không lên đủ công suất hoặc không phản hồi với
S nhỏ.

## 1. Module laser diode giao tiếp thế nào

Gần như mọi module diode phổ thông (NEJE, Sculpfun, Atomstack, Ortur, LaserTree, Endurance)
có 2 nhóm chân:

| Nhóm | Mô tả |
|---|---|
| Nguồn | 12V hoặc 24V + GND, dòng thường 2 đến 6 A tuỳ công suất |
| Điều khiển | Chân **PWM/TTL mức logic 5V** (một số nhận cả 3.3V), tần số chấp nhận thường 1 đến 20 kHz. **Duty cycle chính là công suất quang** |

Chia làm hai loại:

- **Loại có ngõ TTL** (đa số): giữ nguồn cấp ổn định, điều chế duty trên chân TTL. Đây là
  cách đúng để điều khiển power.
- **Loại không có ngõ TTL**: chỉ bật/tắt bằng cách cấp nguồn. Muốn giảm công suất phải PWM
  chính đường nguồn, việc này làm driver trong module chạy sai chế độ, dimming không tuyến
  tính và giảm tuổi thọ diode. Nếu module của bạn thuộc loại này thì nên đổi module.

**Nguyên tắc: không bao giờ PWM đường nguồn của module có ngõ TTL.**

## 2. Vì sao ý tưởng "dùng MOSFET đầu nung làm power" không ổn

Ba lý do độc lập:

### 2.1 Sai mức điện áp
Ngõ MOSFET đầu nung (D10 trên RAMPS) đóng cắt ở mức nguồn 12/24V. Chân TTL của module là
ngõ vào logic 5V. Đưa 12/24V vào đó là làm hỏng module.

### 2.2 Tần số PWM của heater quá thấp
Marlin điều khiển heater bằng soft PWM tần số thấp (hàng chục đến vài trăm Hz) vì heater là
tải nhiệt, không cần nhanh. Khắc laser cần tần số từ 1 kHz trở lên, thấp hơn sẽ thấy sọc
theo chu kỳ PWM trên vật liệu. Chân D6 là hardware PWM nên không bị vấn đề này.

### 2.3 MOSFET low-side bị vô hiệu bởi GND chung
Đây là điểm dễ bỏ sót nhất. MOSFET trên RAMPS đóng cắt **phía âm** (low side). Nhưng module
laser cần **GND chung** với board để chân TTL có mốc tham chiếu. Khi GND đã chung, dòng của
module có đường về qua GND chung, nên cắt MOSFET low-side **không thực sự cắt được nguồn**
module. Muốn cắt nguồn thật thì phải cắt phía dương, tức cần relay hoặc SSR.

## 3. Các phương án

### Phương án A: chỉ PWM, không dùng ENA (đơn giản nhất)
- D6 (hardware PWM 5V) đi vào chân TTL của module.
- Nguồn module lấy trực tiếp từ PSU, có công tắc cơ khí riêng.
- Marlin: `SPINDLE_LASER_USE_PWM`, không định nghĩa `SPINDLE_LASER_ENA_PIN`. `M3 S0` hoặc
  `M5` là tắt (duty 0).
- Ưu: ít dây, không có điểm hỏng. Nhược: không có đường cắt cứng bằng firmware.

### Phương án B: PWM + relay/SSR cắt nguồn phía dương (khuyến nghị)
- D6 vào chân TTL như trên.
- Một chân digital bất kỳ (ví dụ D10 vẫn dùng được, nhưng chỉ để **kích relay**, không tải
  trực tiếp module) điều khiển relay hoặc SSR nằm ở **đường +12/+24V** của module.
- Marlin: `SPINDLE_LASER_ENA_PIN` trỏ vào chân kích relay, `SPINDLE_LASER_ACTIVE_STATE` tuỳ
  loại relay. Kết hợp `LASER_SAFETY_TIMEOUT_MS` để tự cắt khi máy đứng yên.
- Ưu: có cắt cứng thật, đúng tinh thần "turn on/turn off module" trong spec. Nhược: thêm một
  linh kiện.

### Phương án C: dùng chân fan header thay vì servo header
Nhiều bộ laser add-on bán sẵn cắm vào fan header và điều khiển bằng M106. Marlin có
`LASER_SYNCHRONOUS_M106_M107` cho đúng kiểu này. Chúng ta **không chọn** hướng này vì đã bỏ
hết fan để làm sạch firmware, và M3/M4/M5 là cách điều khiển laser đúng nghĩa trong Marlin.
Chỉ quay lại phương án này nếu phần mềm CAM của bạn bắt buộc dùng M106.

## 4. Khuyến nghị

**Phương án B**, với D6 là PWM và một relay/SSR ở phía dương làm đường cắt cứng.
Nếu muốn khởi động nhanh thì làm phương án A trước, sau đó thêm relay là thành B mà không
phải sửa firmware nhiều.

Ghi chú an toàn: firmware không phải thiết bị an toàn. Vẫn cần công tắc chìa khoá và nút
dừng khẩn cấp cắt trực tiếp nguồn laser, cùng kính bảo hộ đúng bước sóng.

## 5. Cấu hình Marlin đi kèm

| Tham số | Giá trị đề xuất | Ghi chú |
|---|---|---|
| `SPINDLE_LASER_USE_PWM` | bật | |
| `SPINDLE_LASER_PWM_PIN` | 6 | Servo header. Trên AVR, Timer1 là của stepper và Timer0 là millis, nên D6 (Timer4) là chân an toàn. Đây cũng là chân mặc định Marlin chọn cho cutter trên RAMPS |
| `SPINDLE_LASER_PWM_INVERT` | false | Đảo lại nếu module bắn mạnh khi S nhỏ |
| `SPINDLE_LASER_FREQUENCY` | 2000 đến 5000 | Phải nằm trong dải module chấp nhận. Không có tác dụng trên build simulator vì HAL không có hardware PWM |
| `CUTTER_POWER_UNIT` | PWM255 hoặc PERCENT | Phải khớp với dải S mà phần mềm CAM xuất ra |
| `SPEED_POWER_MIN` / `MAX` / `STARTUP` | 0 / 100 / 80 | Đang dùng giá trị mặc định của Marlin cho laser |
| `LASER_SAFETY_TIMEOUT_MS` | 1000 | Tự tắt khi không có chuyển động |
| `LASER_POWER_SYNC`, `LASER_POWER_TRAP` | bật | Cần cho khắc ảnh raster, power đi theo tốc độ |

## 6. LightBurn dùng M106, không dùng M3/M4

Đây là điểm suýt làm hỏng thiết kế. Device profile **Marlin** của LightBurn điều khiển laser
bằng `M106 S<0-255>` và tắt bằng `M107`, nó **không phát M3/M4/M5**. Mà chúng ta vừa xoá sạch
đường M106 cùng với fan.

Ba hướng xử lý và lý do chọn:

| Hướng | Nội dung | Đánh giá |
|---|---|---|
| Giữ fan, dùng `LASER_SYNCHRONOUS_M106_M107` | Cách Marlin hỗ trợ sẵn cho bộ laser cắm vào fan header | Phải giữ lại toàn bộ code fan vừa xoá, và mất các tính năng laser gắn với cutter: inline power, `LASER_POWER_TRAP`, safety timeout, menu Laser, Test Fire |
| Đổi LightBurn sang profile GRBL | GRBL profile phát `M3/M4 S` | Nhưng nó cũng phát `$H`, `?` kiểu GRBL mà Marlin không hiểu |
| **Định tuyến M106/M107 sang cutter API** (đã chọn) | Option mới `M106_AS_LASER_POWER` | Không cần fan, giữ nguyên mọi tính năng laser, M3/M4/M5 vẫn dùng được song song |

### Cách hoạt động của `M106_AS_LASER_POWER`

File mới `Marlin/src/gcode/control/M106_M107_laser.cpp`, chỉ biên dịch khi máy không có fan.

- `M106 S<0-255>` đặt công suất laser qua đúng đường của cutter.
- Lệnh `M106` đầu tiên chuyển cutter sang **continuous inline mode** (giống `M3 I`), nên các
  lần đổi công suất sau đó đi kèm block trong planner thay vì chặn chuyển động. Đây là điều
  bắt buộc để khắc raster không bị khựng từng điểm.
- `M107` đưa công suất về 0 nhưng giữ inline mode, để `M106` tiếp theo không phải đổi mode.
- Có `reset_stepper_timeout()` để `LASER_SAFETY_TIMEOUT_MS` không cắt nhầm.

### Cần chỉnh trong LightBurn

- Device: **Marlin**.
- **S-Value Max = 255**, khớp với `CUTTER_POWER_UNIT PWM255`.
- Nút Home trong LightBurn gửi `G28`, firmware sẽ chỉ home X và Y.

## 7. Còn phải xác nhận

1. **Biến thể SKR chính xác**: v1.4, v1.4 Turbo, v2, hay v3? Đang cấu hình cho v1.4 Turbo.
   SKR v2/v3 dùng STM32 nên `SPINDLE_LASER_FREQUENCY` không có tác dụng và chân laser phải
   đổi sang tên chân STM32.
2. **Driver động cơ**: SKR hầu như luôn đi kèm TMC2209 chạy UART, nhưng cấu hình hiện tại vẫn
   đang để `A4988`. Nếu bạn dùng TMC2209 thì phải đổi `*_DRIVER_TYPE` và bật phần TMC, nếu
   không động cơ sẽ không chạy đúng.
3. **Module laser cần 5V hay chấp nhận 3.3V** trên ngõ TTL (xem cảnh báo mức logic ở trên).
