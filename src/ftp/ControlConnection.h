#ifndef FTPCLIENT_FTP_CONTROLCONNECTION_H
#define FTPCLIENT_FTP_CONTROLCONNECTION_H

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

#include "ftp/FtpReply.h"
#include "net/TcpSocket.h"

namespace ftp {

// Hàm nhận từng dòng trao đổi trên kênh điều khiển để hiển thị hoặc ghi log.
using ProtocolLogger = std::function<void(const std::string& line)>;

// Kênh điều khiển FTP: gửi lệnh dạng văn bản và đọc phản hồi.
class ControlConnection {
public:
    void setLogger(ProtocolLogger logger) { logger_ = std::move(logger); }

    void open(const std::string& host, std::uint16_t port);
    void close() noexcept;
    bool isOpen() const noexcept { return socket_.isOpen(); }
    std::string serverAddress() const { return socket_.peerAddress(); }

    // Gửi "VERB argument\r\n". Tham số của lệnh PASS được che trong log.
    void sendCommand(const std::string& verb, const std::string& argument = "");

    // Đọc trọn một phản hồi, kể cả phản hồi nhiều dòng.
    // Kết nối được đóng nếu có lỗi mạng, lỗi định dạng hoặc máy chủ báo 421.
    FtpReply readReply();

    // sendCommand() rồi readReply().
    FtpReply execute(const std::string& verb, const std::string& argument = "");

private:
    std::string readLine();
    FtpReply readReplyLines();
    void log(const std::string& line) const;

    net::TcpSocket socket_;
    std::string buffer_;  // Dữ liệu đã nhận nhưng chưa tách thành dòng.
    ProtocolLogger logger_;
};

}  // namespace ftp

#endif  // FTPCLIENT_FTP_CONTROLCONNECTION_H
