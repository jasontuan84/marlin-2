# Kiểm chứng trên simulator

Ngày 2026-07-28, build `simulator_macos_release`.

## Cách chạy

```sh
PATH=~/.local/gccshim:$PATH pio run -e simulator_macos_release
pkill -f MarlinSimulator
./.pio/build/simulator_macos_release/MarlinSimulator
```

Phải chạy ngoài sandbox. Gửi G-code:

```sh
(sleep 1; printf 'G28\n'; sleep 8; printf 'M114\n'; sleep 2) | nc localhost 8099
```

`SERIAL_PORT_2 3` chỉ bật cho build simulator, vì MarlinSimUI nối socket 8099 vào serial
stream 3.

## Kết quả

### Build

| Lần build | Kết quả |
|---|---|
| Lần đầu, sau khi áp toàn bộ config CNC | **SUCCESS ngay, 74 giây** |
| Case relay (`CNC_SPINDLE_RELAY_ONLY`) | SUCCESS, 29 giây |
| Case biến tần (`CNC_SPINDLE_WITH_VFD`) | SUCCESS, 29 giây |

Không gặp một lỗi sanity check nào. Toàn bộ 6 loại lỗi từng gặp ở nhánh laser đều đã được
phòng trước, xem `04-inherited-from-laser.md`.

### Homing cả 3 trục, Z về đỉnh

```
G28
M114  ->  X:0.00 Y:0.00 Z:80.00 Count X:0 Y:0 Z:64000
```

`Z:80.00` chính là `Z_MAX_POS`, xác nhận Z home lên đỉnh đúng như thiết kế. `Count Z:64000` =
80 mm x 800 steps/mm, khớp với `DEFAULT_AXIS_STEPS_PER_UNIT`.

Đây là khác biệt cố ý so với nhánh laser (ở đó trục Z là bàn nâng hạ và không home).

### Spindle, case biến tần

```
M3 S12000  ->  ok      (mất khoảng 5 giây, do SPINDLE_LASER_POWERUP_DELAY)
M5         ->  ok
```

Độ trễ 5 giây quan sát được chính là bằng chứng `SPINDLE_LASER_POWERUP_DELAY` đang hoạt động,
tức firmware chờ spindle lên tốc trước khi cho chạy lệnh tiếp theo.

### Spindle, case relay

```
M3 S12000  ->  ok      (S bị bỏ qua, spindle chỉ bật)
M5         ->  ok
M114       ->  X:0.00 Y:0.00 Z:80.00
```

Và kiểm chứng quan trọng: symbol `SpindleLaser::upower_to_ocr` = 0, tức code chuyển RPM sang
PWM hoàn toàn không có trong firmware bản relay.

### Cấu hình máy qua M503

```
echo:  M92 X800.00 Y800.00 Z800.00
echo:  M203 X50.00 Y50.00 Z20.00
echo:  M201 X500.00 Y500.00 Z200.00
```

Ba trục, không có trục E, không có dòng nào về hotend, bed, PID hay fan.

## Đường dừng spindle: kiểm chứng bằng đọc code

Ba đường dừng đều đã truy tới tận nơi gọi `cutter`:

| Tình huống | Đường thực thi | Trạng thái |
|---|---|---|
| `M5` trong chương trình | `M3-M5.cpp:153` | Có sẵn trong Marlin |
| Bấm STOP trên LCD | `menu_main.cpp:254` -> `ui.abort_print` -> `cardreader.h:170` -> `MarlinCore.cpp:1675` -> `:361` -> `cutter.kill()` tại `:372` | Có sẵn trong Marlin |
| Kill / M112 | `MarlinCore.cpp:896`, `:932` | Có sẵn trong Marlin |
| **Chương trình kết thúc thiếu `M5`** | `M1001.cpp` | **Lỗ hổng, đã tự thêm `cutter.disable()`** |

## Chưa kiểm chứng

- Nhìn bằng mắt trên LCD: menu Spindle Control, mục đặt RPM, mục Toggle.
- Trạng thái chân ENA và PWM trong cửa sổ Components của simulator.
- Chạy một file G-code phay thật từ thẻ SD ảo.
- Build cho board thật (chưa chốt board).
