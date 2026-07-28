# Kiểm chứng trên Simulator

Ngày: 2026-07-28. Build: `simulator_macos_release`.

## Cách chạy và cách gửi G-code

```sh
PATH=~/.local/gccshim:$PATH pio run -e simulator_macos_release
pkill -f MarlinSimulator
./.pio/build/simulator_macos_release/MarlinSimulator
```

Phải chạy ngoài sandbox, nếu không tiến trình thoát ngay với exit 0 và không log gì.

Gửi G-code qua TCP:

```sh
(printf 'M114\nG28\n'; sleep 5) | nc localhost 8099
```

Cấu hình `SERIAL_PORT_2 3` chỉ bật cho build simulator, vì MarlinSimUI nối socket 8099 vào
serial stream 3.

## Bốn lỗi của MarlinSimUI phải vá để chạy được máy laser

Tất cả đều nằm ở giả định "máy luôn là máy in 3D". Vá bằng
`buildroot/share/PlatformIO/scripts/sim_laser_libpatch.py`, idempotent, chạy pre-build.

| # | Lỗi | Triệu chứng | Cách vá |
|---|---|---|---|
| 1 | `AxisIndex` chỉ khai báo `E0` khi `EXTRUDERS > 0` nhưng `kinematic_update()` tham chiếu `AxisIndex::E0` vô điều kiện | Lỗi biên dịch `'E0' is not a member of 'AxisIndex'` | Cho `E0` thành vô điều kiện. Nó là phần tử cuối trước `COUNT` nên không có giá trị nào bị dịch |
| 2 | Component Fan0 guard bằng `#ifdef FAN0_PIN`, mà `pins_postprocess.h` luôn định nghĩa `FAN0_PIN`, bằng -1 khi không có fan | Segfault khi khởi động, exit 139, không log | Đổi guard thành `PIN_EXISTS(FAN0)` |
| 3 | `state.effector_position` chỉ được push một phần tử cho mỗi extruder, nhưng `kinematic_update()` luôn đọc `[0]` | Segfault `EXC_BAD_ACCESS address=0xc` trong `CartesianKinematicSystem::kinematic_update()`. Chỉ xảy ra ở bản release, bản debug không crash nên rất dễ tưởng là lỗi tối ưu hoá | Thêm một phần tử khi `EXTRUDERS == 0` |
| 4 | Không có hotend thì vòng lặp cập nhật effector không chạy, viewer đứng yên | Viewer không bám theo đầu laser | Khi `HOTENDS == 0` thì cập nhật `effector_position[0]` từ vị trí carriage |

Ngoài ra vá thêm một điểm tiện ích (không phải lỗi): MarlinSimUI chỉ đẩy dữ liệu từ socket
8099 **vào** serial stream 3 mà không gửi ngược ra, nên `nc localhost 8099` im lặng hoàn toàn.
Patch thêm phần mirror `transmit_buffer` ra socket để cổng 8099 thành serial hai chiều. Đây là
điều kiện để kiểm chứng tự động, và sau này để host nói chuyện với máy ảo.

Lưu ý cách debug: bản debug chạy được còn bản release crash. Cách tìm ra là chạy
`lldb -b -o run -o "bt 15" -o quit` trên **bản release**, ra ngay frame
`CartesianKinematicSystem::kinematic_update()`.

## Kết quả kiểm chứng

### M503 (dump cấu hình) xác nhận máy 3 trục, không nhiệt độ

```
echo:  M92 X80.00 Y80.00 Z400.00
echo:  M203 X400.00 Y400.00 Z8.00
echo:  M201 X3000.00 Y3000.00 Z100.00
```

Không có dòng nào về hotend, bed, PID hay fan.

### Chuỗi lệnh kiểu LightBurn

```
M106 S128  -> ok
G1 X20 Y20 F3000 -> ok
M106 S255  -> ok
G1 X40 F3000 -> ok
M107       -> ok
M114       -> X:40.00 Y:20.00 Z:5.00
```

Không có "Unknown command". Cầu nối `M106_AS_LASER_POWER` hoạt động.

### Chuỗi M3/M4/M5 vẫn dùng được

```
M3 S200 -> ok
G1 X10 F1200 -> ok
M5 -> ok
M114 -> X:10.00 Y:0.00 Z:0.00
```

### Homing chỉ X/Y

`G28` xong: `X:0.00 Y:0.00 Z:0.00`. X và Y về gốc, Z giữ nguyên.

**Một lỗi phát hiện qua chạy thật:** lần đầu chạy `G28` bàn tự nâng lên 5 mm
(`Z:5.00 Count Z:2000`). Nguyên nhân: `Z_HOMING_HEIGHT` không được định nghĩa nên
`Conditionals_post.h:3114-3118` lấy giá trị từ `Z_CLEARANCE_BETWEEN_PROBES` (bằng 5), và
`G28.cpp:426-429` nâng Z trước khi chạy ngang. Với máy laser việc này làm lệch tiêu cự và
nguy hiểm hơn là đẩy một trục không có endstop vào giới hạn cơ khí. Đã sửa bằng
`#define Z_HOMING_HEIGHT 0` trong `Configuration.h`. Chạy lại thì Z giữ 0.00.

## Chưa kiểm chứng

- Hiển thị LCD (icon, nhãn Bed, menu Laser, Test Pulse 2000 ms): cần nhìn bằng mắt trong cửa
  sổ `Components` của simulator.
- Đọc file G-code laser thật từ thẻ SD ảo.
- Build cho board thật SKR.
