# Xoá các thành phần không thuộc logic máy Laser

Yêu cầu: thành phần nào không tham gia logic máy laser thì xoá hẳn, không chỉ tắt config.

## Cách kiểm chứng

Không tin vào file `.o` có tồn tại hay không, vì Marlin guard bên trong file nên nhiều file
biên dịch ra object rỗng. Cách kiểm chứng đúng là soi symbol trong **binary đã link**:

```sh
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c "GcodeSuite::M106"
```

## Đã xoá hoàn toàn khỏi binary

| Thành phần | Bằng chứng | Cách xoá |
|---|---|---|
| Đùn nhựa (extruder) | không còn symbol `M104`, `M140` | `EXTRUDERS 0` |
| Đầu nung, bàn nhiệt | `HAS_TEMPERATURE` = 0 | `TEMP_SENSOR_0 0`, `TEMP_SENSOR_BED 0` |
| Menu Temperature trên LCD | không còn symbol `menu_temperature` | hệ quả của `HAS_TEMPERATURE` = 0 |
| Menu đổi filament | `menu_filament.o` rỗng (4.4 KB, không symbol thực) | không có `ADVANCED_PAUSE_FEATURE` |
| Menu probe offset | `menu_probe_offset.o` rỗng | không có probe |
| Menu TMC | `menu_tmc.o` rỗng | driver A4988 |
| **Toàn bộ fan** | không còn `M106`, `M107`, `Temperature::set_fan_speed`, `Temperature::fan_speed`, `status_fan0_bmp` | xem mục dưới |

### Chi tiết phần fan (không hiển nhiên)

Đặt `FAN0_PIN -1` là **chưa đủ**. Board simulator định nghĩa `FAN1_PIN` đến `FAN7_PIN`
không kèm `#ifndef` (`pins_RAMPS_NATIVE.h:185-191`), nên `FAN_COUNT` vẫn là 8 và toàn bộ code
fan vẫn được biên dịch, kể cả `M106`/`M107` và icon fan.

Đã xử lý bằng hai bước:

1. Thêm `#ifndef` cho `FAN1_PIN` đến `FAN7_PIN` trong `pins_RAMPS_NATIVE.h`.
2. Đặt cả 8 chân fan bằng -1 trong `Configuration.h`.

Kết quả: `FAN_COUNT` = 0, `HAS_FAN` = 0, `M106_M107.cpp` biên dịch ra rỗng, icon fan biến mất
khỏi status screen.

## Còn lại trong binary, cần bạn quyết định

### 1. `M105` (báo cáo nhiệt độ)

Vẫn còn. Đọc code thì thấy Marlin cố tình giữ nó cho host:

```cpp
// M105.cpp:44
SERIAL_ECHOLNPGM(" T:0"); // Some hosts send M105 to test the serial connection
```

`M105` ở đây không còn là logic nhiệt độ (không có sensor nào để đọc), nó là **bắt tay ở tầng
giao thức host**. OctoPrint, Pronterface, LightBurn đều poll `M105`. Bỏ đi thì host nhận
"Unknown command".

- Giữ lại: host kết nối bình thường, không có logic nhiệt độ nào chạy.
- Bỏ hẳn: cần guard `case 105` trong `gcode.cpp:589` và thân `M105.cpp`. Rủi ro là host báo lỗi.

**Đề xuất: giữ lại.** Nếu bạn vẫn muốn bỏ thì chỉ mất 2 chỗ sửa.

### 2. Lớp `Temperature` (thermalManager)

Còn 17 symbol: `init`, `task`, `isr`, `update_raw_temperatures`, `readings_ready`,
`_temp_error`, `mintemp_error`, `maxtemp_error`, `disable_all_heaters`, ...

Không có sensor, không có heater, không có fan nào được cấu hình, nên các hàm này gần như là
vỏ rỗng. Nhưng chúng vẫn được gọi từ vòng lặp chính của Marlin.

Hai lựa chọn:

| Lựa chọn | Nội dung | Đánh giá |
|---|---|---|
| A. Giữ dạng vỏ rỗng | Như hiện tại | Rủi ro 0, dễ merge Marlin bản mới về sau |
| B. Bóc hẳn thermalManager khỏi core | Sửa `MarlinCore.cpp` (init/task/idle), ISR của TEMP_TIMER, các call site như `set_menu_cold_override` trong `menu_motion.cpp`, `allow_cold_extrude` trong planner | Fork sâu vào core Marlin. Mỗi lần nâng cấp Marlin sẽ conflict. Cần kiểm tra từng HAL vì TEMP_TIMER ISR còn phục vụ việc khác |

**Đề xuất: A.** Nếu bạn muốn B, tôi sẽ liệt kê chính xác từng call site trước khi sửa để bạn
thấy phạm vi ảnh hưởng.

## Còn phải rà tiếp

- Driver LCD không dùng vẫn được biên dịch (`u8g_dev_ssd1306_...`, `u8g_dev_ssd1309_...`).
  Linker bỏ code không dùng nên không vào firmware thật, nhưng có thể loại khỏi src filter cho
  gọn.
- Rà các G-code còn lại không liên quan laser (M84 disable steppers thì cần, M851 probe offset
  thì không, ...). Sẽ làm bằng cách liệt kê toàn bộ symbol `GcodeSuite::M*` trong binary.
