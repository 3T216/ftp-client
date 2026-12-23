#include "net/TcpSocket.h"

#include <ws2tcpip.h>

#include <algorithm>
#include <memory>
#include <utility>

namespace net {
namespace {

std::string describeError(int code) {
    switch (code) {
        case WSAETIMEDOUT:
            return "quá thời gian chờ";
        case WSAECONNREFUSED:
            return "máy chủ từ chối kết nối";
        case WSAECONNRESET:
        case WSAECONNABORTED:
            return "kết nối bị ngắt";
        case WSAEHOSTUNREACH:
        case WSAENETUNREACH:
            return "không tới được máy chủ";
        case WSAHOST_NOT_FOUND:
        case WSANO_DATA:
            return "không tìm thấy tên máy chủ";
        default:
            return "mã lỗi Winsock " + std::to_string(code);
    }
}

[[noreturn]] void throwError(const std::string& action, int code) {
    throw NetworkError(action + ": " + describeError(code));
}

// Chờ connect() không chặn hoàn tất. Trả về 0 nếu thành công, ngược lại là mã lỗi.
int waitForConnect(SOCKET handle, int timeoutMs) {
    fd_set writable;
    fd_set failed;
    FD_ZERO(&writable);
    FD_ZERO(&failed);
    FD_SET(handle, &writable);
    FD_SET(handle, &failed);
    timeval timeout{timeoutMs / 1000, (timeoutMs % 1000) * 1000};

    const int ready = select(0, nullptr, &writable, &failed, &timeout);
    if (ready == 0) {
        return WSAETIMEDOUT;
    }
    if (ready == SOCKET_ERROR) {
        return WSAGetLastError();
    }

    int error = 0;
    int length = sizeof(error);
    getsockopt(handle, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length);
    return error;
}

int tryConnect(SOCKET handle, const addrinfo& address, int timeoutMs) {
    u_long nonBlocking = 1;
    ioctlsocket(handle, FIONBIO, &nonBlocking);

    int error = 0;
    if (::connect(handle, address.ai_addr, static_cast<int>(address.ai_addrlen)) == SOCKET_ERROR) {
        error = WSAGetLastError();
        if (error == WSAEWOULDBLOCK) {
            error = waitForConnect(handle, timeoutMs);
        }
    }

    nonBlocking = 0;
    ioctlsocket(handle, FIONBIO, &nonBlocking);
    return error;
}

}  // namespace

WinsockSession::WinsockSession() {
    WSADATA data;
    const int error = WSAStartup(MAKEWORD(2, 2), &data);
    if (error != 0) {
        throwError("Không khởi tạo được Winsock", error);
    }
}

WinsockSession::~WinsockSession() {
    WSACleanup();
}

TcpSocket::~TcpSocket() {
    close();
}

TcpSocket::TcpSocket(TcpSocket&& other) noexcept
    : handle_(std::exchange(other.handle_, INVALID_SOCKET)) {}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = std::exchange(other.handle_, INVALID_SOCKET);
    }
    return *this;
}

void TcpSocket::connect(const std::string& host, std::uint16_t port, int timeoutMs) {
    close();

    addrinfo hints{};
    hints.ai_family = AF_INET;  // Lệnh PASV chỉ mô tả được địa chỉ IPv4.
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    const std::string action = "Không kết nối được tới " + host + ":" + std::to_string(port);
    addrinfo* found = nullptr;
    const int lookupError = getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found);
    if (lookupError != 0) {
        throwError(action, lookupError);
    }
    const std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> addresses(found, &freeaddrinfo);

    int lastError = WSAHOST_NOT_FOUND;
    for (const addrinfo* address = found; address != nullptr; address = address->ai_next) {
        handle_ = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (handle_ == INVALID_SOCKET) {
            lastError = WSAGetLastError();
            continue;
        }
        lastError = tryConnect(handle_, *address, timeoutMs);
        if (lastError == 0) {
            const DWORD timeout = static_cast<DWORD>(timeoutMs);
            const char* value = reinterpret_cast<const char*>(&timeout);
            setsockopt(handle_, SOL_SOCKET, SO_RCVTIMEO, value, sizeof(timeout));
            setsockopt(handle_, SOL_SOCKET, SO_SNDTIMEO, value, sizeof(timeout));
            return;
        }
        close();
    }
    throwError(action, lastError);
}

void TcpSocket::sendAll(const char* data, std::size_t size) {
    constexpr std::size_t kMaxChunk = 1 << 20;
    while (size > 0) {
        const int chunk = static_cast<int>(std::min(size, kMaxChunk));
        const int sent = ::send(handle_, data, chunk, 0);
        if (sent == SOCKET_ERROR) {
            throwError("Lỗi khi gửi dữ liệu", WSAGetLastError());
        }
        data += sent;
        size -= static_cast<std::size_t>(sent);
    }
}

std::size_t TcpSocket::receive(char* buffer, std::size_t size) {
    const int received = ::recv(handle_, buffer, static_cast<int>(size), 0);
    if (received == SOCKET_ERROR) {
        throwError("Lỗi khi nhận dữ liệu", WSAGetLastError());
    }
    return static_cast<std::size_t>(received);
}

void TcpSocket::shutdownSend() {
    if (::shutdown(handle_, SD_SEND) == SOCKET_ERROR) {
        throwError("Lỗi khi kết thúc gửi dữ liệu", WSAGetLastError());
    }
}

void TcpSocket::close() noexcept {
    if (handle_ != INVALID_SOCKET) {
        closesocket(handle_);
        handle_ = INVALID_SOCKET;
    }
}

std::string TcpSocket::peerAddress() const {
    sockaddr_in address{};
    int length = sizeof(address);
    if (getpeername(handle_, reinterpret_cast<sockaddr*>(&address), &length) == SOCKET_ERROR) {
        throwError("Không đọc được địa chỉ máy chủ", WSAGetLastError());
    }
    char text[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &address.sin_addr, text, sizeof(text));
    return text;
}

}  // namespace net
