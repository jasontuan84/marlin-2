# Migrate Marlin 2 sang máy Laser Diode

Hồ sơ phân tích và tài liệu cho việc chuyển Marlin 2.1.2.8 thành firmware máy khắc/cắt laser
diode. Branch: `lab/marlin-laser`.

## Đọc theo thứ tự nào

| File | Nội dung | Đọc khi nào |
|---|---|---|
| [00-overview.md](00-overview.md) | Tổng quan, những gì Marlin đã có sẵn, những gì phải sửa, các quyết định thiết kế | Bắt đầu từ đây |
| [01-laser-power-control.md](01-laser-power-control.md) | Phân tích cách điều khiển module laser kèm power, chọn chân, tích hợp LightBurn | Khi đấu nối phần cứng hoặc cấu hình LightBurn |
| [02-removals.md](02-removals.md) | Những thành phần đã xoá khỏi firmware và cách kiểm chứng bằng `nm` | Khi muốn biết còn gì trong firmware |
| [03-simulator-verification.md](03-simulator-verification.md) | Cách chạy simulator, cách gửi G-code, kết quả kiểm chứng thực tế | Khi cần chạy thử hoặc kiểm chứng thay đổi |
| [04-migration-lessons.md](04-migration-lessons.md) | Kinh nghiệm rút ra, phương pháp làm việc, checklist cho lần migrate sau | Trước khi migrate một máy khác |
| [05-issue-log.md](05-issue-log.md) | 23 issue đã gặp, triệu chứng, nguyên nhân gốc, cách xử lý | Khi gặp lỗi lạ, tra ở đây trước |
| [06-bootscreen.md](06-bootscreen.md) | Bootscreen 128x64: giữ gì bỏ gì so với draft, bố cục, bộ sinh bitmap | Khi muốn sửa bootscreen |
| [07-status-screen.md](07-status-screen.md) | Main screen 128x64: đối chiếu từng thành phần của draft với những gì firmware thật sự có | Khi muốn sửa màn hình chính |
| [08-air-assist.md](08-air-assist.md) | Air assist: khảo sát chân trống trên SKR v1.4 Turbo, vì sao không kích relay bằng MOSFET, đấu nối | Khi đấu air assist hoặc cần một chân trống |
| [progress.md](progress.md) | Tiến độ, danh sách thay đổi theo file, việc đang chờ quyết định | Khi muốn biết đang ở đâu |

## Tóm tắt trạng thái

Build đã kiểm chứng:

| Env | Kết quả |
|---|---|
| `simulator_macos_release` | SUCCESS, chạy được, đã test G-code qua TCP 8099 |
| `LPC1769` (SKR v1.4 Turbo) | SUCCESS, RAM 23.3%, Flash 26.4% |

Lệnh hay dùng:

```sh
# Build simulator (macOS Apple Silicon, cần shim GCC)
PATH=~/.local/gccshim:$PATH pio run -e simulator_macos_release

# Chạy simulator (phải chạy ngoài sandbox)
pkill -f MarlinSimulator
./.pio/build/simulator_macos_release/MarlinSimulator

# Gửi G-code vào simulator
(printf 'M114\nG28\nM106 S128\n'; sleep 5) | nc localhost 8099

# Build cho board thật
pio run -e LPC1769

# Kiểm chứng thành phần nào thật sự nằm trong firmware
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c "GcodeSuite::M106"
```

## Ba điều quan trọng nhất rút ra

1. **Tắt config không đồng nghĩa với xoá khỏi firmware.** Chỉ `nm` trên binary đã link mới nói
   thật. Xem `02-removals.md` và issue 13.
2. **Build PASS không đồng nghĩa với chạy được.** 6 trong 23 issue chỉ lộ khi chạy, 2 trong số
   đó chỉ xảy ra ở bản release. Xem issue 17, 18, 21.
3. **Không đoán dialect G-code của phần mềm CAM.** LightBurn dùng `M106`, không dùng `M3/M4`,
   và điều đó suýt làm hỏng cả thiết kế sau khi đã xoá đường M106. Xem `01`, mục 6.
