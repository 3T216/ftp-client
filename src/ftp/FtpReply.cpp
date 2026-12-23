#include "ftp/FtpReply.h"

#include <array>
#include <cstdio>

namespace ftp {
namespace {

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

}  // namespace

int parseReplyCode(const std::string& line) {
    if (line.size() < 3 || line[0] < '1' || line[0] > '5' || !isDigit(line[1]) || !isDigit(line[2])) {
        return 0;
    }
    if (line.size() > 3 && line[3] != ' ' && line[3] != '-') {
        return 0;
    }
    return (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
}

std::uint16_t parsePassivePort(const FtpReply& reply) {
    // RFC 1123 (4.1.2.6): không được giả định có dấu ngoặc, phải dò tìm chữ số sau mã 227.
    const std::string text = reply.lastLine();
    for (std::size_t i = 4; i < text.size(); ++i) {
        if (!isDigit(text[i]) || isDigit(text[i - 1])) {
            continue;
        }
        std::array<unsigned, 6> n{};
        if (std::sscanf(text.c_str() + i, "%3u,%3u,%3u,%3u,%3u,%3u",
                        &n[0], &n[1], &n[2], &n[3], &n[4], &n[5]) != 6) {
            continue;
        }
        const unsigned port = n[4] * 256 + n[5];
        if (n[4] > 255 || n[5] > 255 || port == 0) {
            break;
        }
        return static_cast<std::uint16_t>(port);
    }
    throw ProtocolError("Phản hồi PASV không hợp lệ: " + text);
}

std::string parseQuotedPath(const FtpReply& reply) {
    const std::string text = reply.lastLine();
    const std::size_t open = text.find('"');
    if (open != std::string::npos) {
        std::string path;
        for (std::size_t i = open + 1; i < text.size(); ++i) {
            if (text[i] != '"') {
                path += text[i];
            } else if (i + 1 < text.size() && text[i + 1] == '"') {
                path += '"';
                ++i;
            } else {
                return path;
            }
        }
    }
    throw ProtocolError("Phản hồi không chứa đường dẫn: " + text);
}

}  // namespace ftp
