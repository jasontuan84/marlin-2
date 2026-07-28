# Tiến độ

Cập nhật: 2026-07-28. Branch `lab/cnc`, tách từ `origin/main` tại `b211ea7`.

## Đã xong

### 1. Hạ tầng simulator (cherry-pick từ nhánh laser)

Commit `cea368b` mang sang nguyên vẹn, script đổi tên thành `sim_no_printer_libpatch.py`.
Chi tiết ở `04-inherited-from-laser.md`.

### 2. Config máy CNC

`Marlin/Configuration.h`

| Thay đổi | Giá trị |
|---|---|
| `CNC_SPINDLE_WITH_VFD` / `CNC_SPINDLE_RELAY_ONLY` | Define mới, chọn kiểu spindle bằng một dòng |
| `EXTRUDERS` | 0 |
| `E0_DRIVER_TYPE` | tắt |
| `TEMP_SENSOR_0`, `TEMP_SENSOR_BED` | 0 |
| `PIDTEMP`, `PREVENT_COLD_EXTRUSION`, `PREVENT_LENGTHY_EXTRUDE`, `THERMAL_PROTECTION_HOTENDS`, `THERMAL_PROTECTION_BED` | tắt |
| `FAN0_PIN` tới `FAN7_PIN` | -1 |
| `USE_ZMIN_PLUG` | tắt |
| `USE_ZMAX_PLUG` | bật |
| `Z_HOME_DIR` | 1 (home lên đỉnh) |
| `X_BED_SIZE`, `Y_BED_SIZE`, `Z_MAX_POS` | 300, 200, 80 |
| `DEFAULT_AXIS_STEPS_PER_UNIT` | `{ 800, 800, 800 }` |
| `DEFAULT_MAX_FEEDRATE` | `{ 50, 50, 20 }` |
| `DEFAULT_MAX_ACCELERATION` | `{ 500, 500, 200 }` |
| `DEFAULT_ACCELERATION` / `DEFAULT_TRAVEL_ACCELERATION` | 500 / 800 |
| `SDSUPPORT` | bật |
| `REPRAP_DISCOUNT_FULL_GRAPHIC_SMART_CONTROLLER` | bật |
| `SPINDLE_LASER_ENA_PIN` / `PWM_PIN` | 4 / 6, chỉ cho build simulator |
| `SERIAL_PORT_2` | 3, chỉ cho build simulator |

`Marlin/Configuration_adv.h`

| Thay đổi | Giá trị |
|---|---|
| `SPINDLE_FEATURE` | bật |
| `CUTTER_POWER_UNIT` | `RPM` |
| `SPINDLE_LASER_USE_PWM` | chỉ định nghĩa khi `CNC_SPINDLE_WITH_VFD` |
| `SPINDLE_LASER_ACTIVE_STATE` | `LOW` |
| `SPEED_POWER_MIN` / `MAX` / `STARTUP` | 6000 / 24000 / 12000 RPM |
| `SPINDLE_LASER_FREQUENCY` | 2500 Hz, không định nghĩa khi build simulator |
| `EMERGENCY_PARSER` | bật (M112) |
| `CNC_COORDINATE_SYSTEMS` | bật (G54-G59) |
| `CNC_WORKSPACE_PLANES` | bật (G17/G18/G19) |
| `AXIS_RELATIVE_MODES` | `{ false, false, false }` |
| `MANUAL_FEEDRATE` | `{ 30*60, 30*60, 10*60 }` |

### 3. Sửa code: đúng một file

`Marlin/src/gcode/sd/M1001.cpp`: thêm `cutter.disable()` khi file SD chạy xong.

Marlin gốc tắt cutter ở đường abort và đường kill nhưng **không** tắt khi job kết thúc bình
thường. Với laser thì `LASER_SAFETY_TIMEOUT_MS` che được, còn spindle không có timeout tương
đương nên sẽ quay mãi nếu post-processor quên `M5`. Chi tiết ở `01-spindle-control.md`.

Ngoài file này, **không phải sửa code nào khác**. Menu LCD, M3/M4/M5, G54, G17, G2/G3 đều có
sẵn trong Marlin.

### 4. Bootscreen riêng cho máy CNC

Nguồn ý tưởng: `bootscreen-draft-idea.png`. Kết quả: `bootscreen-128x64-preview.png`.

| File | Vai trò |
|---|---|
| `analysis/cnc/tools/make_bootscreen.py` | Bộ sinh. Sửa ở đây rồi chạy lại, **đừng sửa tay file .h** |
| `Marlin/_Bootscreen.h` | Sinh ra tự động, mảng `custom_start_bmp` 1024 byte |
| `Marlin/Configuration.h` | Bật `SHOW_CUSTOM_BOOTSCREEN` |

Chạy lại khi cần đổi:

```sh
python3 analysis/cnc/tools/make_bootscreen.py
```

**Vì sao tự viết bộ sinh thay vì dùng công cụ có sẵn:** máy không có PIL, và quan trọng hơn là
render font TrueType ở cỡ 7 px rồi threshold cho ra chữ nhoè trên panel 128x64. Script định
nghĩa sẵn font pixel 5x7, vẽ icon spindle dạng pixel art, và kèm một bộ ghi PNG tối giản bằng
`zlib` để xem lại kết quả trước khi nạp.

**Đã cắt gì so với draft:** draft có khoảng 1.6 triệu pixel, màn hình chỉ có 8192 pixel đơn sắc.

| Bỏ | Lý do |
|---|---|
| "3D Printer Firmware" | Sai với máy CNC, và draft đã có "for CNC Machine" |
| "Precision. Control. Performance." | 32 ký tự cần 191 px, màn hình có 128 px |
| Ba icon badge (bánh răng, tâm ngắm, khiên) | Ở cỡ 5x7 px chúng thành đốm không nhận ra được |
| Hai vạch ngang ở đáy | Bỏ theo phản hồi: ở cỡ này chúng chỉ làm rối và ép chữ xuống mép |
| "Website:" thành "Web:" | "Website: tuanquynh.com" là 131 px, vượt 3 px |

Giữ lại: logo Marlin² trong khung bo góc, hai spindle hai bên kèm rail và tia phoi,
dòng "for CNC Machine", badge "CNC Ready", và khối Author/Web hai dòng như draft.

Chi phí: 1024 byte flash. Không đáng kể trên LPC/STM32, đáng cân nhắc trên AVR.
Bootscreen hiện 3 giây, đổi bằng `BOOTSCREEN_TIMEOUT` (`Configuration_adv.h:1441`).

### 5. Kiểm chứng

Xem `03-verification.md`. Build PASS ngay lần đầu, cả hai case spindle đều chạy, homing 3 trục
đúng, Z về đỉnh.

## Đang chờ quyết định

- **Board thật** (đang để `BOARD_RAMPS_14_EFB`). Chân ENA và PWM sẽ đổi theo board.
- **Model biến tần**, để chốt dải tần số và kiểu ngõ vào analog.
- **Có cần M4 quay ngược** không (`SPINDLE_CHANGE_DIR` + chân REV).
- **Có bơm tưới nguội** không (`COOLANT_CONTROL`, M7/M8/M9).
- **Có đầu dò phôi** không (`G38_PROBE_TARGET`, rất tiện để đo chiều dài dao và dò cạnh).
- **`M105` và lớp `Temperature`**: giữ như hiện tại hay bóc hẳn. Đề xuất giữ, xem `02-removals.md`.

## Chưa làm

- Nhìn bằng mắt trên LCD: menu Spindle Control, mục RPM, mục Toggle.
- Chạy một file G-code phay thật từ thẻ SD ảo.
- Build cho board thật.
- Cân nhắc thêm `CNC_DRILLING_CYCLE` (G81) nếu cần khoan lỗ theo chu trình.
