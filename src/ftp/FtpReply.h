#ifndef FTPCLIENT_FTP_FTPREPLY_H
#define FTPCLIENT_FTP_FTPREPLY_H

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace ftp {

// Phản hồi của máy chủ FTP: mã 3 chữ số và một hoặc nhiều dòng văn bản (RFC 959, mục 4.2).
struct FtpReply {
    int code = 0;
    std::vector<std::string> lines;  // Nguyên văn từng dòng, đã bỏ CRLF.

    bool isPreliminary() const { return code / 100 == 1; }  // 1yz: đang thực hiện
    bool isSuccess() const { return code / 100 == 2; }      // 2yz: hoàn thành
    bool isIntermediate() const { return code / 100 == 3; } // 3yz: cần thêm thông tin

    // Dòng cuối cùng, dùng để hiển thị cho người dùng.
    std::string lastLine() const { return lines.empty() ? std::string() : lines.back(); }
};

// Máy chủ trả lời sai định dạng quy định trong RFC 959.
class ProtocolError : public std::runtime_error {
public:
    explicit ProtocolError(const std::string& message) : std::runtime_error(message) {}
};

// Máy chủ hiểu lệnh nhưng từ chối thực hiện (mã 4yz, 5yz).
class ReplyError : public std::runtime_error {
public:
    explicit ReplyError(const FtpReply& reply)
        : std::runtime_error("Máy chủ từ chối: " + reply.lastLine()), code_(reply.code) {}
    int code() const { return code_; }

private:
    int code_;
};

// Trả về mã 3 chữ số ở đầu dòng, hoặc 0 nếu dòng không bắt đầu bằng mã hợp lệ.
int parseReplyCode(const std::string& line);

// Lấy cổng dữ liệu từ phản hồi 227 dạng "(h1,h2,h3,h4,p1,p2)": cổng = p1 * 256 + p2.
std::uint16_t parsePassivePort(const FtpReply& reply);

// Lấy đường dẫn trong cặp nháy kép của phản hồi 257. Dấu "" bên trong nghĩa là một dấu ".
std::string parseQuotedPath(const FtpReply& reply);

}  // namespace ftp

#endif  // FTPCLIENT_FTP_FTPREPLY_H
