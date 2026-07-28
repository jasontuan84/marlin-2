# Bootscreen riêng cho máy laser (128x64)

Nguồn ý tưởng: `bootscreen-draft-idea.png`. Kết quả: `bootscreen-128x64-preview.png`.
Bộ sinh: `analysis/laser-machine/tools/make_bootscreen.py`.

Panel đích là ST7920 128x64 (`REPRAP_DISCOUNT_FULL_GRAPHIC_SMART_CONTROLLER`,
`Configuration.h:2844`).

## Bài toán thật sự là gì

Draft có khoảng **1.6 triệu pixel màu**. Màn hình có **8192 pixel đơn sắc**, mỗi pixel một bit.
Tỉ lệ gần 200:1. Nên phần lớn công việc không phải là vẽ lại cho đẹp, mà là quyết định bỏ gì.

Ràng buộc cụ thể, với font pixel 5x7 và khoảng cách 1 px (tức 6 px mỗi ký tự):

| Ràng buộc | Con số |
|---|---|
| Số ký tự tối đa trên một dòng | 21 |
| Số dòng chữ tối đa | 8 |
| Chiều rộng chuỗi n ký tự | `n * 6 - 1` px |

## Giữ gì, bỏ gì

| Thành phần trong draft | Quyết định | Lý do |
|---|---|---|
| Logo `Marlin²` trong khung bo góc | **Giữ**, chữ phóng 2x | Đây là nhận diện chính. Khung rộng 78 px, còn lại 25 px mỗi bên cho icon |
| Đầu laser bên trái, kèm tia và điểm cháy | **Giữ**, 15x16 px | Là chi tiết duy nhất nói lên "laser" chứ không phải "một cái máy nào đó". Được ưu tiên toàn bộ 15 px của lề trái |
| Tam giác cảnh báo laser bên phải | **Giữ**, 15x13 px | Với máy laser, cảnh báo an toàn không phải trang trí |
| Kính bảo hộ bên phải | **Bỏ** | Lề phải chỉ đủ cho một icon. Ở cỡ 15x8, kính bảo hộ thành một đốm không nhận ra được, mà tam giác cảnh báo mang cùng thông điệp và rõ hơn |
| `Laser Diode Machine` | **Giữ** | 19 ký tự = 113 px, vừa khít 128 px. Đây là chuỗi dài nhất còn lọt |
| `— Precision Engraving —` | **Bỏ** | Kèm hai vạch trang trí thì vượt 128 px. Bỏ vạch thì vẫn tốn 9 px chiều cao cho một câu khẩu hiệu |
| `Powerful Performance` | **Bỏ** | Cùng lý do. Hai dòng khẩu hiệu tốn 18 px, bằng đúng khối logo |
| Thanh 3 ô: bánh răng `Marlin 2.x`, tâm ngắm `Ready`, khiên `Safety. Precision. Control.` | **Bỏ**, thay bằng badge `Laser Ready` | `Safety. Precision. Control.` một mình đã là 27 ký tự = 161 px, vượt 33 px. Ba icon ở cỡ 7x7 đều thành đốm. Chỉ giữ lại phần có thông tin: trạng thái |
| `Author : Jason` / `Website : tuanquynh.com` | **Giữ**, sửa thành `Author: Jason` / `Web: tuanquynh.com` | `Website: tuanquynh.com` là 22 ký tự = 131 px, vượt 3 px. Bỏ khoảng trắng quanh dấu hai chấm và rút `Website` thành `Web` là đủ |

## Bố cục

```
y0..17    [đầu laser]   ┌ Marlin² ┐   [⚠]      <- ba khối cùng tì lên y17
y17       ────────      └─────────┘   ────
y20..26        Laser Diode Machine
y29       ──────────────────────────────────
y31..37             Laser Ready
y40       ──────────────────────────────────
y44..50            Author: Jason
y53..59          Web: tuanquynh.com
```

### Đường nền chung ở y17

Bản đầu để tam giác cảnh báo ở y2 và mặt phôi (đường ngang dưới đầu laser) ở y17. Kết quả:
mặt phôi dài 23 px nối gần liền với đáy khung logo thành một thanh 103 px, còn bên phải trống
trơn ở y17. Nhìn ra thành một vạch dài lệch hẳn về một phía.

Sửa bằng cách **đặt tam giác theo đáy chứ không theo đỉnh**, cho đáy nó cũng nằm ở y17. Nay cả
ba khối (mặt phôi, đáy khung logo, đáy tam giác) cùng tì lên một đường, và đường đó đọc ra là
chủ ý thiết kế thay vì một vạch thừa. Đây cũng là lý do tam giác bắt đầu thấp hơn đầu laser:
biển báo cao 13 dòng đứng cạnh đầu laser cao 16 dòng.

### Đầu laser: khối đặc, không phải nét viền

Bản đầu vẽ thân module dạng **viền + vân tản nhiệt bên trong**, rộng 13 px. Trên preview nó
thành một cái lưới không đọc ra là gì.

Bản sau rộng 15 px và vẽ bằng **khối đặc**: hai nắp trên dưới đặc kín, chỉ đoạn giữa có vân
tản nhiệt, rồi vuốt thành hình nón xuống ống kính. Ở cỡ này khối đặc luôn thắng nét viền, vì
một nét 1 px cạnh một khoảng trống 1 px thì mắt không phân giải được.

### Tam giác cảnh báo: bốn tia là tối đa

Lòng tam giác 15x13 chỉ rộng 7 px ở chỗ rộng nhất. Chùm tia mảnh trong draft phải rút còn một
nhân đặc 3x3 với bốn tia ngắn. Thêm tia nữa là lòng tam giác đặc kín và mất luôn hình tam giác.

Các bậc cao 2 px trên hai cạnh chéo là cố hữu: tam giác 15 rộng 13 cao thì hệ số góc 7/12, nên
một số dòng buộc phải trùng cột với dòng trước.

## Tại sao tự viết bộ sinh

| Lý do | Chi tiết |
|---|---|
| Máy không có PIL | Không import được thư viện ảnh nào |
| Font TrueType ở cỡ 7 px là vô dụng | Render rồi threshold cho ra chữ nhoè. Script định nghĩa sẵn font pixel 5x7, mỗi glyph 7 dòng 5 cột |
| Cần xem trước khi nạp | Script kèm bộ ghi PNG tối giản bằng `zlib` và một bản dump ASCII ra terminal. Cả hai lỗi bố cục ở trên đều phát hiện bằng cách xem preview, không phải bằng cách nạp vào máy |

## Tích hợp

| File | Việc |
|---|---|
| `analysis/laser-machine/tools/make_bootscreen.py` | Bộ sinh. **Sửa ở đây rồi chạy lại, đừng sửa tay file `.h`** |
| `Marlin/_Bootscreen.h` | Sinh tự động. Mảng `custom_start_bmp` 1024 byte, kèm `CUSTOM_BOOTSCREEN_BMPWIDTH 128` |
| `Marlin/Configuration.h:82` | Bật `SHOW_CUSTOM_BOOTSCREEN` |

Marlin nạp file này ở `Marlin/src/lcd/dogm/dogm_Bootscreen.h:40`, và vẽ ở
`marlinui_DOGM.cpp:118`, nơi bitmap được canh giữa theo `LCD_PIXEL_WIDTH`.

Chạy lại khi cần đổi:

```sh
python3 analysis/laser-machine/tools/make_bootscreen.py
```

## Chi phí và thời lượng

1024 byte flash (128 x 64 / 8). Trên LPC1769 của SKR v1.4 Turbo là không đáng kể. Đáng cân
nhắc nếu sau này build cho AVR.

Bootscreen hiện 3 giây rồi chuyển sang màn hình chính, đổi bằng `BOOTSCREEN_TIMEOUT`
(`Configuration_adv.h:1441`). Lưu ý `BOOT_MARLIN_LOGO_SMALL` đang bật
(`Configuration_adv.h:1443`): sau bootscreen tự vẽ này, Marlin vẫn hiện logo Marlin gốc bản
nhỏ kèm số phiên bản, đúng như đề nghị của upstream trong `Configuration.h:70-76`.
