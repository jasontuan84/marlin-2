# Marlin cho máy Laser Diode - Tổng quan

Branch: `lab/marlin-laser` (tách từ `main` tại `b211ea7`)
Base: Marlin 2.1.2.8
Target build đầu tiên: `simulator_macos_release` (MarlinSimUI, board `BOARD_SIMULATED`)

## Nguồn yêu cầu
`tmp/marlin-laser.md`

## Kết luận khảo sát ban đầu

Marlin 2.1.2.8 đã có sẵn phần lớn hạ tầng cho máy laser. Việc cần làm chia thành hai
nhóm rõ rệt: phần **bật config** (đa số) và phần **sửa code** (ít nhưng cần cẩn thận).

### Đã có sẵn trong Marlin, chỉ cần bật config

| Yêu cầu | Có sẵn ở đâu |
|---|---|
| Bật/tắt laser + điều khiển power | `LASER_FEATURE` (`Configuration_adv.h:3334`), G-code M3/M4/M5 với tham số S |
| Inline power khi chạy raster/khắc ảnh | `LASER_POWER_SYNC`, `LASER_POWER_TRAP` (`Configuration_adv.h:3457`, `:3466`) |
| Menu LCD điều khiển laser | `Marlin/src/lcd/menu/menu_spindle_laser.cpp` |
| Laser Test bắn thử theo ms | `MSG_LASER_PULSE_MS` + `MSG_LASER_FIRE_PULSE`, hàm `SpindleLaser::test_fire_pulse()` (`spindle_laser.h:296`) |
| Icon laser + hiển thị power trên status screen | `Marlin/src/lcd/dogm/status/cutter.h`, vẽ ở `status_screen_DOGM.cpp:576-583, 653-660` |
| Bỏ bàn nhiệt, bỏ đùn nhựa | `TEMP_SENSOR_BED 0`, `EXTRUDERS 0` (code có guard `HAS_EXTRUDERS` sẵn) |
| Ẩn hiển thị Fan trên LCD | Guard `DO_DRAW_FAN` trong `status_screen_DOGM.cpp:618`, tự tắt khi không có fan |
| Safety timeout, air assist, ammeter, flow meter | `LASER_SAFETY_TIMEOUT_MS`, `AIR_ASSIST`, `I2C_AMMETER`, `LASER_COOLANT_FLOW_METER` |
| Đọc G-code laser từ SD | Parser vốn generic; file dạng LightBurn/GRBL (M3/M4 S + G0/G1) chạy được |

### Cần sửa code

1. **Đổi nhãn trục Z thành "Bed"**. Marlin không có cơ chế rename trục Z. `AXIS4_NAME`
   chỉ áp dụng cho trục phụ I/J/K (`Configuration.h:205`). Menu di chuyển dùng
   `MSG_MOVE_N` với ký tự trục thay vào (`menu_motion.cpp:216-227`), status screen vẽ
   ký tự trục qua `AXIS_CHAR()` (`utility.h:88`, gọi ở `status_screen_DOGM.cpp:424`).
   Phải thêm chuỗi riêng cho Z và đổi tại chỗ hiển thị.
2. **Laser Test 2 giây**. `LASER_TEST_PULSE_MAX` đang là 999 và menu edit type là
   `uint16_3` (3 chữ số) trong `spindle_laser_types.h:81`. Nâng lên 2000 phải đổi sang
   `uint16_4`. Lưu ý `uint16_4` có scale 0.1 nên mỗi nấc encoder đi 10 ms.
3. **Homing chỉ X/Y**. Bỏ endstop Z khỏi cấu hình và bỏ Z khỏi luồng G28 mặc định.
4. **Rà soát đọc G-code từ SD** với file laser thật, kiểm tra tốc độ cập nhật PWM.

## Quyết định thiết kế đã chốt

| Vấn đề | Quyết định | Lý do |
|---|---|---|
| Kinematics | Cartesian X + Dual Y làm mặc định, CoreXY để sẵn dạng comment kèm hướng dẫn | Khung laser lớn hay dùng hai motor Y đồng bộ; đổi sang CoreXY chỉ là một define |
| Trục Z | Giữ motor để nâng/hạ bàn, bỏ endstop, bỏ khỏi G28, LCD gọi là Bed | Đúng spec: cần adjustment bàn nhưng không cần homing |
| Chân điều khiển laser | **Đang bàn lại, xem `01-laser-power-control.md`.** Cấu hình tạm: `SPINDLE_LASER_ENA_PIN` = D10, `SPINDLE_LASER_PWM_PIN` = D6 | Xem ghi chú điện tử bên dưới, và phần MOSFET low-side bị vô hiệu bởi GND chung trong `01` |

### Ghi chú điện tử quan trọng về chân laser

Spec nói dùng "đầu nung" để điều khiển module laser. Cần tách hai việc:

- MOSFET đầu nung (D10 trên RAMPS) là ngõ ra **open-drain kéo xuống GND ở 12/24V**.
  Nó phù hợp để **đóng/cắt nguồn cấp** cho module laser, tức vai trò ENA.
- Ngõ **TTL/PWM của module laser diode là tín hiệu logic 5V**. Đưa ngõ MOSFET 12/24V
  vào chân TTL sẽ làm hỏng module. Vì vậy PWM lấy từ D6 trên servo header (hardware PWM,
  mức 5V), đúng như pin mặc định mà `pins_RAMPS_NATIVE.h:224-228` chọn cho cutter.

Nếu module laser của bạn thuộc loại chỉ cần cấp nguồn là bắn (không có ngõ TTL) thì
dùng riêng D10 làm cả on/off lẫn power, và tài liệu này cần cập nhật lại.

## Trạng thái

Xem `progress.md` để biết đã làm tới đâu.
