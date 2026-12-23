#ifndef FTPCLIENT_UI_CONSOLE_H
#define FTPCLIENT_UI_CONSOLE_H

#include <optional>
#include <string>

namespace ui {

// Nhập/xuất tiếng Việt (UTF-8) trên cửa sổ console của Windows.
// Khi đầu vào được chuyển hướng từ tệp hoặc pipe thì đọc như luồng văn bản UTF-8 thông thường.
class Console {
public:
    Console();
    ~Console();
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    // Trả về std::nullopt khi hết dữ liệu nhập (Ctrl+Z hoặc hết tệp).
    std::optional<std::string> readLine(const std::string& prompt);

    // Như readLine() nhưng không hiện ký tự người dùng gõ.
    std::optional<std::string> readPassword(const std::string& prompt);

private:
    unsigned originalOutputCodePage_;
};

}  // namespace ui

#endif  // FTPCLIENT_UI_CONSOLE_H
