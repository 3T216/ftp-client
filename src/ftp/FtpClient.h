#ifndef FTPCLIENT_FTP_FTPCLIENT_H
#define FTPCLIENT_FTP_FTPCLIENT_H

#include <cstdint>
#include <istream>
#include <string>
#include <utility>

#include "ftp/ControlConnection.h"
#include "ftp/FtpReply.h"
#include "net/TcpSocket.h"

namespace ftp {

// Các chức năng của FTP client. Mỗi phương thức thực hiện trọn một chuỗi lệnh FTP.
//
// Các phương thức ném:
//   ReplyError          máy chủ từ chối lệnh, phiên làm việc vẫn dùng tiếp được;
//   net::NetworkError   lỗi mạng;
//   ProtocolError       máy chủ trả lời sai định dạng.
class FtpClient {
public:
    static constexpr std::uint16_t kDefaultPort = 21;

    void setLogger(ProtocolLogger logger) { control_.setLogger(std::move(logger)); }

    // Mở kênh điều khiển và chờ lời chào 220.
    void connect(const std::string& host, std::uint16_t port = kDefaultPort);

    // USER, PASS.
    void login(const std::string& user, const std::string& password);

    // PWD.
    std::string currentDirectory();

    // CWD.
    void changeDirectory(const std::string& path);

    // MKD.
    void makeDirectory(const std::string& path);

    // DELE.
    void deleteFile(const std::string& path);

    // TYPE A, PASV, LIST. Trả về nguyên văn danh sách do máy chủ gửi.
    std::string listDirectory();

    // TYPE I, PASV, STOR. Trả về số byte đã gửi.
    std::uint64_t uploadFile(std::istream& source, const std::string& remoteName);

    // QUIT rồi đóng kết nối. Không ném ngoại lệ.
    void quit() noexcept;

    bool isConnected() const noexcept { return control_.isOpen(); }
    bool isLoggedIn() const noexcept { return isConnected() && loggedIn_; }

private:
    // Gửi lệnh và yêu cầu phản hồi 2yz, ngược lại ném ReplyError.
    FtpReply executeExpectingSuccess(const std::string& verb, const std::string& argument = "");

    // Gửi PASV và mở kênh dữ liệu tới cổng máy chủ thông báo.
    net::TcpSocket openPassiveDataConnection();

    // Gửi LIST/STOR và yêu cầu phản hồi 1yz (máy chủ bắt đầu truyền).
    void beginTransfer(const std::string& verb, const std::string& argument = "");

    // Đọc phản hồi kết thúc truyền và yêu cầu mã 2yz.
    void finishTransfer();

    ControlConnection control_;
    bool loggedIn_ = false;
};

}  // namespace ftp

#endif  // FTPCLIENT_FTP_FTPCLIENT_H
