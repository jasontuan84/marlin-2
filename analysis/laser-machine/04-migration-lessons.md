# Kinh nghiệm migrate Marlin 2 sang máy Laser Diode

Ghi lại từ lần migrate thật trên branch `lab/marlin-laser`, base Marlin 2.1.2.8, ngày
2026-07-27 và 2026-07-28. Mọi mục đều kèm bằng chứng cụ thể để lần sau không phải dò lại.

---

## Phần 1. Bài học về phương pháp

### 1.1 "Tắt config" không có nghĩa là "đã xoá khỏi firmware"

Đây là bài học lớn nhất. Marlin guard code bằng macro, nên tắt một option thường làm file
biên dịch ra object rỗng. Nhưng có ba trạng thái khác nhau, đừng nhầm:

| Trạng thái | Cách nhận biết |
|---|---|
| File không được biên dịch | Không có `.o` trong `.pio/build/<env>/src/src/...` |
| File biên dịch nhưng rỗng | Có `.o` nhưng chỉ vài KB, không có symbol thực |
| Code thật sự nằm trong firmware | Symbol có mặt trong **binary đã link** |

**Cách kiểm chứng duy nhất đáng tin** là soi binary đã link, không phải đếm file `.o`:

```sh
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c "GcodeSuite::M106"
```

Đừng dùng kích thước file `.o` để đánh giá. Với `-flto`, object chứa cả IR nên
`menu_temperature.o` nặng 655 KB dù bên trong rỗng hoàn toàn.

### 1.2 Build PASS không có nghĩa là chạy được

Trong lần migrate này, build PASS nhưng chương trình segfault ngay khi khởi động, hai lần,
vì hai nguyên nhân khác nhau. Sau **mỗi** thay đổi cấu hình đáng kể, phải chạy thật.

Nghiêm trọng hơn: **bản debug chạy bình thường, chỉ bản release crash.** Nếu chỉ test bản
debug thì sẽ tưởng mọi thứ ổn. Cách tìm ra:

```sh
lldb -b -o "run" -o "bt 15" -o "quit" ./.pio/build/simulator_macos_release/MarlinSimulator
```

Ra ngay frame `CartesianKinematicSystem::kinematic_update()` với `EXC_BAD_ACCESS address=0xc`.

### 1.3 Sanity check của Marlin là bản đồ, không phải chướng ngại vật

Mỗi lần build lỗi, `SanityCheck.h` nói chính xác cấu hình đang mâu thuẫn ở đâu. Trình tự lỗi
gặp phải theo đúng thứ tự, mỗi lỗi dạy một điều:

| Lỗi | Ý nghĩa |
|---|---|
| `Enable USE_ZMIN_PLUG when homing Z to MIN` (`SanityCheck.h:2295`) | Marlin bắt buộc có endstop plug theo hướng home, kể cả khi bạn không định home trục đó. Giữ `USE_ZMIN_PLUG` bật và chặn homing ở tầng G28 |
| `DEFAULT_AXIS_STEPS_PER_UNIT has too many elements. (Should be 3+0)` | `EXTRUDERS 0` làm mọi mảng per-axis phải rút còn 3 phần tử |
| `AXIS_RELATIVE_MODES must contain X Y Z elements` | Cùng nguyên nhân, nhưng nằm ở `Configuration_adv.h` |
| `MANUAL_FEEDRATE has too many elements` | Cùng nguyên nhân |
| `SPINDLE_LASER_PWM_PIN must use SERVO0, SERVO1 or SERVO3 connector` | HAL simulator giới hạn chân PWM ở 4, 6, 11 |
| `Features requiring Hardware PWM ... not yet supported for HAL/LINUX` | HAL simulator không có hardware PWM, phải bỏ định nghĩa `SPINDLE_LASER_FREQUENCY` khi build sim |

Đọc kỹ thông báo trước khi sửa. Cả 6 lỗi trên đều là chỉ dẫn đúng.

### 1.4 Sửa config bằng script có sẵn của Marlin, đừng sửa tay

```sh
./buildroot/bin/opt_enable  REPRAP_DISCOUNT_FULL_GRAPHIC_SMART_CONTROLLER SDSUPPORT
./buildroot/bin/opt_disable PIDTEMP THERMAL_PROTECTION_HOTENDS USE_ZMIN_PLUG
./buildroot/bin/opt_set     EXTRUDERS 0 TEMP_SENSOR_0 0 X_BED_SIZE 400
```

Nhược điểm nhỏ: `opt_set` để lại comment giá trị cũ dạng `#define EXTRUDERS 0 // 1`. Chấp
nhận được, và nó cho biết giá trị gốc là gì.

Chỉ sửa tay khi cần thêm comment giải thích hoặc thêm option mới.

### 1.5 File nguồn mới phải đăng ký trong `ini/features.ini`

Tạo `Marlin/src/gcode/control/M106_M107_laser.cpp` xong, build vẫn báo undefined symbol vì
file không được biên dịch. Marlin lọc file theo feature:

```ini
M106_AS_LASER_POWER = build_src_filter=+<src/gcode/control/M106_M107_laser.cpp>
```

Cách này còn có lợi: khi tắt option thì file cũng bị loại khỏi build.

### 1.6 Thêm G-code mới phải sửa đủ ba chỗ

1. Khai báo trong `Marlin/src/gcode/gcode.h` (nhớ guard đúng điều kiện)
2. Dispatch trong `Marlin/src/gcode/gcode.cpp` (`case 106:`)
3. File cài đặt, có guard riêng ở đầu file

Thiếu bước 1 thì lỗi "out-of-line definition does not match any declaration". Thiếu bước 2 thì
lệnh biên dịch vào firmware nhưng không ai gọi.

### 1.7 Override pin chỉ ăn khi file pins có `#ifndef`

Đặt `#define FAN0_PIN -1` trong `Configuration.h` là đủ để tắt fan 0, nhưng board simulator
định nghĩa `FAN1_PIN` đến `FAN7_PIN` **không có `#ifndef`** (`pins_RAMPS_NATIVE.h:185-191`).
Kết quả: `FAN_COUNT` vẫn là 8, `HAS_FAN` vẫn đúng, toàn bộ code fan vẫn vào firmware, dù
tưởng đã tắt.

Trước khi override pin, luôn kiểm tra file pins của board:

```sh
grep -n "FAN\|HEATER\|SPINDLE" Marlin/src/pins/<...>/pins_<BOARD>.h
```

Board BTT SKR guard đầy đủ, board simulator thì không.

### 1.8 Truy dấu macro suy diễn thay vì đoán

Khi thấy fan vẫn còn trong binary, đường truy là:

```
HAS_FAN  <- Conditionals_post.h:2568  (#if FAN_COUNT > 0)
FAN_COUNT <- Conditionals_post.h:2540-2566 (theo HAS_FAN0..HAS_FAN11)
HAS_FAN0  <- Conditionals_post.h:2497  (_HAS_FAN(0))
_HAS_FAN(F) <- Conditionals_post.h:2490 (PIN_EXISTS(FAN##F) && ...)
```

Đi ngược từ macro tới định nghĩa mất 4 lệnh grep và cho câu trả lời chắc chắn, nhanh hơn thử
sai nhiều lần.

### 1.9 Đừng đoán dialect G-code của phần mềm CAM

Suýt hỏng cả thiết kế. Giả định ban đầu là LightBurn phát `M3/M4 S` như GRBL, nên đã xoá sạch
`M106`/`M107` cùng với fan. Thực tế device profile Marlin của LightBurn dùng `M106 S<0-255>`
và `M107`.

Bài học: xác minh dialect **trước** khi quyết định xoá đường lệnh nào. Nếu không xác minh
được thì xuất một file nhỏ từ chính phần mềm CAM đó rồi đọc.

### 1.10 Verify trên cả simulator lẫn board thật

Simulator bắt được lỗi logic và LCD, nhưng chân và HAL thì khác hẳn. Chỉ khi build
`pio run -e LPC1769` mới biết `P2_00`/`P2_07` có hợp lệ không.

Cấu hình nên tách theo build, dùng `__PLAT_NATIVE_SIM__` để phân nhánh:

```c
#ifdef __PLAT_NATIVE_SIM__
  #define SPINDLE_LASER_PWM_PIN 6
#else
  #define SPINDLE_LASER_PWM_PIN P2_00
#endif
```

`MOTHERBOARD` thì không cần phân nhánh vì env simulator đã ép `-DMOTHERBOARD=BOARD_SIMULATED`
và `Configuration.h` bọc nó trong `#ifndef`.

---

## Phần 2. Hiệu ứng dây chuyền của `EXTRUDERS 0`

Đây là thay đổi lan rộng nhất. Danh sách đầy đủ những chỗ phải sửa theo:

| Chỗ bị ảnh hưởng | Việc phải làm |
|---|---|
| `DEFAULT_AXIS_STEPS_PER_UNIT`, `DEFAULT_MAX_FEEDRATE`, `DEFAULT_MAX_ACCELERATION` | Rút từ 4 xuống 3 phần tử |
| `AXIS_RELATIVE_MODES`, `MANUAL_FEEDRATE` (`Configuration_adv.h`) | Rút xuống 3 phần tử |
| `E0_DRIVER_TYPE` | Tắt. Socket E0 rảnh, dùng cho motor Y2 |
| `Y2_DRIVER_TYPE` | Bật thì Marlin tự lấy chân từ socket E driver (`pins_postprocess.h:959-970`) |
| `TEMP_SENSOR_0`, `PIDTEMP`, `PREVENT_COLD_EXTRUSION`, `THERMAL_PROTECTION_HOTENDS` | Tắt hết, nếu không sanity check sẽ đòi `HEATER_0_PIN` và `TEMP_0_PIN` |
| MarlinSimUI | Không chạy được nếu không vá, xem phần 3 |

`HOTENDS` trở thành 0 kéo theo `HAS_TEMPERATURE` = 0, và điều đó tự động xoá menu Temperature,
menu preheat, M104, M140 khỏi firmware mà không cần đụng gì thêm. Marlin guard rất tốt ở chỗ
này.

---

## Phần 3. MarlinSimUI giả định máy luôn là máy in 3D

Bốn lỗi phải vá, đều là lỗi upstream của MarlinSimUI chứ không phải của Marlin hay của cấu
hình. Đây là phần tốn thời gian nhất của cả lần migrate.

| # | Vị trí | Vấn đề | Triệu chứng |
|---|---|---|---|
| 1 | `KinematicSystem.cpp:44-89`, `:205`, `:372` | enum `AxisIndex` chỉ có `E0` khi `EXTRUDERS > 0`, nhưng code tham chiếu `AxisIndex::E0` vô điều kiện trong vòng lặp không bao giờ chạy | Lỗi biên dịch |
| 2 | `virtual_printer.cpp:147` | Guard `#ifdef FAN0_PIN`, mà `pins_postprocess.h:473` luôn định nghĩa `FAN0_PIN` (bằng -1 khi không có fan) nên guard luôn đúng, tạo `PWMReader` trên pin -1 | Segfault khi khởi động, exit 139, **không log gì** |
| 3 | `KinematicSystem.cpp:113`, `:223` | `effector_position` chỉ push một phần tử cho mỗi extruder, nhưng `kinematic_update()` luôn đọc `[0]` | Segfault `EXC_BAD_ACCESS address=0xc`, **chỉ ở bản release** |
| 4 | `KinematicSystem.cpp:218-220` | Vòng lặp cập nhật effector chạy theo `HOTENDS`, bằng 0 thì viewer không bao giờ cập nhật | Viewer đứng yên, không phải crash |

Tiện thể vá thêm một điểm không phải lỗi: MarlinSimUI chỉ đẩy dữ liệu từ socket 8099 **vào**
serial stream 3 (`execution_control.cpp:72-77`) mà không gửi ngược ra, nên `nc localhost 8099`
im lặng hoàn toàn. Vá thêm phần mirror `transmit_buffer` ra socket thì cổng 8099 thành serial
hai chiều, và đó là điều kiện để kiểm chứng tự động.

### Mẫu vá thư viện vendor: pre-script idempotent

`.pio/libdeps` không nằm trong git và bị tải lại bất cứ lúc nào, nên không thể sửa tay. Cách
làm bền vững là script pre-build:

- `buildroot/share/PlatformIO/scripts/sim_laser_libpatch.py`
- Đăng ký ở `[simulator_common] extra_scripts` trong `ini/native.ini`
- Mỗi patch là bộ ba (đường dẫn, chuỗi cần tìm, chuỗi thay thế), chỉ thay khi tìm thấy nên
  chạy nhiều lần không sao
- Bỏ qua im lặng khi file không tồn tại, để lần đầu build (chưa tải lib) không vỡ

Mẫu này áp dụng được cho mọi thư viện vendor cần vá.

---

## Phần 4. Bài học điện tử, không phải phần mềm

### 4.1 Ba lý do không dùng MOSFET đầu nung để điều khiển power laser

Ý tưởng ban đầu rất tự nhiên: đầu nung không dùng nữa thì lấy MOSFET đó chạy laser. Sai vì ba
lý do độc lập:

1. **Sai mức điện áp.** MOSFET đóng cắt ở mức nguồn 12/24V, còn ngõ TTL của module là ngõ vào
   logic. Đấu vào là hỏng module.
2. **Tần số PWM quá thấp.** Marlin điều khiển heater bằng soft PWM tần số thấp vì heater là
   tải nhiệt. Khắc laser cần từ 1 kHz trở lên, thấp hơn sẽ thấy sọc trên vật liệu.
3. **MOSFET low-side bị vô hiệu bởi GND chung.** Điểm dễ bỏ sót nhất. MOSFET trên board cắt
   phía âm, nhưng module laser phải dùng chung GND với board để chân TTL có mốc tham chiếu.
   GND đã chung thì dòng có đường về khác, cắt MOSFET không thực sự cắt được nguồn. Muốn cắt
   thật phải cắt phía dương bằng relay hoặc SSR.

### 4.2 Board 32-bit thì phải để ý mức logic

RAMPS là AVR 5V, SKR là LPC hoặc STM32 xuất **3.3V**. Ngõ TTL module thường ghi 5V. Nhiều
module chấp nhận 3.3V nhưng không phải tất cả. Nếu thiếu thì laser không lên đủ công suất
hoặc không phản hồi ở S nhỏ. Giải pháp: level shifter trên đường PWM.

### 4.3 Chọn chân PWM phải tránh timer của firmware

Trên AVR, Timer1 là của stepper và Timer0 là millis, nên D6 (Timer4) là chân an toàn, và đó
cũng là chân Marlin chọn mặc định cho cutter trên RAMPS. Trên LPC, `P2_00` (header SERVO0) là
chân PWM phần cứng và mang logic thuần, khác với header fan vốn đã qua MOSFET 12/24V.

Nguyên tắc chung: **không lấy chân đã đi qua MOSFET để làm tín hiệu TTL.**

---

## Phần 5. Bài học về giao diện LCD

### 5.1 Đổi tên trục chỉ đổi được ở tầng hiển thị

Marlin không có cơ chế rename trục Z. `AXIS4_NAME` chỉ áp dụng cho trục phụ I/J/K
(`Configuration.h:205`). Muốn gọi Z là "Bed" phải sửa từng chỗ hiển thị:

| Chỗ | Cách sửa |
|---|---|
| Menu Move (`menu_motion.cpp:216-229`) | Dùng chuỗi riêng thay cho `MSG_MOVE_N` khi trục là Z |
| Tiêu đề STATIC_ITEM (`menu_motion.cpp:149-150`) | Tương tự |
| Màn hình edit (`menu_motion.cpp:87-90`) | Tương tự |
| Dòng toạ độ status screen (`status_screen_DOGM.cpp:424`) | Chỉ vừa **một ký tự**, nên dùng 'B' chứ không để được cả chữ "Bed" |

Và quan trọng: **giữ nguyên 'Z' trong G-code**, chỉ đổi nhãn hiển thị, để mọi file CAM vẫn
tương thích.

### 5.2 Giới hạn số chữ số của menu edit item

Muốn Test Pulse lên 2000 ms thì `LASER_TEST_PULSE_MAX` không đủ, phải đổi cả kiểu edit item
từ `uint16_3` sang `uint16_4` trong `spindle_laser_types.h:81`. Lưu ý `uint16_4` có scale
0.1 nên mỗi nấc encoder đi 10 ms chứ không phải 1 ms.

### 5.3 Không cấu hình display thì simulator không tạo panel LCD

Mất một vòng lặp mới nhận ra: build sạch, chạy được, nhưng không thấy LCD đâu, đơn giản vì
`Configuration.h` chưa bật controller nào. MarlinSimUI dựng panel LCD theo cấu hình, và nó
nằm trong cửa sổ **Components** với tên `ST7920Device Display` chứ không phải cửa sổ riêng.

---

## Phần 6. Những lỗi chỉ lộ ra khi chạy, không lộ khi build

Danh sách này đáng giá nhất, vì build PASS hoàn toàn ở cả hai trường hợp:

| Lỗi | Cách phát hiện | Nguyên nhân |
|---|---|---|
| `G28` nâng bàn 5 mm | Chạy `G28` rồi `M114`, thấy `Z:5.00` | `Z_HOMING_HEIGHT` không định nghĩa nên rơi về `Z_CLEARANCE_BETWEEN_PROBES` (`Conditionals_post.h:3114-3118`), rồi `G28.cpp:426-429` nâng Z trước khi chạy ngang. Với máy laser là lệch tiêu cự và có thể đẩy trục không endstop vào giới hạn cơ khí |
| Segfault khi khởi động | Chạy thật, exit 139 | MarlinSimUI, xem phần 3 |

Bài học: sau khi build xong phải chạy một chuỗi G-code cơ bản và **đọc `M114`**, đừng chỉ nhìn
"ok".

---

## Phần 7. Môi trường phát triển trên macOS Apple Silicon

Chi tiết đầy đủ ở `analysis/laser-machine/03-simulator-verification.md` và trong
`00-overview.md`. Vài điểm cần nhớ:

- Simulator cần GCC thật. `simulator.py` chặn nếu `which gcc` là clang của Apple.
- **Không chạy `buildroot/bin/mac_gcc homebrew`** trừ khi bạn chấp nhận nó symlink
  `gcc`/`g++`/`cc` thẳng vào `/opt/homebrew/bin`, che clang của cả máy. Thay vào đó tạo thư
  mục shim riêng (`~/.local/gccshim`) và chỉ prepend vào PATH khi build.
- Phần `[simulator_macos]` trong `ini/native.ini` chỉ có đường dẫn MacPorts `/opt/local`, phải
  thêm đường dẫn Homebrew arm64.
- Chạy simulator phải ở ngoài sandbox, nếu không nó thoát ngay với exit 0 và không log gì.
- Đóng cửa sổ không chắc đã kill tiến trình. Tiến trình cũ giữ port 8099 làm lần sau báo
  `SDLNet_TCP_Open: Couldn't bind to local port`. Luôn `pkill -f MarlinSimulator` trước.

---

## Phần 8. Checklist cho lần migrate Marlin sang máy phi-máy-in tiếp theo

1. Tạo branch riêng, đừng làm trên `main`.
2. Dựng được simulator **trước khi** đổi bất cứ config nào, để có mốc so sánh.
3. Xác minh dialect G-code của phần mềm CAM sẽ dùng. Xuất thử một file và đọc.
4. Tắt các subsystem không dùng bằng `opt_disable`/`opt_set`, build, đọc sanity check, sửa,
   lặp lại cho tới khi PASS.
5. Kiểm chứng bằng `nm` trên binary đã link xem thứ gì thật sự còn trong firmware.
6. Chạy thật. Gửi `M115`, `G28`, `M114`, và các lệnh đặc thù của máy. Đọc kỹ output.
7. Với mỗi hành vi lạ, truy ngược macro tới định nghĩa thay vì thử sai.
8. Build cho board thật, không chỉ simulator.
9. Ghi lại mọi quyết định kèm lý do, đặc biệt là các quyết định về điện tử.
10. Khi phải vá thư viện vendor, viết pre-script idempotent chứ đừng sửa tay trong `.pio`.
