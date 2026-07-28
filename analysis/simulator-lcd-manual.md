# Điều khiển LCD trên simulator (MarlinSimUI)

Áp dụng cho mọi build simulator trong repo này. Mọi mapping dưới đây đọc từ code
`MarlinSimUI/src/MarlinSimulator/hardware/ST7920Device.cpp:351-366`, không phải phỏng đoán.

## 1. Chạy simulator

```sh
PATH=~/.local/gccshim:$PATH pio run -e simulator_macos_release
pkill -f MarlinSimulator                 # dọn tiến trình cũ, xem mục 6
./.pio/build/simulator_macos_release/MarlinSimulator
```

Phải chạy trong terminal thật, không chạy trong sandbox.

## 2. Tìm màn hình LCD ở đâu

LCD không phải cửa sổ riêng. Nó là một **component** của máy ảo:

1. Menu **View > Panel > Components** (nếu cửa sổ Components đang ẩn)
2. Trong đó tìm node **`ST7920Device Display`**

Hai tuỳ chọn ngay trên panel, nên bật cả hai:

| Tuỳ chọn | Tác dụng |
|---|---|
| **Popout** | Tách LCD thành cửa sổ riêng, phóng to thoải mái. Dễ bấm hơn nhiều |
| **Integer Scaling** | Phóng theo hệ số nguyên nên pixel sắc nét, không bị nhoè |

## 3. Điều khiển bằng chuột

Đưa con trỏ **lên đúng vùng ảnh LCD** rồi:

| Hành động | Tương đương phần cứng |
|---|---|
| Lăn chuột lên / xuống | Xoay encoder ngược / theo chiều kim đồng hồ |
| Click chuột trái | Nhấn nút encoder (chọn) |

Từ status screen, click một lần là vào menu chính.

## 4. Điều khiển bằng bàn phím

| Phím | Tương đương phần cứng |
|---|---|
| `↑` / `↓` | Xoay encoder |
| `→` hoặc `Space` hoặc `Enter` | Nút encoder (chọn) |
| `←` | Nút BACK (`BTN_BACK`, pin 70 trên board simulator) |
| `K` | **Nút KILL, dừng khẩn cấp** |

Phím `K` đưa máy vào trạng thái killed, phải khởi động lại simulator mới dùng tiếp được. Dùng
nó khi muốn thử đúng đường dừng khẩn cấp (nó gọi `cutter.kill()`, tức tắt spindle hoặc laser),
đừng bấm nhầm.

## 5. Hai điều kiện dễ làm mất công

Đây là lý do phổ biến nhất khiến "bấm mà không thấy gì":

| Cách điều khiển | Điều kiện |
|---|---|
| Bàn phím | Cửa sổ chứa LCD phải đang **focus** (`ImGui::IsWindowFocused()`). Click vào ảnh LCD một lần trước |
| Chuột | Con trỏ phải đang **ở trên vùng ảnh LCD** (`ImGui::IsItemHovered()`), không chỉ ở trong cửa sổ |

## 6. Sự cố thường gặp

| Triệu chứng | Nguyên nhân và cách xử lý |
|---|---|
| Chạy xong thoát ngay, exit 0, không log | Đang chạy trong sandbox nên không truy cập được WindowServer. Chạy ở terminal thật |
| `SDLNet_TCP_Open: Couldn't bind to local port` | Tiến trình cũ còn giữ port 8099. Đóng cửa sổ **không** chắc kill được tiến trình. Luôn `pkill -f MarlinSimulator` trước |
| Không thấy LCD đâu | Chưa bật controller nào trong `Configuration.h`, hoặc chưa mở cửa sổ Components |
| Không thấy bootscreen | Nó chỉ hiện 3 giây (`BOOTSCREEN_TIMEOUT` ở `Configuration_adv.h`). Khởi động lại simulator để xem lại |
| Bấm phím không tác dụng | Xem mục 5, cửa sổ chưa focus |

## 7. Gửi G-code song song với bấm LCD

Cổng TCP 8099 là serial hai chiều (nhờ patch trong `sim_no_printer_libpatch.py`), dùng được
cùng lúc với việc bấm menu:

```sh
(printf 'M114\n'; sleep 3) | nc localhost 8099
```

Cần `SERIAL_PORT_2 3` trong `Configuration.h` cho build simulator, vì MarlinSimUI nối socket
8099 vào serial stream 3. Cả hai nhánh máy trong repo đều đã bật sẵn.

## 8. Cây menu của build CNC

Danh sách này lấy từ symbol có thật trong binary, không phải từ tài liệu Marlin chung:

```
Status screen
└── (click) Main menu
    ├── Motion
    │   ├── Auto Home            (G28, chỉ X/Y/Z theo cấu hình máy)
    │   ├── Move Axis
    │   │   ├── Move X / Move Y / Move Z
    │   │   └── bước di chuyển: 10mm / 1mm / 0.1mm
    │   └── Disable Steppers
    ├── Spindle Control          <- có khi bật SPINDLE_FEATURE
    │   ├── Spindle Pwr          đặt RPM, chỉ có ở case biến tần (SPINDLE_LASER_USE_PWM)
    │   └── Toggle Spindle       bật tắt tay
    ├── Print from Media         khi có thẻ SD ảo
    ├── Configuration
    └── Advanced Settings
        ├── Steps/mm
        ├── Velocity
        └── Acceleration
```

Không có menu Temperature, Preheat, Filament hay Bed Leveling, vì những phần đó đã bị loại
khỏi firmware. Xem `analysis/cnc/02-removals.md`.

### Thử nhanh spindle từ LCD

1. Click vào LCD để vào Main menu
2. Lăn tới **Spindle Control**, click
3. Vào **Spindle Pwr**, xoay để đặt ví dụ 12000, click để xác nhận
4. Chọn **Toggle Spindle**
5. Quay ra status screen: ô RPM góc trên phải sẽ **đảo màu** khi spindle đang quay

Lưu ý có độ trễ khoảng 5 giây khi bật tắt, đó là `SPINDLE_LASER_POWERUP_DELAY` đang chờ
spindle lên tốc, không phải simulator bị treo.
