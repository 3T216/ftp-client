#include "ftp/ControlConnection.h"

#include <stdexcept>

namespace ftp {
namespace {

constexpr std::size_t kMaxLineLength = 8192;
constexpr std::size_t kMaxReplyLines = 1000;
constexpr int kServiceNotAvailable = 421;

}  // namespace

void ControlConnection::open(const std::string& host, std::uint16_t port) {
    close();
    socket_.connect(host, port);
}

void ControlConnection::close() noexcept {
    socket_.close();
    buffer_.clear();
}

void ControlConnection::sendCommand(const std::string& verb, const std::string& argument) {
    // Ký tự xuống dòng trong tham số sẽ khiến máy chủ hiểu thành hai lệnh khác nhau.
    if (argument.find_first_of(std::string("\r\n\0", 3)) != std::string::npos) {
        throw std::invalid_argument("Tham số không được chứa ký tự xuống dòng");
    }
    const std::string command = argument.empty() ? verb : verb + " " + argument;
    log("---> " + (verb == "PASS" ? std::string("PASS ********") : command));

    const std::string data = command + "\r\n";
    try {
        socket_.sendAll(data.data(), data.size());
    } catch (const net::NetworkError&) {
        close();
        throw;
    }
}

FtpReply ControlConnection::readReply() {
    try {
        const FtpReply reply = readReplyLines();
        if (reply.code == kServiceNotAvailable) {
            close();
        }
        return reply;
    } catch (const std::exception&) {
        // Không còn biết phản hồi kế tiếp thuộc lệnh nào nên không thể dùng tiếp kết nối.
        close();
        throw;
    }
}

FtpReply ControlConnection::execute(const std::string& verb, const std::string& argument) {
    sendCommand(verb, argument);
    return readReply();
}

FtpReply ControlConnection::readReplyLines() {
    FtpReply reply;
    std::string line = readLine();
    reply.code = parseReplyCode(line);
    if (reply.code == 0) {
        throw ProtocolError("Phản hồi không đúng định dạng FTP: " + line);
    }
    const bool isMultiLine = line.size() > 3 && line[3] == '-';
    const std::string endMark = line.substr(0, 3) + " ";
    reply.lines.push_back(line);

    // Phản hồi nhiều dòng bắt đầu bằng "xyz-" và kết thúc ở dòng bắt đầu bằng "xyz ".
    while (isMultiLine) {
        line = readLine();
        reply.lines.push_back(line);
        if (line.compare(0, endMark.size(), endMark) == 0) {
            break;
        }
        if (reply.lines.size() > kMaxReplyLines) {
            throw ProtocolError("Phản hồi của máy chủ quá dài");
        }
    }
    return reply;
}

std::string ControlConnection::readLine() {
    std::size_t end = buffer_.find('\n');
    while (end == std::string::npos) {
        if (buffer_.size() > kMaxLineLength) {
            throw ProtocolError("Dòng phản hồi của máy chủ quá dài");
        }
        char chunk[1024];
        const std::size_t received = socket_.receive(chunk, sizeof(chunk));
        if (received == 0) {
            throw net::NetworkError("Máy chủ đã đóng kết nối");
        }
        buffer_.append(chunk, received);
        end = buffer_.find('\n');
    }

    std::string line = buffer_.substr(0, end);
    buffer_.erase(0, end + 1);
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    log(line);
    return line;
}

void ControlConnection::log(const std::string& line) const {
    if (logger_) {
        logger_(line);
    }
}

}  // namespace ftp
