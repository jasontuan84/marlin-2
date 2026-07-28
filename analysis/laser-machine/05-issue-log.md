# Nhật ký issue trong quá trình migrate

Toàn bộ 23 vấn đề đã gặp, theo đúng thứ tự thời gian, kèm triệu chứng, nguyên nhân gốc và
cách xử lý. Mục đích: lần sau gặp lại thì tra thẳng bảng này.

Ký hiệu mức độ: **C** = chặn hoàn toàn, **M** = mất thời gian nhưng có đường vòng, **N** = nhỏ.

## Bảng tra nhanh

| # | Vấn đề | Mức | Giai đoạn |
|---|---|---|---|
| 1 | Không build được simulator vì clang | C | Dựng môi trường |
| 2 | `native.ini` chỉ có đường dẫn MacPorts | C | Dựng môi trường |
| 3 | `mac_gcc homebrew` che clang toàn máy | M | Dựng môi trường |
| 4 | Simulator thoát ngay, exit 0, không log | C | Chạy thử |
| 5 | `SDLNet_TCP_Open: Couldn't bind to local port` | N | Chạy thử |
| 6 | Không thấy LCD đâu | M | Chạy thử |
| 7 | `nc localhost 8099` kết nối được nhưng câm | M | Chạy thử |
| 8 | `#error Enable USE_ZMIN_PLUG when homing Z to MIN` | C | Config laser |
| 9 | `_TEST_PWM` missing binary operator | C | Config laser |
| 10 | Hardware PWM không hỗ trợ trên HAL/LINUX | C | Config laser |
| 11 | Static assert mảng per-axis "Should be 3+0" | C | Config laser |
| 12 | `'E0' is not a member of 'AxisIndex'` | C | Config laser |
| 13 | Fan vẫn nằm trong firmware dù đã tắt | M | Xoá thành phần |
| 14 | File nguồn mới không được biên dịch | C | Thêm M106 |
| 15 | Out-of-line definition does not match declaration | C | Thêm M106 |
| 16 | Link lỗi undefined `GcodeSuite::M106` | C | Thêm M106 |
| 17 | Segfault khi khởi động, exit 139 | C | Chạy thử |
| 18 | Vẫn segfault, và chỉ ở bản release | C | Chạy thử |
| 19 | Viewer không bám theo đầu laser | N | Chạy thử |
| 20 | Serial qua TCP vẫn câm dù đã bật `SERIAL_PORT_2` | M | Kiểm chứng |
| 21 | `G28` nâng bàn lên 5 mm | M | Kiểm chứng |
| 22 | Build báo SUCCESS nhưng binary không được link lại | M | Xuyên suốt |
| 23 | Lệnh sau `cd` chạy sai thư mục | N | Xuyên suốt |

---

## Chi tiết

### 1. Không build được simulator vì clang

**Triệu chứng:** `simulator.py` dừng build với thông báo "Can't build Marlin Native on macOS
using the included version of GCC (clang)".

**Nguyên nhân:** `buildroot/share/PlatformIO/scripts/simulator.py:30-34` kiểm tra
`shutil.which('gcc')` và từ chối nếu là `/usr/bin/gcc`. Marlin native cần GCC thật.

**Xử lý:** `brew install gcc@14 glm sdl2_net platformio`, rồi tạo thư mục shim với symlink
`gcc`, `g++`, `cpp`, `cc` trỏ tới `gcc-14`, prepend vào PATH khi build:

```sh
PATH=~/.local/gccshim:$PATH pio run -e simulator_macos_release
```

---

### 2. `native.ini` chỉ có đường dẫn MacPorts

**Triệu chứng:** Không tìm thấy header SDL2 và glm trên máy Apple Silicon dùng Homebrew.

**Nguyên nhân:** `[simulator_macos]` trong `ini/native.ini` viết cho MacPorts Intel, chỉ có
`/opt/local/include`, `/opt/local/lib`.

**Xử lý:** Thêm `/opt/homebrew/include`, `/opt/homebrew/include/SDL2`, `-L/opt/homebrew/lib`.
Đường dẫn không tồn tại thì GCC bỏ qua, nên máy MacPorts vẫn chạy bình thường.

---

### 3. `mac_gcc homebrew` che clang toàn máy

**Triệu chứng:** Chưa xảy ra vì đã tránh, nhưng cần ghi lại.

**Nguyên nhân:** `buildroot/bin/mac_gcc homebrew` tạo symlink `gcc`, `g++`, `cc`, `cpp` ngay
trong `/opt/homebrew/bin`, tức mọi dự án khác trên máy dùng `cc` cũng sẽ ăn GCC thay vì clang.

**Xử lý:** Không chạy script đó. Dùng thư mục shim riêng chỉ nạp vào PATH lúc build Marlin.

---

### 4. Simulator thoát ngay, exit 0, không log

**Triệu chứng:** Binary chạy xong lập tức, exit code 0, không in gì cả.

**Nguyên nhân:** Chạy trong sandbox nên không kết nối được WindowServer của macOS. SDL thất
bại im lặng.

**Xử lý:** Chạy ngoài sandbox. Đây là triệu chứng rất dễ nhầm với crash, phân biệt bằng exit
code: 0 là vấn đề môi trường, 139 là segfault thật.

---

### 5. `SDLNet_TCP_Open: Couldn't bind to local port`

**Triệu chứng:** Instance mới không mở được socket serial.

**Nguyên nhân:** Đóng cửa sổ simulator không chắc kill tiến trình. Tiến trình cũ vẫn giữ port
8099.

**Xử lý:** `pkill -f MarlinSimulator` trước mỗi lần chạy.

---

### 6. Không thấy LCD đâu

**Triệu chứng:** Simulator chạy, cửa sổ hiện ra, nhưng không có màn hình LCD nào.

**Nguyên nhân:** Hai tầng. Thứ nhất, `Configuration.h` chưa bật controller nào nên MarlinSimUI
không tạo component display. Thứ hai, kể cả khi bật, LCD không phải cửa sổ riêng mà nằm trong
cửa sổ **Components** với tên `ST7920Device Display` (`virtual_printer.cpp:186`).

**Xử lý:** Bật `REPRAP_DISCOUNT_FULL_GRAPHIC_SMART_CONTROLLER`, rồi mở
View > Panel > Components.

---

### 7. `nc localhost 8099` kết nối được nhưng câm

**Triệu chứng:** Kết nối TCP thành công, gửi `M115` không có phản hồi nào.

**Nguyên nhân:** MarlinSimUI nối socket 8099 vào `serial_stream_3`
(`execution_control.cpp:76`), trong khi `SERIAL_PORT` của Marlin là 0. Lệnh gửi vào cổng mà
firmware không đọc.

**Xử lý:** Thêm `#define SERIAL_PORT_2 3` (chỉ cho build simulator). Xem tiếp issue 20, vì
riêng thế vẫn chưa đủ.

---

### 8. `#error Enable USE_ZMIN_PLUG when homing Z to MIN`

**Triệu chứng:** Build lỗi sau khi tắt `USE_ZMIN_PLUG` với ý định bỏ homing trục Z.

**Nguyên nhân:** `SanityCheck.h:2295` bắt buộc phải có endstop plug theo hướng home, bất kể
bạn có định home trục đó hay không. Marlin không có option "trục này không bao giờ home".

**Xử lý:** Giữ `USE_ZMIN_PLUG` bật (dù không có công tắc nào gắn vào), rồi chặn homing ở tầng
G28 bằng option mới `NO_HOMING_Z_AXIS`:

```c
doZ = DISABLED(NO_HOMING_Z_AXIS) && (home_all || homeZ),
```

Kèm theo phải gọi `set_axis_homed(Z_AXIS)` và `set_axis_trusted(Z_AXIS)` sau khi home, nếu
không `all_axes_homed()` không bao giờ đúng và LCD sẽ liên tục đòi home.

---

### 9. `_TEST_PWM` missing binary operator

**Triệu chứng:**
```
SanityCheck.h:2422:31: error: missing binary operator before token "("
SanityCheck.h:3572:12: note: in expansion of macro '_TEST_PWM'
```

**Nguyên nhân:** `SanityCheck.h:2421` dùng `PWM_PIN(P)` để kiểm tra chân có PWM ở compile
time. HAL NATIVE_SIM không định nghĩa macro `PWM_PIN`, cũng không định nghĩa
`NO_COMPILE_TIME_PWM` để bỏ qua bước kiểm tra, khác với HAL STM32 (`STM32/fastio.h:86`).

**Xử lý:** Thêm `#define NO_COMPILE_TIME_PWM` vào
`Marlin/src/HAL/NATIVE_SIM/fastio.h`. Đây là lỗ hổng của Marlin upstream, không phải của cấu
hình.

---

### 10. Hardware PWM không hỗ trợ trên HAL/LINUX

**Triệu chứng:**
```
HAL/NATIVE_SIM/inc/SanityCheck.h:34: error: "Features requiring Hardware PWM
(FAST_PWM_FAN, SPINDLE_LASER_FREQUENCY) are not yet supported for HAL/LINUX."
```

**Nguyên nhân:** `SPINDLE_LASER_FREQUENCY` nằm trong khối `SPINDLE_LASER_USE_PWM` nên tự động
được định nghĩa khi bật laser, nhưng HAL simulator không có hardware PWM.

**Xử lý:** Bọc định nghĩa đó lại, không định nghĩa khi build simulator:

```c
#ifndef __PLAT_NATIVE_SIM__
#define SPINDLE_LASER_FREQUENCY 2500
#endif
```

Không ảnh hưởng board thật vì `__PLAT_NATIVE_SIM__` chỉ có ở env simulator.

---

### 11. Static assert mảng per-axis "Should be 3+0"

**Triệu chứng:** Bốn assertion cùng lúc về `DEFAULT_AXIS_STEPS_PER_UNIT`,
`DEFAULT_MAX_FEEDRATE`, `DEFAULT_MAX_ACCELERATION`, `AXIS_RELATIVE_MODES`, `MANUAL_FEEDRATE`.

**Nguyên nhân:** `EXTRUDERS 0` làm số phần tử mong đợi rút từ 4 (XYZE) xuống 3 (XYZ).

**Xử lý:** Rút tất cả xuống 3 phần tử. Nhớ hai mảng nằm trong `Configuration_adv.h` chứ không
phải `Configuration.h`, dễ sót.

---

### 12. `'E0' is not a member of 'AxisIndex'`

**Triệu chứng:** Marlin biên dịch sạch, nhưng MarlinSimUI lỗi ở
`KinematicSystem.cpp:205` và `:372`.

**Nguyên nhân:** Enum `AxisIndex` (`KinematicSystem.cpp:44`) chỉ khai báo `E0` khi
`EXTRUDERS > 0`, nhưng `kinematic_update()` tham chiếu `AxisIndex::E0` vô điều kiện, bên trong
vòng lặp `for (i = 0; i < EXTRUDERS; ++i)` vốn không bao giờ chạy. Lỗi biên dịch chứ không
phải lỗi chạy.

**Xử lý:** Pre-script vá thư viện, làm `E0` thành vô điều kiện. `E0` là phần tử cuối trước
`COUNT` nên không giá trị enum nào bị dịch chỗ.

---

### 13. Fan vẫn nằm trong firmware dù đã tắt

**Triệu chứng:** Đã đặt `FAN0_PIN -1` nhưng `nm` trên binary vẫn thấy `GcodeSuite::M106`,
`Temperature::set_fan_speed`, `Temperature::fan_speed`.

**Nguyên nhân:** Board simulator định nghĩa `FAN1_PIN` đến `FAN7_PIN` **không kèm `#ifndef`**
(`pins_RAMPS_NATIVE.h:185-191`). `FAN_COUNT` vì thế vẫn là 8.

**Cách truy ra:** đi ngược chuỗi macro `HAS_FAN` -> `FAN_COUNT` -> `HAS_FAN0` -> `_HAS_FAN(F)`
-> `PIN_EXISTS(FAN##F)` trong `Conditionals_post.h`, rồi grep file pins của board.

**Xử lý:** Thêm `#ifndef` cho 7 chân đó trong file pins, và đặt cả 8 chân bằng -1 trong
`Configuration.h`. Sau đó `nm` xác nhận cả 5 symbol biến mất.

---

### 14, 15, 16. Thêm G-code mới: ba lỗi nối tiếp nhau

Khi thêm `M106_M107_laser.cpp`, gặp liên tiếp:

**15.** `error: out-of-line definition of 'M106' does not match any declaration in
'GcodeSuite'` vì khai báo trong `gcode.h:734` bị guard bằng `#if HAS_FAN`. Sửa thành
`#if HAS_FAN || ENABLED(M106_AS_LASER_POWER)`.

**16.** `ld: symbol(s) not found: GcodeSuite::M106() referenced from
GcodeSuite::process_parsed_command` vì đã bật dispatch nhưng file cài đặt không được biên dịch.

**14.** Nguyên nhân gốc của 16: Marlin lọc file nguồn theo feature. File mới phải đăng ký
trong `ini/features.ini`:

```ini
M106_AS_LASER_POWER = build_src_filter=+<src/gcode/control/M106_M107_laser.cpp>
```

**Bài học:** thêm G-code mới cho Marlin luôn là bốn bước, thiếu bước nào cũng lỗi ở một tầng
khác nhau: khai báo trong `gcode.h`, dispatch trong `gcode.cpp`, file cài đặt có guard,
và đăng ký trong `features.ini`.

---

### 17. Segfault khi khởi động, exit 139

**Triệu chứng:** Build PASS, chạy thì chết ngay, exit 139, không in ra gì.

**Nguyên nhân:** `virtual_printer.cpp:147` guard component Fan0 bằng `#ifdef FAN0_PIN`. Nhưng
`pins_postprocess.h:473` **luôn** định nghĩa `FAN0_PIN`, bằng -1 khi máy không có fan. Guard
luôn đúng nên MarlinSimUI tạo `PWMReader` trên pin -1, truy cập mảng Gpio ngoài biên.

**Xử lý:** Vá guard thành `#if PIN_EXISTS(FAN0)`.

**Bài học chung:** trong Marlin, `#ifdef <PIN>` gần như luôn sai, phải dùng `PIN_EXISTS()`.

---

### 18. Vẫn segfault, và chỉ ở bản release

**Triệu chứng:** Sau khi vá issue 17 vẫn chết. Nhưng `simulator_macos_debug` **chạy bình
thường**, chỉ `simulator_macos_release` chết. Rất dễ kết luận nhầm là lỗi tối ưu hoá của trình
biên dịch.

**Cách tìm:** chạy lldb trên chính **bản release**:

```sh
lldb -b -o "run" -o "bt 15" -o "quit" ./.pio/build/simulator_macos_release/MarlinSimulator
```

Kết quả: `EXC_BAD_ACCESS (code=1, address=0xc)` tại
`CartesianKinematicSystem::kinematic_update()`.

**Nguyên nhân:** `state.effector_position` chỉ được push một phần tử cho mỗi extruder
(`KinematicSystem.cpp:113`), nên với `EXTRUDERS 0` nó rỗng. Nhưng dòng `:223` luôn đọc
`state.effector_position[0].position`. Địa chỉ 0xc chính là offset của trường `position` trong
`extruder_state`.

**Xử lý:** Vá thêm một phần tử khi `EXTRUDERS == 0`.

**Bài học:** khi debug build chạy được mà release chết, đừng đổ cho compiler. Đó thường là
undefined behaviour thật, và debug chỉ tình cờ không nổ.

---

### 19. Viewer không bám theo đầu laser

**Triệu chứng:** Không crash, nhưng khung nhìn 3D đứng yên khi máy chạy.

**Nguyên nhân:** Vòng lặp cập nhật effector chạy theo `HOTENDS`, bằng 0 nên không cập nhật gì.

**Xử lý:** Vá thêm nhánh `#if HOTENDS == 0` cập nhật `effector_position[0]` từ vị trí carriage.

---

### 20. Serial qua TCP vẫn câm dù đã bật `SERIAL_PORT_2`

**Triệu chứng:** Sau khi thêm `SERIAL_PORT_2 3`, gửi lệnh vào 8099 vẫn không có phản hồi.

**Nguyên nhân:** Đọc `execution_control.cpp:72-77` thấy MarlinSimUI chỉ đẩy dữ liệu từ socket
**vào** `serial_stream_3.receive_buffer`, và không có đoạn nào gửi `transmit_buffer` ngược ra
socket. Cổng 8099 là một chiều theo thiết kế.

**Xử lý:** Vá thêm phần mirror, đặt **trước** đoạn đọc của `Serial Monitor(3)` vì cả hai cùng
rút dữ liệu từ một buffer:

```cpp
uint8_t net_out[512];
const std::size_t net_count = serial_stream_3.transmit_buffer.read(net_out, sizeof(net_out));
if (net_count) net_serial.write(net_out, net_count);
```

Sau đó `nc localhost 8099` hoạt động như một cổng serial bình thường. Đây là điều kiện để
kiểm chứng tự động thay vì phải nhìn màn hình.

---

### 21. `G28` nâng bàn lên 5 mm

**Triệu chứng:** Sau `G28`, `M114` trả về `Z:5.00 Count Z:2000` dù không hề home Z.

**Nguyên nhân:** `Z_HOMING_HEIGHT` không được định nghĩa, nên
`Conditionals_post.h:3114-3118` lấy giá trị từ `Z_CLEARANCE_BETWEEN_PROBES` (bằng 5). Rồi
`G28.cpp:426-429` nâng Z lên trước khi chạy ngang.

**Vì sao nghiêm trọng với máy laser:** làm lệch tiêu cự, và tệ hơn là đẩy một trục không có
endstop vào giới hạn cơ khí.

**Xử lý:** `#define Z_HOMING_HEIGHT 0`.

**Bài học:** đây là lỗi build không bao giờ bắt được. Chỉ lộ ra khi chạy `G28` rồi **đọc kỹ
`M114`**.

---

### 22. Build báo SUCCESS nhưng binary không được link lại

**Triệu chứng:** Sau khi sửa file trong `.pio/libdeps`, build xong trong 8 giây và báo
SUCCESS, nhưng chạy vẫn crash y hệt. Mất một vòng debug vô ích.

**Cách phát hiện:** so mtime của binary với thời điểm build:

```sh
stat -f "%Sm %N" -t "%H:%M:%S" .pio/build/simulator_macos_release/MarlinSimulator
```

Binary cũ hơn lần build vừa rồi.

**Xử lý:** `pio run -e <env> -t clean` rồi build lại khi nghi ngờ. Với thư viện bị sửa bởi
script, đừng tin thời gian build ngắn.

---

### 23. Lệnh sau `cd` chạy sai thư mục

**Triệu chứng:** Một loạt lệnh grep báo "No such file or directory" cho những file chắc chắn
tồn tại.

**Nguyên nhân:** Thư mục làm việc của shell giữ nguyên giữa các lệnh. Một lệnh `cd .pio/build/...`
trước đó làm mọi lệnh sau chạy sai chỗ.

**Xử lý:** Dùng đường dẫn tuyệt đối, hoặc `cd` về gốc dự án ở đầu mỗi lệnh.

---

## Thống kê

| Nhóm nguyên nhân | Số issue |
|---|---|
| MarlinSimUI giả định máy in 3D | 4 (12, 17, 18, 19) |
| Môi trường macOS Apple Silicon | 4 (1, 2, 3, 4) |
| Thiếu sót của Marlin trên HAL simulator | 2 (9, 10) |
| Hiệu ứng dây chuyền của `EXTRUDERS 0` | 2 (11, và một phần 12) |
| Quy trình thêm G-code của Marlin | 3 (14, 15, 16) |
| Config không như kỳ vọng | 3 (8, 13, 21) |
| Công cụ và thao tác | 5 (5, 6, 7, 20, 22, 23) |

Điểm đáng chú ý: **6 trong 23 issue chỉ lộ ra khi chạy thật, không lộ khi build**, và 2 trong
số đó chỉ xảy ra ở bản release. Nếu chỉ dựa vào "build PASS" thì coi như chưa migrate xong.
