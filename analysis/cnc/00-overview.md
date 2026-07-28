# Marlin 2 cho máy CNC: tổng quan

Branch: `lab/cnc`, tách từ `origin/main` tại `b211ea7`.
Base: Marlin 2.1.2.8. Target kiểm chứng đầu tiên: `simulator_macos_release`.

Nhánh này độc lập hoàn toàn với `lab/marlin-laser`, nhưng thừa hưởng kinh nghiệm và phần hạ
tầng simulator từ đó (xem `04-inherited-from-laser.md`).

## Yêu cầu

| Yêu cầu | Trạng thái |
|---|---|
| 3 trục X, Y, Z | Xong |
| Hỗ trợ cả CoreXY | Xong, đổi bằng một define |
| Bỏ cảm biến nhiệt độ, fan, tời nhựa | Xong, đã kiểm chứng bằng `nm` trên binary |
| Trục Z có homing | Xong, home lên đỉnh (Z_HOME_DIR 1) |
| Bỏ logic cân bàn in | Xong, `G29` không còn trong firmware |
| Spindle case 1: chỉ on/off | Xong, `CNC_SPINDLE_RELAY_ONLY` |
| Spindle case 2: có speed | Xong, `CNC_SPINDLE_WITH_VFD` |
| Spindle start khi phay, dừng khi xong hoặc bấm STOP | Xong, xem `01-spindle-control.md` |
| Bật/tắt spindle thủ công từ LCD | Có sẵn trong Marlin, đã bật |

## Quyết định thiết kế

| Vấn đề | Quyết định | Lý do |
|---|---|---|
| Hướng home trục Z | **Lên đỉnh** (`Z_HOME_DIR 1`, dùng `USE_ZMAX_PLUG`) | Home xuống đáy là đâm mũi dao vào bàn hoặc phôi. Mọi máy CNC nghiêm túc đều home Z lên |
| Gốc X/Y | Home về MIN, gốc ở góc trái trước | Quy ước phổ biến của CNC router |
| Kinematics | Cartesian mặc định, CoreXY để sẵn dạng comment | Đa số CNC router là Cartesian khung cứng |
| Đơn vị công suất spindle | `CUTTER_POWER_UNIT RPM` | `M3 S12000` nghĩa là 12000 vòng/phút, đúng thứ mọi post-processor CAM sinh ra |
| Chọn kiểu spindle | Một define duy nhất trong `Configuration.h` | Đổi giữa relay và biến tần không phải sửa chỗ nào khác |
| Board | Để nguyên `BOARD_RAMPS_14_EFB` | Bạn chưa chốt board. Build simulator tự ép `BOARD_SIMULATED` nên không ảnh hưởng |

## Thông số máy mặc định

Đây là giá trị khởi điểm hợp lý cho CNC router khung nhôm, cần chỉnh theo máy thật:

| Tham số | Giá trị | Ghi chú |
|---|---|---|
| `DEFAULT_AXIS_STEPS_PER_UNIT` | `{ 800, 800, 800 }` | Vít me bi 1204 (4mm/vòng), motor 200 bước, vi bước 1/16 |
| `DEFAULT_MAX_FEEDRATE` | `{ 50, 50, 20 }` mm/s | 3000 mm/ph cho X/Y, 1200 mm/ph cho Z |
| `DEFAULT_MAX_ACCELERATION` | `{ 500, 500, 200 }` mm/s² | Thấp hơn máy in nhiều: gantry mang cả spindle, mất bước là hỏng phôi |
| `DEFAULT_ACCELERATION` | 500 | Khi cắt |
| `DEFAULT_TRAVEL_ACCELERATION` | 800 | Khi chạy không |
| Vùng làm việc | 300 x 200 x 80 mm | `X_BED_SIZE`, `Y_BED_SIZE`, `Z_MAX_POS` |

## Tính năng CNC đã bật thêm

| Option | Tác dụng |
|---|---|
| `SPINDLE_FEATURE` | M3/M4/M5, menu Spindle trên LCD |
| `CNC_COORDINATE_SYSTEMS` | G54 tới G59, hệ toạ độ phôi. Gần như bắt buộc với CNC |
| `CNC_WORKSPACE_PLANES` | G17/G18/G19, chọn mặt phẳng cho cung tròn |
| `EMERGENCY_PARSER` | M112 dừng khẩn cấp được xử lý ngay cả khi hàng đợi đầy |
| `ARC_SUPPORT` | G2/G3. Vốn đã bật sẵn trong Marlin, CNC thì bắt buộc phải có |
| `SDSUPPORT` | Chạy file G-code từ thẻ SD |
| ST7920 128x64 LCD | Điều khiển tay, bật/tắt spindle thủ công |

## Chưa bật, cân nhắc sau

| Option | Vì sao chưa bật |
|---|---|
| `COOLANT_CONTROL` (M7/M8/M9) | Cần chân cho bơm tưới nguội. Bật khi bạn xác định phần cứng |
| `G38_PROBE_TARGET` | Dò cạnh phôi và đo chiều dài dao. Rất hữu ích nhưng cần đầu dò và một chân input |
| `SPINDLE_CHANGE_DIR` | M4 quay ngược. Chỉ có ý nghĩa nếu biến tần có ngõ REV và bạn thật sự cần |
| `POWER_LOSS_RECOVERY` | Với CNC, khôi phục sau mất điện phức tạp hơn máy in nhiều, dễ gãy dao |

## Tài liệu trong thư mục này

| File | Nội dung |
|---|---|
| `00-overview.md` | File này |
| `01-spindle-control.md` | Thiết kế điều khiển spindle cho hai trường hợp, đấu nối, an toàn |
| `02-removals.md` | Đã xoá gì khỏi firmware và bằng chứng |
| `03-verification.md` | Kết quả chạy thật trên simulator |
| `04-inherited-from-laser.md` | Những gì mang sang từ lần migrate laser và tiết kiệm được bao nhiêu |
| `progress.md` | Tiến độ và việc còn lại |
