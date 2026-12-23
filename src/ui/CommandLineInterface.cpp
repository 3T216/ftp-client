#include "ui/CommandLineInterface.h"

#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>

#include "ui/CommandParser.h"

namespace ui {
namespace {

std::uint16_t parsePort(const std::string& text) {
    unsigned long port = 0;
    if (!text.empty() && text.size() <= 5 && text.find_first_not_of("0123456789") == std::string::npos) {
        port = std::stoul(text);
    }
    if (port == 0 || port > 65535) {
        throw std::invalid_argument("Cổng phải là số từ 1 đến 65535: " + text);
    }
    return static_cast<std::uint16_t>(port);
}

}  // namespace

const std::vector<CommandLineInterface::Command>& CommandLineInterface::commands() {
    using Cli = CommandLineInterface;
    static const std::vector<Command> table = {
        {"open", "open <máy chủ> [cổng]", "Kết nối và đăng nhập", 1, 2, false, &Cli::handleOpen},
        {"login", "login [tài khoản]", "Đăng nhập lại trên kết nối hiện tại", 0, 1, false, &Cli::handleLogin},
        {"ls", "ls", "Xem nội dung thư mục hiện tại", 0, 0, true, &Cli::handleList},
        {"pwd", "pwd", "Xem đường dẫn thư mục hiện tại", 0, 0, true, &Cli::handlePrintDirectory},
        {"cd", "cd <thư mục>", "Chuyển thư mục (cd .. để lên một cấp)", 1, 1, true, &Cli::handleChangeDirectory},
        {"mkdir", "mkdir <thư mục>", "Tạo thư mục mới", 1, 1, true, &Cli::handleMakeDirectory},
        {"put", "put <tệp trên máy> [tên mới]", "Tải một tệp lên thư mục hiện tại", 1, 2, true, &Cli::handleUpload},
        {"delete", "delete <tệp>", "Xóa một tệp trên máy chủ", 1, 1, true, &Cli::handleDelete},
        {"log", "log on|off", "Bật/tắt hiển thị lệnh và phản hồi FTP", 1, 1, false, &Cli::handleLog},
        {"help", "help", "Xem danh sách lệnh", 0, 0, false, &Cli::handleHelp},
        {"quit", "quit", "Ngắt kết nối và thoát", 0, 0, false, &Cli::handleQuit},
    };
    return table;
}

const CommandLineInterface::Command* CommandLineInterface::findCommand(const std::string& name) {
    for (const Command& command : commands()) {
        if (name == command.name) {
            return &command;
        }
    }
    return nullptr;
}

CommandLineInterface::CommandLineInterface() {
    client_.setLogger([this](const std::string& line) {
        if (showProtocol_) {
            std::cout << line << '\n';
        }
    });
}

void CommandLineInterface::run(const std::vector<std::string>& initialArguments) {
    std::cout << "FTP Client v1 - gõ help để xem danh sách lệnh\n";
    if (!initialArguments.empty()) {
        Arguments words = {"open"};
        words.insert(words.end(), initialArguments.begin(), initialArguments.end());
        execute(words);
    }

    while (running_) {
        const std::optional<std::string> line = console_.readLine("ftp> ");
        if (!line) {
            break;
        }
        try {
            execute(splitCommandLine(*line));
        } catch (const std::invalid_argument& error) {
            std::cout << "Lỗi: " << error.what() << '\n';
        }
    }
    client_.quit();
}

void CommandLineInterface::execute(const Arguments& words) {
    if (words.empty()) {
        return;
    }
    const Command* command = findCommand(words[0]);
    if (command == nullptr) {
        std::cout << "Không có lệnh \"" << words[0] << "\". Gõ help để xem danh sách lệnh.\n";
        return;
    }
    const Arguments arguments(words.begin() + 1, words.end());
    if (arguments.size() < command->minArguments || arguments.size() > command->maxArguments) {
        std::cout << "Cách dùng: " << command->syntax << '\n';
        return;
    }
    if (command->needsLogin && !client_.isLoggedIn()) {
        std::cout << "Chưa đăng nhập. Hãy dùng lệnh open hoặc login trước.\n";
        return;
    }

    const bool wasConnected = client_.isConnected();
    try {
        (this->*command->handler)(arguments);
    } catch (const std::exception& error) {
        std::cout << "Lỗi: " << error.what() << '\n';
        if (wasConnected && !client_.isConnected()) {
            std::cout << "Đã mất kết nối. Dùng lệnh open để kết nối lại.\n";
        }
    }
}

void CommandLineInterface::handleOpen(const Arguments& arguments) {
    const std::uint16_t port =
        arguments.size() > 1 ? parsePort(arguments[1]) : ftp::FtpClient::kDefaultPort;
    client_.connect(arguments[0], port);
    handleLogin({});
}

void CommandLineInterface::handleLogin(const Arguments& arguments) {
    if (!client_.isConnected()) {
        std::cout << "Chưa kết nối. Hãy dùng lệnh open trước.\n";
        return;
    }
    const std::optional<std::string> user =
        arguments.empty() ? console_.readLine("Tài khoản: ") : std::optional<std::string>(arguments[0]);
    if (!user || user->empty()) {
        std::cout << "Chưa nhập tài khoản. Dùng lệnh login để đăng nhập.\n";
        return;
    }
    const std::optional<std::string> password = console_.readPassword("Mật khẩu: ");
    client_.login(*user, password.value_or(""));
    std::cout << "Đăng nhập thành công.\n";
}

void CommandLineInterface::handleList(const Arguments&) {
    const std::string listing = client_.listDirectory();
    std::cout << (listing.empty() ? "(thư mục rỗng)\n" : listing);
}

void CommandLineInterface::handlePrintDirectory(const Arguments&) {
    const std::string path = client_.currentDirectory();
    std::cout << "Thư mục hiện tại: " << path << '\n';
}

void CommandLineInterface::handleChangeDirectory(const Arguments& arguments) {
    client_.changeDirectory(arguments[0]);
    handlePrintDirectory({});
}

void CommandLineInterface::handleMakeDirectory(const Arguments& arguments) {
    client_.makeDirectory(arguments[0]);
    std::cout << "Đã tạo thư mục " << arguments[0] << '\n';
}

void CommandLineInterface::handleUpload(const Arguments& arguments) {
    const std::filesystem::path localPath = std::filesystem::u8path(arguments[0]);
    if (!std::filesystem::is_regular_file(localPath)) {
        throw std::runtime_error("Không tìm thấy tệp " + arguments[0]);
    }
    std::ifstream file(localPath, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Không mở được tệp " + arguments[0]);
    }
    const std::string remoteName =
        arguments.size() > 1 ? arguments[1] : localPath.filename().u8string();
    const std::uint64_t size = client_.uploadFile(file, remoteName);
    std::cout << "Đã tải lên " << remoteName << " (" << size << " byte)\n";
}

void CommandLineInterface::handleDelete(const Arguments& arguments) {
    client_.deleteFile(arguments[0]);
    std::cout << "Đã xóa tệp " << arguments[0] << '\n';
}

void CommandLineInterface::handleLog(const Arguments& arguments) {
    if (arguments[0] != "on" && arguments[0] != "off") {
        throw std::invalid_argument("Chỉ nhận giá trị on hoặc off");
    }
    showProtocol_ = arguments[0] == "on";
}

void CommandLineInterface::handleHelp(const Arguments&) {
    for (const Command& command : commands()) {
        std::cout << "  " << command.syntax << "\n      " << command.description << '\n';
    }
    std::cout << "Tên có khoảng trắng phải đặt trong nháy kép, ví dụ: cd \"tai lieu\"\n";
}

void CommandLineInterface::handleQuit(const Arguments&) {
    running_ = false;
}

}  // namespace ui
