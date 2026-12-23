# FTP Client (version 1)

Đồ án môn học **Lập trình hệ thống mạng**: chương trình FTP client dòng lệnh viết bằng C++17, cài đặt giao thức FTP (RFC 959) trực tiếp trên socket TCP.

| Chức năng | Lệnh | Lệnh FTP |
|---|---|---|
| Đăng nhập tài khoản FTP | `open <máy chủ> [cổng]`, `login [tài khoản]` | USER, PASS |
| Xem nội dung thư mục hiện tại | `ls` | TYPE A, **PASV**, LIST |
| Chuyển thư mục | `cd <thư mục>` | CWD, PWD |
| Tạo thư mục mới | `mkdir <thư mục>` | MKD |
| Upload một tệp lên thư mục hiện tại | `put <tệp trên máy> [tên mới]` | TYPE I, **PASV**, STOR |
| Xóa một tệp | `delete <tệp>` | DELE |

Lệnh phụ trợ: `pwd`, `log on|off` (bật/tắt hiển thị lệnh và phản hồi FTP), `help`, `quit`. Tên có khoảng trắng đặt trong nháy kép.

## Biên dịch

Cần Windows và g++ hỗ trợ C++17 (MinGW-w64/MSYS2, có trong PATH):

```bat
.\build.bat
```

Kết quả là `build\ftpclient.exe`. Có thể dùng CMake thay thế: `cmake -S . -B build && cmake --build build`.

## Chạy thử

Mở máy chủ FTP cục bộ (cần Python 3) ở một cửa sổ:

```bat
pip install -r tests\requirements.txt
python tests\demo_server.py
```

Ở cửa sổ khác, chạy `build\ftpclient.exe` rồi gõ:

```text
ftp> open 127.0.0.1 2121
Tài khoản: sinhvien
Mật khẩu: 123456        (không hiện khi gõ)
ftp> mkdir "tài liệu"
ftp> cd "tài liệu"
ftp> put README.md
ftp> ls
ftp> delete README.md
ftp> quit
```

![Upload tệp](docs/images/demo_4_upload.png)

## Kiểm thử

- `python tests\integration_test.py`: 23 ca tích hợp, chạy `ftpclient.exe` với máy chủ pyftpdlib và máy chủ giả lập lỗi.
- `tests\unit_tests.cpp`: 22 phép kiểm tra đơn vị, biên dịch qua CMake (mục tiêu `unit_tests`).

## Cấu trúc

| Đường dẫn | Nội dung |
|---|---|
| `src/ui` | Giao diện dòng lệnh |
| `src/ftp` | Giao thức FTP: kênh điều khiển, phản hồi, các chức năng |
| `src/net` | Socket TCP, nơi duy nhất gọi Winsock |
| `tests` | Kiểm thử và máy chủ demo |
| `docs/BaoCao_FTP_Client.docx` | Báo cáo đồ án |
| `docs/Slide_FTP_Client.pptx` | Slide bảo vệ, có ghi chú cho người trình bày |
| `docs/diagrams`, `docs/images` | Mã nguồn PlantUML và hình ảnh |

## Hạn chế

FTP không mã hóa mật khẩu và dữ liệu, chỉ nên dùng trong mạng tin cậy. Chương trình chỉ hỗ trợ Windows và IPv4, chưa có chức năng tải tệp về. `put` ghi đè tệp trùng tên trên máy chủ.
