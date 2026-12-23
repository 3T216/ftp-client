#include "ftp/FtpClient.h"

#include <exception>
#include <stdexcept>
#include <vector>

namespace ftp {
namespace {

constexpr std::size_t kTransferBufferSize = 64 * 1024;

void requireSuccess(const FtpReply& reply) {
    if (!reply.isSuccess()) {
        throw ReplyError(reply);
    }
}

}  // namespace

void FtpClient::connect(const std::string& host, std::uint16_t port) {
    quit();
    control_.open(host, port);

    FtpReply greeting = control_.readReply();
    while (greeting.isPreliminary()) {  // 120: máy chủ sẽ sẵn sàng sau ít phút.
        greeting = control_.readReply();
    }
    if (!greeting.isSuccess()) {
        control_.close();
        throw ReplyError(greeting);
    }
}

void FtpClient::login(const std::string& user, const std::string& password) {
    loggedIn_ = false;
    FtpReply reply = control_.execute("USER", user);
    if (reply.code == 331) {
        reply = control_.execute("PASS", password);
    }
    requireSuccess(reply);  // 332 (đòi thêm lệnh ACCT) không được hỗ trợ nên cũng là lỗi.
    loggedIn_ = true;
}

std::string FtpClient::currentDirectory() {
    return parseQuotedPath(executeExpectingSuccess("PWD"));
}

void FtpClient::changeDirectory(const std::string& path) {
    executeExpectingSuccess("CWD", path);
}

void FtpClient::makeDirectory(const std::string& path) {
    executeExpectingSuccess("MKD", path);
}

void FtpClient::deleteFile(const std::string& path) {
    executeExpectingSuccess("DELE", path);
}

std::string FtpClient::listDirectory() {
    executeExpectingSuccess("TYPE", "A");
    net::TcpSocket data = openPassiveDataConnection();
    beginTransfer("LIST");

    std::string listing;
    std::exception_ptr dataError;
    try {
        std::vector<char> buffer(kTransferBufferSize);
        while (const std::size_t received = data.receive(buffer.data(), buffer.size())) {
            listing.append(buffer.data(), received);
        }
    } catch (const net::NetworkError&) {
        dataError = std::current_exception();
    }
    data.close();

    // Luôn đọc phản hồi kết thúc, nếu không nó sẽ bị nhầm là phản hồi của lệnh sau.
    finishTransfer();
    if (dataError) {
        std::rethrow_exception(dataError);
    }
    return listing;
}

std::uint64_t FtpClient::uploadFile(std::istream& source, const std::string& remoteName) {
    executeExpectingSuccess("TYPE", "I");
    net::TcpSocket data = openPassiveDataConnection();
    beginTransfer("STOR", remoteName);

    std::uint64_t total = 0;
    std::exception_ptr dataError;
    try {
        std::vector<char> buffer(kTransferBufferSize);
        while (source) {
            source.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const std::size_t count = static_cast<std::size_t>(source.gcount());
            data.sendAll(buffer.data(), count);
            total += count;
        }
        if (source.bad()) {
            throw std::runtime_error(
                "Lỗi khi đọc tệp trên máy, tệp trên máy chủ có thể không đầy đủ");
        }
        data.shutdownSend();  // Ở chế độ STREAM, đóng kênh dữ liệu nghĩa là hết tệp.
    } catch (const std::exception&) {
        dataError = std::current_exception();
    }
    data.close();

    // Nếu máy chủ ngắt giữa chừng thì phản hồi 4yz/5yz nêu rõ lý do hơn lỗi socket.
    finishTransfer();
    if (dataError) {
        std::rethrow_exception(dataError);
    }
    return total;
}

void FtpClient::quit() noexcept {
    if (control_.isOpen()) {
        try {
            control_.execute("QUIT");
        } catch (const std::exception&) {
            // Đằng nào cũng đóng kết nối nên không cần báo lỗi.
        }
    }
    control_.close();
    loggedIn_ = false;
}

FtpReply FtpClient::executeExpectingSuccess(const std::string& verb,
                                            const std::string& argument) {
    const FtpReply reply = control_.execute(verb, argument);
    requireSuccess(reply);
    return reply;
}

net::TcpSocket FtpClient::openPassiveDataConnection() {
    const FtpReply reply = control_.execute("PASV");
    if (reply.code != 227) {
        throw ReplyError(reply);
    }
    const std::uint16_t port = parsePassivePort(reply);

    // Chỉ dùng cổng trong phản hồi 227. Địa chỉ IP lấy từ kênh điều khiển vì máy chủ
    // sau NAT thường báo IP nội bộ, và để máy chủ không thể hướng client sang máy khác.
    net::TcpSocket data;
    data.connect(control_.serverAddress(), port);
    return data;
}

void FtpClient::beginTransfer(const std::string& verb, const std::string& argument) {
    const FtpReply reply = control_.execute(verb, argument);
    if (!reply.isPreliminary()) {
        throw ReplyError(reply);
    }
}

void FtpClient::finishTransfer() {
    requireSuccess(control_.readReply());
}

}  // namespace ftp
