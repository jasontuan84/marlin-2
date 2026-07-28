# Main screen cho máy laser (128x64)

Nguồn ý tưởng: `screen-main-draft-idea.png`.
Cài đặt: `Marlin/src/lcd/dogm/status_screen_laser_DOGM.cpp`, bật bằng `LASER_STATUS_SCREEN`.

## Ràng buộc quyết định mọi thứ

Draft là một mockup màn màu khổ lớn. Đích đến là ST7920 **128x64 đơn sắc**.

Nhưng ràng buộc chặt hơn cả kích thước là **nhịp dòng của Marlin**. Dòng status luôn neo ở
`STATUS_BASELINE` = 62, font status cao 9 px (ascent 7, descent 2). Nên trong khoảng y0..y53
chỉ vừa **đúng 6 dòng chữ**, baseline tại 7, 16, 25, 34, 43, 52. Mọi quyết định dưới đây là để
nhồi draft vào 6 dòng đó.

Chiều rộng: font 6 px/ký tự, tức **21 ký tự** một dòng.

## Đối chiếu từng thành phần của draft

| Thành phần trong draft | Marlin có sẵn? | Quyết định |
|---|---|---|
| `LASER` góc trên trái | Nhãn cố định | **Bỏ.** Chữ không đổi thì không mang thông tin. Chỗ đó dành cho trạng thái máy |
| Icon khiên + `READY` giữa trên | Không có state machine kiểu GRBL, nhưng suy ra được | **Giữ phần chữ, bỏ icon.** Tự suy: `HOLD` khi job tạm dừng, `RUN` khi đang chạy, `JOG` khi planner còn lệnh, còn lại `IDLE`. Không cần bật option nào |
| `12.0K` góc trên phải | **Sai đơn vị cho laser.** `CUTTER_POWER_UNIT PWM255` nên công suất là 0..255, không phải vòng/phút | **Giữ vị trí, sửa đơn vị** thành `cutter.unitPower` 0..255. Chính draft cũng tự xác nhận điều này ở ô `PWM 255/255` |
| Icon tia + `DIODE LASER` | Nhãn cố định | **Bỏ.** Bootscreen đã nói máy này là gì rồi |
| `POWER 24.0W` | Firmware không biết công suất quang | **Bỏ.** Hiện số watt là bịa ra một con số |
| `TEMP 32°C` | `TEMP_SENSOR_0 0`, `TEMP_SENSOR_BED 0`, không còn cảm biến nào | **Bỏ.** Không có gì để đọc |
| `FAN 100%` | Fan đã xoá, và `M106` trên nhánh này được định tuyến sang công suất laser (`M106_AS_LASER_POWER`) | **Bỏ.** Hiện mục FAN trên máy không có fan, nơi `M106` nghĩa là công suất laser, là gây hiểu sai chứ không phải thiếu thông tin |
| Khối `POSITION (mm)` 3 dòng X/Y/Z | `current_position.asLogical()` | **Giữ**, nhưng xếp lại thành 2 dòng 2 cột thay vì 3 dòng chữ lớn. Xem "Đánh đổi" bên dưới |
| Nhãn `(mm)` | Luôn là mm (không bật `INCH_MODE_SUPPORT`) | **Bỏ.** Một thông tin không bao giờ đổi |
| 3 số thập phân (`10.000`) | `ftostr52sp` cho 2 số thập phân | **2 số thập phân.** 3 số thì mỗi giá trị 8 ký tự, hai cột không còn chỗ cho nhãn trục |
| Trục thứ ba tên `Z` | Trên nhánh này Z là bàn nâng hạ, đã đổi nhãn thành `B` (`Z_AXIS_IS_BED`) | **Đổi thành `B`** cho khớp với menu Move và màn hình gốc |
| Ô `LASER POWER` kèm bar | `cutter.unitPower` | **Giữ.** Đây là thứ đặc trưng nhất của draft và của máy laser. Bar là thứ duy nhất đọc được từ xa |
| `PWM 255/255` | `cutter.power` là OCR thực áp | **Gộp vào con số ở header.** Hiện hai lần cùng một đại lượng là lãng phí một dòng |
| Ô `JOB PROGRESS` kèm bar + `70%` | `get_progress_percent()`, có nhờ `SDSUPPORT` | **Giữ**, và chỉ vẽ khi đang có job |
| `00:12:34 / 00:17:45` | Elapsed có sẵn. **Remaining thì không**: `get_remaining_time()` bị chặn bởi `ANY(SHOW_REMAINING_TIME, SET_PROGRESS_MANUALLY)`, cả hai đều đang tắt | **Giữ một số, là remaining**, và **bật `SHOW_REMAINING_TIME`** để có nó. Với một job khắc dài, "còn bao lâu" hữu ích hơn "đã chạy bao lâu" |
| `FILE: eagle_01.nc` | `card.longest_filename()` | **Bỏ dòng riêng.** Marlin đã đưa tên file vào dòng status khi job bắt đầu, nên đây là trùng lặp |
| `SIZE: 150.0 x 130.0 mm` | Firmware không biết bounding box của job | **Bỏ.** Không tính được |
| Hàng nút `JOG / POWER / START / PAUSE / STOP` | Đây là hành động trong menu, không phải trạng thái | **Bỏ.** Panel 128x64 không có cảm ứng, bấm núm là vào menu. Dành 20% màn hình vẽ hình cái nút không bấm được là đánh đổi tệ nhất có thể |
| `F100%` | `feedrate_percentage` | **Giữ** |
| `S1000mm/min` | Có `feedrate_mm_s` | **Bỏ.** Trùng ý với `F100%`, mà chữ `S` ở máy laser dễ bị đọc thành công suất `S` trong G-code |
| `Z 0.1mm` (bước jog) | `ui.manual_move.menu_scale` chỉ có nghĩa trong menu Move | **Bỏ.** Không phải trạng thái toàn cục của máy |
| `Air: ON` | `AIR_ASSIST` và `AIR_EVACUATION` đều **đang tắt** | **Bỏ.** Chưa có phần cứng. Bật lại thì thêm sau |
| `MENU` | Chỉ là gợi ý bấm nút | **Bỏ** |
| Dòng status dưới cùng | `draw_status_message()` | **Giữ** |
| (không có trong draft) | `cutter.cutter_mode` | **Thêm.** `STD` / `CONT` / `DYN`. Với máy laser đây là thông tin quan trọng mà draft chưa nghĩ tới: LightBurn đẩy máy vào chế độ inline continuous qua `M106`, còn `M4` là dynamic (công suất đi theo tốc độ). Biết đang ở mode nào là biết vì sao công suất hành xử như vậy |
| (không có trong draft) | `axis_should_home()` | **Thêm.** Trục chưa home hiện `?` thay cho chữ số, nhấp nháy. Số đo chưa tham chiếu còn tệ hơn không có số |

## Bố cục thực tế

```
y0..7    IDLE            R17:45              [255]   <- đảo màu khi laser đang bắn
y9       ──────────────────────────────────────────
y11..18  X  123.45     │  B   12.34
y20..27  Y   67.89     │  F100%
y30      ──────────────────────────────────────────
y33..40  PWR [##############------]          CONT
y42..49  JOB [##########----------]           70%
y55..62  Marlin-2 Laser Ready.
```

Hai bar dùng chung một cạnh trái (x22) và một chiều rộng (71 px). Đó chính là ý của cột phải
trong draft: hai ô bar xếp thẳng nhau.

### Cách chia cột

Cột trái là cặp **X/Y**, cột phải là **B** và **F**. Lý do: X và Y là hai trục được jog cùng
nhau khi căn khung job, nên đọc theo chiều dọc trong một cột là đúng nhịp tay. Còn chiều cao
bàn và feed override đều là thứ đặt một lần rồi để đó, nên xếp chung sang cột phải.

Draft xếp X/Y/Z thành một cột dọc ba dòng. Ở đây chỉ có hai dòng cho bốn giá trị, nên phải
chia đôi, và chia theo tần suất sử dụng thì hợp hơn là chia theo "trục thì đi với trục".

## Đánh đổi lớn nhất: khối POSITION

Draft cho khối `POSITION` vị trí trung tâm và chữ số lớn nhất màn hình. Ở 128x64 thì cách làm
đó (như đã dùng cho `status_screen_cnc_DOGM.cpp` ở nhánh CNC: 3 cột, chữ trục vẽ 2x cỡ 10x14)
tốn **27 px**, tức **một nửa** toàn bộ chiều cao dùng được, cho 3 con số.

Với máy phay thì đánh đổi đó đúng, vì phay là chuyện vị trí dao. Với máy laser thì không: job
chạy từ file, thứ người vận hành theo dõi là **công suất** và **tiến độ**, còn vị trí chủ yếu
dùng lúc căn gốc phôi. Nên khối position ở đây rút còn **2 dòng chữ thường 2 cột**, và 18 px
tiết kiệm được chuyển sang hai bar mà draft dành hẳn hai ô cho.

Đây là chỗ nhánh laser cố tình khác nhánh CNC, không phải chỗ làm cho nhanh.

## Đánh đổi thứ hai: không có viền ô

Draft vẽ mọi khối trong ô bo góc. Ở 128x64, mỗi viền tốn 2 px mỗi chiều và một khoảng đệm nữa,
tức khoảng 4 px chiều cao cho mỗi ô. Năm ô là 20 px, hơn hai dòng chữ. Nên các khối được phân
tách bằng **vạch ngang** cộng một vạch dọc giữa hai cột position, thay vì khung kín.

## Cách tích hợp vào Marlin

Màn hình gốc và màn hình laser cùng định nghĩa `MarlinUI::draw_status_screen()`, nên phải loại
trừ nhau:

| File | Việc |
|---|---|
| `status_screen_laser_DOGM.cpp` (mới) | Bản laser, guard bằng `LASER_STATUS_SCREEN` |
| `status_screen_DOGM.cpp` | Bọc **chỉ** hàm `draw_status_screen()` trong `#if DISABLED(LASER_STATUS_SCREEN)`. Phần `draw_status_message()` trong file này vẫn phải biên dịch vì bản laser dùng lại |
| `ini/features.ini` | Đăng ký file mới theo option, nếu không file sẽ không được biên dịch. Đây là bài học cũ của nhánh này, xem issue log |
| `Configuration_adv.h` | Thêm option `LASER_STATUS_SCREEN`, và bật `SHOW_REMAINING_TIME` |

Cách này giữ file gốc gần như nguyên vẹn (đúng 2 dòng guard), nên nâng cấp Marlin về sau ít
xung đột.

## Lưu ý khi vẽ trên DOGM

Màn hình vẽ theo **page**: hàm được gọi lại nhiều lần cho từng dải ngang. Vì vậy:

- Chuỗi hiển thị phải dựng trong `if (first_page)`, không dựng lại mỗi page.
- Mỗi khối vẽ phải bọc trong `PAGE_CONTAINS(y_trên, y_dưới)`, nếu không sẽ tốn thời gian vẽ
  những dải không liên quan.
- `STATUS_BASELINE` nằm trong `status_screen_DOGM.cpp` chứ không phải header, nên bản laser
  phải tự định nghĩa lại `LSR_STATUS_BASELINE`. Đây cũng là lỗi biên dịch đầu tiên gặp ở nhánh
  CNC khi làm việc tương tự.

## Quy đổi công suất sang chiều dài bar

Bar phải không phụ thuộc `CUTTER_POWER_UNIT`, nên toàn thang được suy ra tại compile time:

| Đơn vị | Toàn thang |
|---|---|
| `PWM255` (đang dùng) | 255 |
| `PERCENT` | 100 |
| `RPM` | `SPEED_POWER_MAX` |

Nếu sau này đổi `CUTTER_POWER_UNIT` sang `PERCENT` để khớp LightBurn thì bar vẫn đúng, không
phải sửa gì.

## Chưa kiểm chứng

- Nhìn bằng mắt trên LCD của simulator: cả 4 trạng thái, bar công suất khi đang bắn, bar tiến
  độ khi chạy file từ SD ảo.
- Con số remaining time trên một job thật (hiện tính từ tiến độ SD, chưa test với `M73`).
