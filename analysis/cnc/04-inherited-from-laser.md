# Thừa hưởng gì từ lần migrate laser

Lần migrate laser (`lab/marlin-laser`) gặp 23 issue và mất nhiều vòng thử sai. Lần này build
PASS ngay từ lần đầu và không gặp lỗi sanity check nào. Đây là những gì mang sang.

## 1. Mang nguyên một commit hạ tầng simulator

```sh
git switch -c lab/cnc origin/main
git cherry-pick cea368b
```

Commit `cea368b` từ nhánh laser chứa toàn bộ phần sửa để simulator chạy được với **máy không
có bộ phận máy in**, và nó không hề mang tính laser:

| Nội dung | Vì sao CNC cũng cần |
|---|---|
| `NO_COMPILE_TIME_PWM` trong HAL NATIVE_SIM | CNC cũng cấu hình chân PWM cho cutter, cũng gặp lỗi `_TEST_PWM` |
| `#ifndef` cho `FAN1_PIN` tới `FAN7_PIN` | CNC cũng bỏ hết fan, cũng gặp bẫy `FAN_COUNT` vẫn bằng 8 |
| Script vá MarlinSimUI (4 patch) | CNC cũng có `EXTRUDERS 0`, `HOTENDS 0`, không fan, nên vấp đúng 4 lỗi đó |
| Mirror serial ra socket TCP 8099 | Điều kiện để kiểm chứng tự động bằng `nc` |

Script được đổi tên từ `sim_laser_libpatch.py` thành `sim_no_printer_libpatch.py` cho đúng bản
chất: nó vá cho mọi máy không phải máy in, không riêng gì laser.

**Tiết kiệm:** 4 issue chặn hoàn toàn (2 lỗi biên dịch, 2 segfault), trong đó có một segfault
chỉ xuất hiện ở bản release và phải dùng lldb mới tìm ra.

## 2. Áp trước các bài học về config

Sáu lỗi sanity check ở nhánh laser đều được xử lý ngay từ lần sửa config đầu tiên:

| Bài học từ laser | Áp dụng cho CNC |
|---|---|
| `EXTRUDERS 0` làm mảng per-axis phải còn 3 phần tử | Sửa luôn `DEFAULT_AXIS_STEPS_PER_UNIT`, `DEFAULT_MAX_FEEDRATE`, `DEFAULT_MAX_ACCELERATION`, `AXIS_RELATIVE_MODES`, `MANUAL_FEEDRATE` cùng lúc |
| Marlin đòi endstop plug theo hướng home | CNC home Z lên đỉnh nên bật `USE_ZMAX_PLUG` và tắt `USE_ZMIN_PLUG` ngay |
| HAL simulator không có hardware PWM | Bọc `SPINDLE_LASER_FREQUENCY` trong `#ifndef __PLAT_NATIVE_SIM__` ngay từ đầu |
| Chân PWM trên simulator phải là 4, 6 hoặc 11 | Đặt `SPINDLE_LASER_PWM_PIN 6` cho build simulator ngay từ đầu |
| Tắt sensor nhiệt kéo theo phải tắt PID và thermal protection | Làm cùng một lệnh `opt_disable` |
| Override chân chỉ ăn khi file pins có `#ifndef` | Đã có sẵn nhờ cherry-pick |

## 3. Áp trước phương pháp kiểm chứng

| Phương pháp | Kết quả ở lần này |
|---|---|
| Kiểm chứng bằng `nm` trên binary đã link, không tin file `.o` | Xác nhận `G29`, `M420`, `M106`, `M104` đều bằng 0 |
| Build PASS chưa phải xong, phải chạy thật và đọc `M114` | Phát hiện ngay Z home lên 80 mm đúng ý, và đo được độ trễ 5 giây của `POWERUP_DELAY` |
| Truy ngược macro thay vì đoán | Không phải dùng lần này, vì các bẫy đã biết trước |
| Vá thư viện vendor bằng pre-script idempotent | Dùng lại nguyên xi |

## 4. Bài học mới, riêng của CNC

Những điều lần laser không có:

1. **Trục Z của CNC phải home lên đỉnh.** Ngược hoàn toàn với máy in (home xuống bàn) và với
   máy laser (không home Z). Home Z xuống trên máy CNC là đâm mũi dao vào bàn.
2. **`M1001` không tắt cutter.** Marlin gốc tắt cutter ở đường abort và đường kill, nhưng
   không tắt khi file SD chạy xong bình thường. Với laser thì `LASER_SAFETY_TIMEOUT_MS` che
   được lỗ hổng này (laser tự tắt khi không có chuyển động), nhưng **spindle không có cơ chế
   timeout tương đương**, nên nó sẽ quay mãi. Đây là lỗ hổng an toàn thật sự và chỉ lộ ra khi
   đọc kỹ luồng kết thúc job.
3. **Ngõ analog 0-10V của biến tần không nhận trực tiếp PWM 5V hay 3.3V.** Cùng họ với bài học
   "MOSFET đầu nung không điều khiển được ngõ TTL" ở nhánh laser: luôn kiểm tra mức điện áp hai
   đầu trước khi nối.
4. **Marlin đã tách nhánh SPINDLE và LASER trong menu LCD sẵn.** Không phải viết thêm code cho
   yêu cầu "bật tắt tay từ LCD", chỉ cần bật `SPINDLE_FEATURE`.

## 5. So sánh hai lần migrate

| | Laser | CNC |
|---|---|---|
| Số issue chặn | 12 | 0 |
| Số lần build lỗi trước khi PASS | 5 | 0 |
| Segfault khi chạy | 2 | 0 |
| Số file code phải sửa | 8 | 1 |
| Số patch MarlinSimUI phải tự tìm ra | 4 | 0 (dùng lại) |

Phần lớn khác biệt đến từ commit hạ tầng mang sang và từ việc biết trước `EXTRUDERS 0` ảnh
hưởng những đâu. Đây là lý do tài liệu hoá lần đầu có giá trị.
