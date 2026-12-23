#ifndef FTPCLIENT_NET_TCPSOCKET_H
#define FTPCLIENT_NET_TCPSOCKET_H

#include <winsock2.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace net {

// Lỗi ở tầng mạng: không phân giải được tên miền, mất kết nối, quá thời gian chờ...
class NetworkError : public std::runtime_error {
public:
    explicit NetworkError(const std::string& message) : std::runtime_error(message) {}
};

// Khởi tạo Winsock khi được tạo và giải phóng khi bị hủy.
// main() giữ đúng một đối tượng trong suốt thời gian chạy chương trình.
class WinsockSession {
public:
    WinsockSession();
    ~WinsockSession();
    WinsockSession(const WinsockSession&) = delete;
    WinsockSession& operator=(const WinsockSession&) = delete;
};

// Kết nối TCP phía client. Socket tự đóng khi đối tượng bị hủy.
//
// Đây là lớp DUY NHẤT gọi trực tiếp Winsock. Muốn chuyển sang thư viện socket khác
// chỉ cần viết lại lớp này và giữ nguyên các phương thức public.
class TcpSocket {
public:
    static constexpr int kDefaultTimeoutMs = 15000;

    TcpSocket() = default;
    ~TcpSocket();
    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    // Kết nối tới host (tên miền hoặc địa chỉ IPv4). Ném NetworkError nếu thất bại.
    void connect(const std::string& host, std::uint16_t port, int timeoutMs = kDefaultTimeoutMs);

    // Gửi toàn bộ size byte.
    void sendAll(const char* data, std::size_t size);

    // Nhận tối đa size byte. Trả về 0 khi phía bên kia đã đóng kết nối.
    std::size_t receive(char* buffer, std::size_t size);

    // Báo cho phía bên kia biết đã gửi hết dữ liệu (gửi FIN).
    void shutdownSend();

    void close() noexcept;
    bool isOpen() const noexcept { return handle_ != INVALID_SOCKET; }

    // Địa chỉ IPv4 của phía bên kia, ví dụ "192.168.1.10".
    std::string peerAddress() const;

private:
    SOCKET handle_ = INVALID_SOCKET;
};

}  // namespace net

#endif  // FTPCLIENT_NET_TCPSOCKET_H
