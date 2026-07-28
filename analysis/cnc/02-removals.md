# Đã xoá gì khỏi firmware CNC

Nguyên tắc kiểm chứng lấy từ lần migrate laser: **không tin vào việc tắt config, chỉ tin
symbol trong binary đã link.**

```sh
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c "GcodeSuite::G29"
```

## Đã xoá hoàn toàn

| Thành phần | Bằng chứng (số symbol) | Cách xoá |
|---|---|---|
| Đùn nhựa | `M104` = 0, `M140` = 0, `M600` = 0 | `EXTRUDERS 0`, `E0_DRIVER_TYPE` tắt |
| Cảm biến nhiệt và heater | `menu_temperature` = 0 | `TEMP_SENSOR_0 0`, `TEMP_SENSOR_BED 0`, `PIDTEMP` tắt, `THERMAL_PROTECTION_*` tắt |
| Toàn bộ fan | `M106` = 0 | Đặt cả 8 chân `FAN0_PIN` tới `FAN7_PIN` bằng -1 |
| **Cân bàn in** | `G29` = 0, `M420` = 0, `menu_bed_leveling` = 0 | Không bật `AUTO_BED_LEVELING_*` hay `MESH_BED_LEVELING` (mặc định Marlin đã tắt) |
| **Đầu dò Z (probe)** | `G30` = 0, `M851` = 0, `Probe::probe_at_point` = 0 | Không cấu hình probe |

Riêng phần fan là cái bẫy đã gặp ở nhánh laser và lặp lại y nguyên ở đây: đặt `FAN0_PIN -1` là
chưa đủ, vì board simulator định nghĩa `FAN1_PIN` tới `FAN7_PIN`. Nhánh này đã mang sẵn commit
thêm `#ifndef` cho các chân đó, nên chỉ cần đặt cả 8 chân bằng -1 trong `Configuration.h`.

## Vẫn còn, và lý do

| Thành phần | Số symbol | Lý do giữ |
|---|---|---|
| `M105` (báo cáo nhiệt độ) | 1 | Không còn sensor nào để đọc. Marlin cố tình giữ `M105` như bắt tay tầng host: `M105.cpp:44` trả `" T:0"` với comment "Some hosts send M105 to test the serial connection". OctoPrint và các host khác đều poll lệnh này |
| Lớp `Temperature` | `task` = 2 | Vỏ rỗng. Không sensor, không heater, không fan, nhưng vòng lặp chính của Marlin vẫn gọi. Bóc hẳn là fork sâu vào `MarlinCore.cpp` và ISR của TEMP_TIMER, mỗi lần nâng cấp Marlin sẽ conflict. Cùng kết luận như nhánh laser |

## Đúng những thứ CNC cần thì có mặt

| Thành phần | Số symbol |
|---|---|
| `M3`/`M4` bật spindle | 1 |
| `M5` tắt spindle | 6 |
| `G2`/`G3` nội suy cung tròn | 1 |
| `G54` hệ toạ độ phôi | 1 |
| `G17` chọn mặt phẳng | 1 |
| Menu Spindle trên LCD | 1 |
| Đọc file từ thẻ SD | 1 |

## Trường hợp relay: code PWM cũng biến mất

Đây là kiểm chứng đáng chú ý. Khi đổi sang `CNC_SPINDLE_RELAY_ONLY` rồi build lại:

```
nm -C ... | grep -c "SpindleLaser::upower_to_ocr"   ->  0
```

Toàn bộ phần chuyển đổi RPM sang PWM không được biên dịch vào firmware. Máy dùng relay không
mang theo một dòng code speed control nào.
