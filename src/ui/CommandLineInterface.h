#ifndef FTPCLIENT_UI_COMMANDLINEINTERFACE_H
#define FTPCLIENT_UI_COMMANDLINEINTERFACE_H

#include <string>
#include <vector>

#include "ftp/FtpClient.h"
#include "ui/Console.h"

namespace ui {

// Giao diện dòng lệnh: đọc lệnh, gọi FtpClient tương ứng và hiển thị kết quả.
class CommandLineInterface {
public:
    CommandLineInterface();

    // Chạy đến khi người dùng gõ quit hoặc hết dữ liệu nhập.
    // initialArguments (host [port]) lấy từ dòng lệnh khởi động, có thể rỗng.
    void run(const std::vector<std::string>& initialArguments);

private:
    using Arguments = std::vector<std::string>;
    using Handler = void (CommandLineInterface::*)(const Arguments&);

    struct Command {
        const char* name;
        const char* syntax;
        const char* description;
        std::size_t minArguments;
        std::size_t maxArguments;
        bool needsLogin;
        Handler handler;
    };

    static const std::vector<Command>& commands();
    static const Command* findCommand(const std::string& name);

    // Thực hiện một lệnh và hiển thị lỗi (nếu có).
    void execute(const Arguments& words);

    void handleOpen(const Arguments& arguments);
    void handleLogin(const Arguments& arguments);
    void handleList(const Arguments& arguments);
    void handlePrintDirectory(const Arguments& arguments);
    void handleChangeDirectory(const Arguments& arguments);
    void handleMakeDirectory(const Arguments& arguments);
    void handleUpload(const Arguments& arguments);
    void handleDelete(const Arguments& arguments);
    void handleLog(const Arguments& arguments);
    void handleHelp(const Arguments& arguments);
    void handleQuit(const Arguments& arguments);

    Console console_;
    ftp::FtpClient client_;
    bool showProtocol_ = true;
    bool running_ = true;
};

}  // namespace ui

#endif  // FTPCLIENT_UI_COMMANDLINEINTERFACE_H
