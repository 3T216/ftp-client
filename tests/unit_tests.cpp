// Kiểm thử đơn vị cho phần phân tích phản hồi FTP và dòng lệnh (không cần mạng).
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "ftp/FtpReply.h"
#include "ui/CommandParser.h"

namespace {

int failures = 0;

void check(bool condition, const std::string& name) {
    std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << '\n';
    if (!condition) {
        ++failures;
    }
}

template <typename Exception>
bool throws(const std::function<void()>& action) {
    try {
        action();
    } catch (const Exception&) {
        return true;
    }
    return false;
}

ftp::FtpReply reply(int code, const std::string& line) {
    return ftp::FtpReply{code, {line}};
}

void testReplyCode() {
    check(ftp::parseReplyCode("220 Ready") == 220, "reply code: single line");
    check(ftp::parseReplyCode("220-Welcome") == 220, "reply code: multi-line start");
    check(ftp::parseReplyCode("226") == 226, "reply code: no text");
    check(ftp::parseReplyCode("") == 0, "reply code: empty line");
    check(ftp::parseReplyCode("22x Bad") == 0, "reply code: not a number");
    check(ftp::parseReplyCode("2200 Bad") == 0, "reply code: four digits");
    check(ftp::parseReplyCode("920 Bad") == 0, "reply code: first digit out of range");
}

void testPassivePort() {
    const auto port = [](const std::string& line) { return ftp::parsePassivePort(reply(227, line)); };
    check(port("227 Entering Passive Mode (192,168,1,2,19,137).") == 5001, "pasv: standard format");
    check(port("227 Entering Passive Mode 10,0,0,1,4,1") == 1025, "pasv: without parentheses");
    check(port("227 Mode 2 (127,0,0,1,255,255)") == 65535, "pasv: other number before address");
    for (const char* bad : {"227 Entering Passive Mode", "227 (1,2,3,4,5)", "227 (1,2,3,4,256,1)",
                            "227 (1,2,3,4,0,0)"}) {
        check(throws<ftp::ProtocolError>([&] { port(bad); }), std::string("pasv: rejects ") + bad);
    }
}

void testQuotedPath() {
    check(ftp::parseQuotedPath(reply(257, "257 \"/home/user\" is current directory")) == "/home/user",
          "pwd: simple path");
    check(ftp::parseQuotedPath(reply(257, "257 \"/a \"\"b\"\" c\" created")) == "/a \"b\" c",
          "pwd: doubled quotes");
    check(throws<ftp::ProtocolError>([] { ftp::parseQuotedPath(reply(257, "257 no path")); }),
          "pwd: missing path");
    check(throws<ftp::ProtocolError>([] { ftp::parseQuotedPath(reply(257, "257 \"/open")); }),
          "pwd: unterminated path");
}

void testCommandLine() {
    using Words = std::vector<std::string>;
    check(ui::splitCommandLine("  cd   docs\t") == Words({"cd", "docs"}), "command line: extra spaces");
    check(ui::splitCommandLine("put \"C:\\My Files\\a b.txt\" c.txt") ==
              Words({"put", "C:\\My Files\\a b.txt", "c.txt"}),
          "command line: quoted path");
    check(ui::splitCommandLine("   ").empty(), "command line: blank");
    check(throws<std::invalid_argument>([] { ui::splitCommandLine("cd \"abc"); }),
          "command line: missing closing quote");
}

}  // namespace

int main() {
    testReplyCode();
    testPassivePort();
    testQuotedPath();
    testCommandLine();
    std::cout << (failures == 0 ? "All tests passed\n" : std::to_string(failures) + " test(s) failed\n");
    return failures == 0 ? 0 : 1;
}
