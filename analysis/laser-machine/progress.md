# Tiến độ

Cập nhật: 2026-07-27

## Đã xong

### 1. Config nền cho máy laser (build simulator PASS)

`Marlin/Configuration.h`

| Thay đổi | Giá trị | Ghi chú |
|---|---|---|
| `EXTRUDERS` | 0 | Bỏ hẳn điều khiển tời nhựa |
| `E0_DRIVER_TYPE` | tắt | Socket E0 nay dùng cho motor Y2 |
| `Y2_DRIVER_TYPE` | A4988 | Dual Y. Pin lấy tự động từ socket E0 qua `pins_postprocess.h:959-970` |
| `TEMP_SENSOR_0` | 0 | Không còn đầu nung |
| `TEMP_SENSOR_BED` | 0 | Bỏ bàn nhiệt |
| `PIDTEMP` | tắt | |
| `PREVENT_COLD_EXTRUSION`, `PREVENT_LENGTHY_EXTRUDE` | tắt | Vô nghĩa khi không có extruder |
| `THERMAL_PROTECTION_HOTENDS`, `_BED` | tắt | |
| `X_BED_SIZE`, `Y_BED_SIZE` | 400 x 400 | Vùng làm việc laser |
| `Z_MAX_POS` | 100 | Hành trình nâng hạ bàn |
| `DEFAULT_AXIS_STEPS_PER_UNIT` | `{ 80, 80, 400 }` | 3 phần tử, không còn E |
| `DEFAULT_MAX_FEEDRATE` | `{ 400, 400, 8 }` | X/Y nhanh, bàn chậm |
| `DEFAULT_MAX_ACCELERATION` | `{ 3000, 3000, 100 }` | |
| `SDSUPPORT` | bật | Đọc file G-code laser từ thẻ SD |
| `SPINDLE_LASER_ENA_PIN` | 10 | MOSFET đầu nung cũ, đóng cắt nguồn module |
| `SPINDLE_LASER_PWM_PIN` | 6 | Servo header, PWM 5V cho ngõ TTL |
| `FAN0_PIN` | -1 | Bỏ fan, kéo theo mất icon fan và menu fan trên LCD |

`Marlin/Configuration_adv.h`

| Thay đổi | Giá trị |
|---|---|
| `LASER_FEATURE` | bật |
| `SPINDLE_LASER_ACTIVE_STATE` | HIGH (MOSFET active HIGH) |
| `SPINDLE_LASER_FREQUENCY` | chỉ định nghĩa khi không phải build simulator |
| `LASER_TEST_PULSE_MIN` / `MAX` / `DEFAULT` | 10 / 2000 / 2000 ms |
| `LASER_POWER_SYNC`, `LASER_POWER_TRAP` | bật |
| `AXIS_RELATIVE_MODES` | `{ false, false, false }` |
| `MANUAL_FEEDRATE` | `{ 50*60, 50*60, 4*60 }` |

### 2. Sửa code để build được

| File | Sửa gì | Vì sao |
|---|---|---|
| `Marlin/src/feature/spindle_laser_types.h` | `CUTTER_MENU_PULSE_TYPE` từ `uint16_3` sang `uint16_4` | Menu 3 chữ số không hiển thị nổi 2000 ms. `uint16_4` có scale 0.1 nên mỗi nấc encoder đi 10 ms |
| `Marlin/src/feature/spindle_laser.cpp` | `testPulse` khởi tạo từ `LASER_TEST_PULSE_DEFAULT` | Để mặc định Test Pulse là 2000 ms đúng yêu cầu |
| `Marlin/src/HAL/NATIVE_SIM/fastio.h` | thêm `NO_COMPILE_TIME_PWM` | HAL simulator không có macro `PWM_PIN()`, làm `_TEST_PWM` trong `SanityCheck.h:2422` lỗi cú pháp |
| `buildroot/share/PlatformIO/scripts/sim_laser_libpatch.py` (mới) | Patch enum `AxisIndex` của MarlinSimUI | Xem mục lỗi upstream bên dưới |
| `ini/native.ini` | Gọi script patch trong `[simulator_common]` | |

### Lỗi upstream của MarlinSimUI cần biết

MarlinSimUI mặc định máy luôn có ít nhất một extruder. Enum `AxisIndex` chỉ khai báo `E0`
khi `EXTRUDERS > 0`, nhưng `kinematic_update()` lại tham chiếu `AxisIndex::E0` không điều
kiện, bên trong vòng lặp `for (i = 0; i < EXTRUDERS; ++i)` vốn không bao giờ chạy khi
`EXTRUDERS` là 0:

```
KinematicSystem.cpp:205:84: error: 'E0' is not a member of 'AxisIndex'
KinematicSystem.cpp:372:84: error: 'E0' is not a member of 'AxisIndex'
```

Đây là lỗi biên dịch, không phải lỗi chạy. Vì thư viện được tải về dạng zip vào `.pio`
(không nằm trong git), tôi xử lý bằng một pre-script idempotent làm `E0` thành vô điều kiện.
`E0` là phần tử cuối trước `COUNT` nên không có giá trị enum nào bị dịch chỗ.

### Kết quả build

```
pio run -e simulator_macos_release  ->  SUCCESS (79s)
```

### 3. Homing chỉ còn X/Y

| File | Sửa gì |
|---|---|
| `Marlin/Configuration.h` | Thêm option `NO_HOMING_Z_AXIS` |
| `Marlin/src/gcode/calibrate/G28.cpp` | `doZ` nhân thêm `DISABLED(NO_HOMING_Z_AXIS)`, nên `G28` chỉ home X/Y và `G28 Z` không làm gì |
| `Marlin/src/gcode/calibrate/G28.cpp` | Sau khi home, gọi `set_axis_homed(Z_AXIS)` và `set_axis_trusted(Z_AXIS)` để `all_axes_homed()` thoả và LCD không đòi home Z |

`USE_ZMIN_PLUG` phải giữ bật để qua sanity check `SanityCheck.h:2295`, dù không có công tắc nào
gắn vào chân Z MIN.

### 4. Đổi nhãn trục Z thành Bed trên LCD

| File | Sửa gì |
|---|---|
| `Marlin/Configuration.h` | Thêm option `Z_AXIS_IS_BED` |
| `Marlin/src/lcd/language/language_en.h` | Thêm `MSG_MOVE_BED` = "Move Bed" và `MSG_BED_AXIS` = "Bed" |
| `Marlin/src/lcd/menu/menu_motion.cpp` | Menu Move dùng "Move Bed" cho Z ở cả submenu, tiêu đề STATIC_ITEM và màn hình edit |
| `Marlin/src/lcd/dogm/status_screen_DOGM.cpp` | Vẽ ký tự 'B' thay cho 'Z' ở dòng toạ độ. Chỗ này chỉ vừa 1 ký tự nên không để được cả chữ "Bed" |

G-code vẫn dùng 'Z' để mọi file CAM laser giữ nguyên tính tương thích.

### 5. Xoá thành phần không thuộc máy laser

Xem `02-removals.md`. Đã xoá sạch khỏi binary: extruder, đầu nung, bàn nhiệt, menu
temperature, menu filament, menu probe offset, menu TMC, và **toàn bộ fan** (kể cả M106/M107
và icon fan).

### 6. Điều khiển laser: chốt phương án B, board SKR, LightBurn

Xem `01-laser-power-control.md`. Tóm tắt thay đổi:

| File | Sửa gì |
|---|---|
| `Marlin/Configuration.h` | `MOTHERBOARD` mặc định là `BOARD_BTT_SKR_V1_4_TURBO`. Chân laser tách theo board: simulator dùng D10/D6, SKR dùng `P2_07`/`P2_00` |
| `Marlin/Configuration_adv.h` | Thêm option `M106_AS_LASER_POWER` |
| `Marlin/src/gcode/control/M106_M107_laser.cpp` (mới) | M106/M107 điều khiển laser thay vì fan, tự vào inline mode |
| `Marlin/src/gcode/gcode.h`, `gcode.cpp` | Cho phép dispatch M106/M107 khi không có fan nhưng có option trên |
| `ini/features.ini` | Đăng ký file mới theo option |

Lý do: LightBurn device Marlin phát `M106 S0-255`, không phát M3/M4/M5.

### 7. Chạy thật trên simulator

Xem `03-simulator-verification.md`. Đã phải vá thêm 4 lỗi của MarlinSimUI (2 lỗi biên dịch,
2 lỗi segfault khi máy không có extruder/fan/hotend) và sửa một lỗi cấu hình phát hiện qua
chạy thật: `G28` nâng bàn 5 mm do `Z_HOMING_HEIGHT` rơi về `Z_CLEARANCE_BETWEEN_PROBES`.

Kết quả build:

| Env | Kết quả |
|---|---|
| `simulator_macos_release` | SUCCESS, chạy được, đã test G-code qua TCP 8099 |
| `LPC1769` (SKR v1.4 Turbo) | SUCCESS, RAM 23.3%, Flash 26.4% |

### 8. Bootscreen riêng cho máy laser

Nguồn ý tưởng: `bootscreen-draft-idea.png`. Kết quả: `bootscreen-128x64-preview.png`.
Chi tiết và lý do cắt gọt ở `06-bootscreen.md`.

| File | Vai trò |
|---|---|
| `analysis/laser-machine/tools/make_bootscreen.py` | Bộ sinh. Sửa ở đây rồi chạy lại, **đừng sửa tay file `.h`** |
| `Marlin/_Bootscreen.h` | Sinh tự động, mảng `custom_start_bmp` 1024 byte |
| `Marlin/Configuration.h:82` | Bật `SHOW_CUSTOM_BOOTSCREEN` |

Giữ lại từ draft: logo `Marlin²` trong khung bo góc, đầu laser kèm tia và điểm cháy bên trái,
tam giác cảnh báo laser bên phải, dòng `Laser Diode Machine`, badge `Laser Ready`, và khối
Author/Web hai dòng.

Bỏ: kính bảo hộ (lề phải chỉ đủ một icon), hai dòng khẩu hiệu `Precision Engraving` /
`Powerful Performance` (tốn 18 px chiều cao, bằng cả khối logo), và thanh 3 ô ở đáy vì
`Safety. Precision. Control.` một mình đã là 161 px trên màn 128 px.

Kiểm chứng: build `simulator_macos_release` SUCCESS 77 giây, `custom_start_bmp` có trong binary
đã link cùng `MarlinUI::draw_custom_bootscreen()`.

```sh
python3 analysis/laser-machine/tools/make_bootscreen.py
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c custom_start_bmp   # -> 1
```

### 9. Main screen riêng cho máy laser

Nguồn ý tưởng: `screen-main-draft-idea.png`. Chi tiết đối chiếu từng thành phần ở
`07-status-screen.md`.

| File | Việc |
|---|---|
| `Marlin/src/lcd/dogm/status_screen_laser_DOGM.cpp` | Bản laser, guard bằng `LASER_STATUS_SCREEN` |
| `Marlin/src/lcd/dogm/status_screen_DOGM.cpp` | Bọc **chỉ** `draw_status_screen()` trong `#if DISABLED(LASER_STATUS_SCREEN)`, đúng 2 dòng |
| `ini/features.ini` | Đăng ký file mới theo option |
| `Configuration_adv.h` | Thêm `LASER_STATUS_SCREEN`, bật `SHOW_REMAINING_TIME` |

Bố cục: trạng thái máy + thời gian còn lại + công suất ở header, X/Y một cột và B/F một cột,
rồi hai bar `PWR` và `JOB` xếp thẳng nhau, cuối cùng là dòng status.

Bỏ khỏi draft vì firmware không có: `TEMP` (không còn cảm biến nào), `FAN` (fan đã xoá, và
`M106` trên nhánh này là công suất laser), `POWER 24.0W` (không biết công suất quang),
`SIZE` (không biết bounding box), `Air: ON` (`AIR_ASSIST` đang tắt), và hàng nút
`JOG/POWER/START/PAUSE/STOP` (panel không có cảm ứng).

Sửa hai chỗ draft sai với máy này: `12.0K` là đơn vị RPM, nhưng `CUTTER_POWER_UNIT PWM255`
nên công suất là 0..255; và trục thứ ba là bàn nâng hạ nên nhãn là `B` chứ không phải `Z`.

Thêm hai thứ draft chưa nghĩ tới: `cutter.cutter_mode` (`STD`/`CONT`/`DYN`, cho biết công suất
đang đi trực tiếp hay theo planner block) và `?` nhấp nháy cho trục chưa home.

Kiểm chứng: build `simulator_macos_release` SUCCESS, đúng **một** định nghĩa
`MarlinUI::draw_status_screen` trong binary đã link và các biến static của nó là của bản laser.

```sh
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c "T MarlinUI::draw_status_screen"   # -> 1
```

### 10. Air Assist

Chi tiết khảo sát chân và đấu nối ở `08-air-assist.md`.

Marlin đã có sẵn `M8`/`M9`, API `air_assist_*`, mục menu "Air Assist Toggle", và cả dòng đăng ký
trong `features.ini`. Phần phải tự làm chỉ là chọn chân và thêm chỉ báo lên màn hình chính.

| Thay đổi | Giá trị |
|---|---|
| `AIR_ASSIST` | bật (`Configuration_adv.h`) |
| `AIR_ASSIST_ACTIVE` | `LOW`, đúng với module relay opto phổ thông |
| `AIR_ASSIST_PIN` | `P1_00` (PWR-DET) cho board thật, `11` cho simulator |
| Chỉ báo `AIR` trên main screen | Đảo màu khi bật, cuối dòng 2 của khối position |

**Bẫy đã gặp:** upstream ghi `//#define AIR_ASSIST_PIN 44 // Override the default Air Assist pin`
nhưng **cây nguồn này không có giá trị mặc định nào**, và cũng không có `#error` trong
`SanityCheck.h`. Bật `AIR_ASSIST` mà không tự định nghĩa chân thì lỗi "undeclared identifier"
ở tận trong `spindle_laser.cpp`.

**Vì sao `P1_00` chứ không phải một chân FAN:** ngõ FAN/HEATER là MOSFET đóng cắt phía âm, nên
ngõ ra không phải mức logic tham chiếu GND và không kích được ngõ IN của module relay. Đúng cái
bẫy đã gặp với đường ENA của laser. Nếu bơm khí là DC 12/24V thì ngược lại: nối thẳng vào
`P2_03` (FAN0) và bỏ relay.

Kiểm chứng: build SUCCESS, `GcodeSuite::M8`, `M9` và cả ba hàm `SpindleLaser::air_assist_*` đều
có trong binary đã link.

## Đang chờ quyết định

- **`M105`**: giữ lại làm bắt tay host hay bỏ hẳn. Xem `02-removals.md`. Đề xuất giữ.
- **Lớp `Temperature`**: giữ dạng vỏ rỗng hay bóc khỏi core Marlin. Đề xuất giữ.
- **Biến thể SKR chính xác** và **loại driver** (A4988 hay TMC2209 UART).
- **Module laser chấp nhận TTL 3.3V hay bắt buộc 5V** (LPC xuất 3.3V).

## Chưa làm

- Nhìn bằng mắt trên LCD: menu Laser, Test Pulse 2000 ms
- Đọc file G-code laser từ SD ảo trong simulator, để thấy bar `JOB` và remaining time chạy thật
- Danh sách đề xuất đầy đủ những thứ cần thêm cho máy laser
