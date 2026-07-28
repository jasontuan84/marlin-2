# Air Assist: chọn chân và đấu relay

Yêu cầu: bật/tắt air assist, có mục trên menu LCD, và hiện trạng thái trên màn hình chính.
Điều khiển bằng relay.

## 1. Marlin đã có sẵn gần hết

Kiểm tra trước khi viết code, và may là gần như không phải viết gì:

| Thành phần | Trạng thái | Ở đâu |
|---|---|---|
| G-code `M8` (bật) / `M9` (tắt) | **Có sẵn** | `src/gcode/control/M7-M9.cpp` |
| Đăng ký file theo option trong build | **Có sẵn** | `ini/features.ini:191`, dòng `COOLANT_CONTROL|AIR_ASSIST` |
| API `air_assist_enable/disable/toggle/state` | **Có sẵn** | `src/feature/spindle_laser.cpp:183-185` |
| Mục menu "Air Assist Toggle" | **Có sẵn** | `src/lcd/menu/menu_spindle_laser.cpp:65-67`, tự hiện khi bật `AIR_ASSIST` |
| Hiện trạng thái trên main screen | **Phải tự thêm** | `status_screen_laser_DOGM.cpp` |

Nên phần việc thật sự chỉ là: bật option, **chọn chân**, và thêm một chỉ báo lên màn hình.

## 2. Cái bẫy: Marlin không có chân mặc định cho AIR_ASSIST

`Configuration_adv.h` của upstream viết:

```c
//#define AIR_ASSIST_PIN            44     // Override the default Air Assist pin
```

Chữ "Override the default" ngụ ý có giá trị mặc định. **Trong cây nguồn này thì không có.**

```sh
grep -rn "AIR_ASSIST_PIN" Marlin/src/ | grep -v feature/spindle_laser
# -> không có kết quả
```

Không một file pins nào, không `pins_postprocess.h`, không `Conditionals_*.h` định nghĩa nó.
`spindle_laser.cpp` dùng thẳng `AIR_ASSIST_PIN`, nên **bật `AIR_ASSIST` mà không tự định nghĩa
chân là không biên dịch được.** Cũng không có `#error` nào trong `SanityCheck.h` để báo cho tử
tế, chỉ là lỗi "undeclared identifier" ở tận trong `spindle_laser.cpp`.

## 3. Nguyên tắc chọn chân: MOSFET không dùng để kích relay

Đây là **đúng cái bẫy đã gặp với đường ENA của laser**, xem `01-laser-power-control.md` mục 2.3.
Nhắc lại vì nó quyết định toàn bộ phần còn lại:

Các ngõ **FAN và HEATER trên board là MOSFET đóng cắt phía âm (low side)**. Tải nối giữa +12/24V
và chân drain, MOSFET kéo drain xuống GND để dẫn. Hệ quả:

| | MOSFET (FAN/HEATER) | GPIO thường |
|---|---|---|
| Bơm khí 12/24V DC nối trực tiếp | **Đúng cách.** Không cần relay | Không đủ dòng |
| Kích module relay (ngõ IN logic) | **Sai cách.** Ngõ ra không phải mức logic tham chiếu GND, khi tắt nó thả nổi qua tải | **Đúng cách** |

Vì yêu cầu là "điều khiển bằng relay", nên chân phải là **GPIO thường, không phải MOSFET**.

## 4. Khảo sát chân trên SKR v1.4 Turbo

Board đang cấu hình: `BOARD_BTT_SKR_V1_4_TURBO` (LPC1769), pins ở
`src/pins/lpc1769/pins_BTT_SKR_V1_4_TURBO.h` → `lpc1768/pins_BTT_SKR_V1_4.h` →
`lpc1768/pins_BTT_SKR_common.h`.

### Đang bị chiếm

| Chân | Chức năng | Vì sao |
|---|---|---|
| `P2_00` | SERVO0 | PWM của laser |
| `P2_07` | HE0 MOSFET | ENA của laser (kích relay cắt nguồn module) |
| `P1_29` / `P1_28` / `P1_27` | X-STOP / Y-STOP / Z-STOP | `USE_XMIN_PLUG`, `USE_YMIN_PLUG`, `USE_ZMIN_PLUG` đều bật |
| `P0_23_A0`, `P0_24_A1`, `P0_25_A2` | thermistor | ngõ analog, không dùng làm output |
| EXP1 + EXP2 (16 chân) | LCD ST7920 | `REPRAP_DISCOUNT_FULL_GRAPHIC_SMART_CONTROLLER` |
| SD SPI (`P0_06..P0_09`, `P0_27`) | thẻ nhớ onboard | `SDSUPPORT` |

### Đang trống

| Chân | Chức năng gốc | Loại | Vì sao trống |
|---|---|---|---|
| **`P1_00`** | PWRDET | **GPIO** | `PSU_CONTROL` và `POWER_LOSS_RECOVERY` đều tắt |
| `P1_26` | E0DET / FIL_RUNOUT | GPIO | `FILAMENT_RUNOUT_SENSOR` tắt |
| `P1_25` | E1DET / FIL_RUNOUT2 | GPIO | như trên |
| `P1_24` | NEOPIXEL | GPIO | `NEOPIXEL_LED` tắt |
| `P0_10` | Z probe | GPIO | không cấu hình probe |
| `P2_13` / `P0_11` / `P2_12` | E0 step/dir/enable | GPIO | `EXTRUDERS 0` |
| `P1_15` / `P1_14` / `P1_16` | E1 step/dir/enable | GPIO | không dùng |
| `P2_03` | FAN0 | **MOSFET** | mọi fan đã xoá |
| `P2_04` | FAN1 / HE1 | **MOSFET** | không có hotend thứ hai |
| `P2_05` | HB (bed heater) | **MOSFET** dòng lớn | `TEMP_SENSOR_BED 0` |

## 5. Quyết định

**Đã chọn: `P1_00` (header PWR-DET).**

| Lý do | |
|---|---|
| Là GPIO thường, không phải MOSFET | Kích được ngõ IN của module relay, đúng yêu cầu |
| Có header riêng | Không phải cắm vào socket driver hay chân LCD |
| Trống chắc chắn | `PSU_CONTROL` và `POWER_LOSS_RECOVERY` đều tắt, đã kiểm tra |
| Không đụng gì khác | Giữ nguyên cả ba MOSFET cho các nhu cầu tải công suất về sau |

Đấu nối:

```
Board P1_00 (PWR-DET)  ->  IN của module relay
Board GND              ->  GND của module relay
Board +5V              ->  VCC của module relay
Module relay           ->  đóng cắt nguồn bơm khí / van khí
```

`AIR_ASSIST_ACTIVE` để `LOW`, đúng với module relay opto phổ thông (kéo IN về GND để kích).

> **Phải xác nhận trên board thật:** header PWR-DET có đủ +5V hay chỉ có signal + GND. Nếu chỉ
> 2 chân thì lấy +5V từ chỗ khác, hoặc đổi sang một header 3 chân khác. Bảng chân ở trên đọc từ
> file pins nên chắc chắn về **gán chân**, nhưng số chân của từng connector thì phải tra sơ đồ
> board của BTT.

### Cảnh báo mức active

Nếu đặt sai `AIR_ASSIST_ACTIVE`, bơm sẽ **chạy ngay khi cấp điện cho board**, trước khi firmware
kịp khởi tạo chân (`spindle_laser.cpp:91` mới đưa chân về trạng thái tắt). Thử với bơm rút phích
trước, đo bằng đồng hồ hoặc nhìn đèn relay. Cùng một cảnh báo như với đường ENA của laser.

### Phương án thay thế: không cần relay

Nếu bơm khí là loại **12/24V DC** và dòng nằm trong tầm MOSFET của board, thì bỏ hẳn relay và
nối bơm trực tiếp vào **`P2_03` (FAN0)**. Ít linh kiện hơn, ít điểm hỏng hơn. Khi đó:

```c
#define AIR_ASSIST_PIN    P2_03
#define AIR_ASSIST_ACTIVE HIGH   // viết HIGH là MOSFET dẫn
```

Chỉ dùng relay khi bơm chạy điện lưới AC, hoặc khi dòng vượt tầm MOSFET.

### Dành sẵn cho sau

`P2_04` (FAN1) nên để trống cho `AIR_EVACUATION` (M10/M11, hút khói) nếu sau này gắn quạt hút.
Đó cũng là tải DC nên đi thẳng vào MOSFET là đúng.

## 6. Chân cho build simulator

Simulator dùng board RAMPS mô phỏng (`pins_RAMPS_NATIVE.h`), tên chân là số. Chân **11** đã kiểm
tra là không bị file pins đó dùng cho việc gì:

```sh
grep -nE "\s11\s*($|//)" Marlin/src/pins/native/pins_RAMPS_NATIVE.h | grep define   # -> rỗng
```

Nên `AIR_ASSIST_PIN 11` cho build simulator, đặt cùng khối `#ifdef __PLAT_NATIVE_SIM__` với hai
chân laser trong `Configuration.h`.

## 7. Hiện trên màn hình chính

Draft có `Air: ON` ở thanh footer. Footer đó đã bị bỏ (xem `07-status-screen.md`), nên chỉ báo
được đặt thành khối **`AIR` đảo màu khi đang bật**, nằm cuối dòng thứ hai của khối position,
cạnh `F100%`.

| Quyết định | Lý do |
|---|---|
| Dùng chữ `AIR` đảo màu, không dùng `Air: ON` / `Air: OFF` | `Air: OFF` tốn 8 ký tự = 48 px để nói "không có gì đang xảy ra". Khối đảo màu chỉ tốn 3 ký tự và đọc được từ xa |
| Đặt ở cột phải, cùng dòng với `F100%` | Cột phải là nhóm "đặt một lần rồi để đó", đúng bản chất của air assist. Cột trái là cặp X/Y hay jog |
| Cùng ngôn ngữ thị giác với khối công suất | Trên màn này, **khối đen đảo màu luôn nghĩa là "thứ này đang chạy"**, dù là laser hay khí |

Trạng thái đọc bằng `cutter.air_assist_state()`, tức `READ(AIR_ASSIST_PIN)`. Hàm này đọc chân
thật nên được lấy mẫu **một lần trong `first_page`**, không phải mỗi page, giống mọi giá trị
khác trên màn hình này.

## 8. Kiểm chứng

```sh
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c "SpindleLaser::air_assist"   # -> 3
nm -C .pio/build/simulator_macos_release/MarlinSimulator | grep -c "GcodeSuite::M8\b"           # -> 1
```

Trên simulator, cửa sổ **Pin List** cho thấy trạng thái chân 11 đổi theo `M8` và `M9`.

## 9. Còn phải xác nhận

1. **Số chân của header PWR-DET** trên board thật (có +5V hay không).
2. **Loại bơm khí**: DC 12/24V hay AC điện lưới. Nếu DC thì nên bỏ relay, dùng `P2_03`.
3. **Module relay kích mức nào**: hầu hết opto là active LOW, nhưng phải đo.
4. **Có cần quạt hút khói** không (`AIR_EVACUATION`, M10/M11). Nếu có thì để dành `P2_04`.
5. **Air assist có nên tự bật theo `M3`/`M4`** không. Marlin không làm việc đó; hiện phải gọi
   `M8` trong đầu chương trình, và LightBurn có ô cấu hình để chèn G-code khởi động.
