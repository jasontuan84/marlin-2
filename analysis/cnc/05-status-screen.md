# Main screen cho máy CNC

Nguồn ý tưởng: `screen-main-draft-idea.png`.
Cài đặt: `Marlin/src/lcd/dogm/status_screen_cnc_DOGM.cpp`, bật bằng `CNC_STATUS_SCREEN`.

## Phân tích draft: giữ gì, bỏ gì

Draft có 5 khối. Bảng dưới là kết quả đối chiếu từng thứ với những gì Marlin **thật sự có**:

| Thành phần trong draft | Marlin có sẵn? | Quyết định |
|---|---|---|
| "JOG" góc trên trái | Không có state machine kiểu GRBL, nhưng suy ra được | **Giữ.** Tự suy: `HOLD` khi job tạm dừng, `RUN` khi đang chạy job, `JOG` khi planner còn lệnh, còn lại `IDLE`. Không cần bật option nào |
| "12.0K" góc trên phải | `cutter.unitPower` là RPM khi `CUTTER_POWER_UNIT RPM` | **Giữ**, đúng định dạng draft: 12000 thành `12.0K`, dưới 1000 hiện nguyên số, tắt thì hiện `OFF` |
| Icon spindle giữa trên | Có bitmap `status_cutter_bmp` nhưng cao hơn 8 px | **Bỏ**, thay bằng cách **đảo màu** ô RPM khi spindle đang quay. Ở 128x64 một khối đen đảo màu nhìn rõ hơn icon nhỏ, và không tốn chiều cao |
| Khối 3 cột X / Y / Z | `current_position.asLogical()` | **Giữ**, đúng cấu trúc 3 cột có vạch phân cách |
| "mm" dưới mỗi trục | Luôn là mm (không bật `INCH_MODE_SUPPORT`) | **Bỏ.** Lặp 3 lần một thông tin không đổi, tốn 9 px chiều cao cho không gì cả |
| ">> 100%" + progress bar | `get_progress_percent()` khi có `HAS_PRINT_PROGRESS` | **Giữ** progress bar, và chỉ vẽ khi đang có job. Bar rỗng trên máy đang đứng yên không nói gì |
| "F100%" | `feedrate_percentage` | **Giữ** |
| "S100%" | Không có khái niệm spindle override riêng | **Bỏ.** RPM đã hiện ở dòng trên, thêm phần trăm nữa là trùng thông tin |
| "0.1mm" (bước jog) | `ui.manual_move.menu_scale` chỉ có nghĩa trong menu Move | **Bỏ.** Không phải trạng thái toàn cục của máy |
| "MENU" | Chỉ là gợi ý bấm nút | **Bỏ**, lấy chỗ cho thứ có thông tin |
| Dòng status dưới cùng | `draw_status_message()` | **Giữ** |
| (không có trong draft) | `gcode.active_coordinate_system` | **Thêm.** Hệ toạ độ phôi đang dùng: `G54` tới `G59`, hoặc `MCS` khi ở toạ độ máy. Với CNC đây là thông tin quan trọng mà draft chưa nghĩ tới |
| (không có trong draft) | `axis_should_home()` | **Thêm.** Trục chưa home thì hiện `?` thay cho chữ số, nhấp nháy. Số đo chưa tham chiếu còn tệ hơn không có số |

## Bố cục thực tế

```
y0..7    IDLE                                    [12.0K]   <- đảo màu khi đang quay
y9       ────────────────────────────────────────────────
y11..24      X       │      Y       │      Z      <- chữ 2x, 10x14 px
y27..33    12.50     │    10.00     │    80.00
y35      ────────────────────────────────────────────────
y41..47  F100%  MCS   [█████████░░░░░░]
y55..62  SimRap 1.4 Ready.
```

### Chữ X/Y/Z gấp đôi kích thước

Bản đầu dùng font status cho cả chữ trục và số, kết quả là bảng thừa 6 dòng trống ở đáy và
chữ trục nhỏ ngang bằng số nên không neo được cột.

Marlin cho DOGM chỉ có font status 6x9 và font menu lớn hơn không đáng kể, muốn chữ to hơn thì
phải nhúng font mới, tốn flash cho đúng ba ký tự. Nên X, Y, Z được **vẽ** thay vì in: ba mẫu
5x7 trong `axis_glyph[]`, phóng 2x bằng `u8g.drawBox(x, y, 2, 2)` cho mỗi pixel, ra 10x14 px.
Chi phí là 21 byte PROGMEM và vài chục lệnh vẽ.

Bảng sau đó siết lại từ 31 xuống 27 px (`CNC_DRO_BOT` từ 39 thành 35): chữ trục y11..24, số
y27..33, vạch đóng ở y35. Không còn khoảng trống chết trong bảng.

Khoảng cách còn lại giữa dòng info và dòng status là **cố hữu của Marlin**: dòng status luôn
neo ở đáy màn (`STATUS_BASELINE` = 62), và màn hình gốc của Marlin cũng để trống đúng chừng đó
(`EXTRAS_BASELINE` = 47).

## Hai điều phải đánh đổi vì kích thước

1. **Khối DRO không có viền hai bên.** Font status là 6 px/ký tự, giá trị `ftostr52sp` dài 7 ký
   tự tức 42 px, ba cột là 126 px. Cộng viền trái phải nữa thì không đủ 128 px. Nên khối được
   đóng bằng hai vạch ngang trên dưới cộng hai vạch dọc giữa các cột. Vẫn đọc ra là bảng 3 cột
   như draft.
2. **Không có chữ số lớn như draft.** Marlin cho DOGM chỉ có font status 6x9 và font menu; muốn
   chữ số to phải nhúng thêm font, tốn flash đáng kể. Cấu trúc 3 cột đã tải được phần lớn ý
   đồ thiết kế, nên giữ font sẵn có.

## Cách tích hợp vào Marlin

Màn hình gốc và màn hình CNC cùng định nghĩa `MarlinUI::draw_status_screen()`, nên phải loại
trừ nhau:

| File | Việc |
|---|---|
| `status_screen_cnc_DOGM.cpp` (mới) | Bản CNC, guard bằng `CNC_STATUS_SCREEN` |
| `status_screen_DOGM.cpp` | Bọc **chỉ** hàm `draw_status_screen()` trong `#if DISABLED(CNC_STATUS_SCREEN)`. Phần `draw_status_message()` trong file này vẫn phải biên dịch vì bản CNC dùng lại |
| `ini/features.ini` | Đăng ký file mới theo option, nếu không file sẽ không được biên dịch (bài học từ nhánh laser) |
| `Configuration_adv.h` | Thêm option `CNC_STATUS_SCREEN` |

Cách này giữ file gốc gần như nguyên vẹn (đúng 2 dòng guard), nên nâng cấp Marlin về sau ít
xung đột.

## Lưu ý khi vẽ trên DOGM

Màn hình vẽ theo **page**: hàm được gọi lại nhiều lần cho từng dải ngang. Vì vậy:

- Chuỗi hiển thị phải dựng trong `if (first_page)`, không dựng lại mỗi page.
- Mỗi khối vẽ phải bọc trong `PAGE_CONTAINS(y_trên, y_dưới)`, nếu không sẽ tốn thời gian vẽ
  những dải không liên quan.
- `STATUS_BASELINE` nằm trong `status_screen_DOGM.cpp` chứ không phải header, nên bản CNC phải
  tự định nghĩa lại `CNC_STATUS_BASELINE`. Đây là lỗi biên dịch đầu tiên gặp phải.
