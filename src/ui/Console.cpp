#include "ui/Console.h"

#include <windows.h>

#include <iostream>

namespace ui {
namespace {

std::string toUtf8(const std::wstring& text) {
    if (text.empty()) {
        return std::string();
    }
    const int length = static_cast<int>(text.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), length, &result[0], size, nullptr, nullptr);
    return result;
}

std::optional<std::string> readFromStream() {
    std::string line;
    if (!std::getline(std::cin, line)) {
        return std::nullopt;
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return line;
}

// std::cin không đọc đúng tiếng Việt gõ từ console nên phải dùng ReadConsoleW.
std::optional<std::string> readFromConsole(HANDLE input) {
    constexpr wchar_t kCtrlZ = 0x1A;
    std::wstring line;
    wchar_t chunk[512];
    do {
        DWORD count = 0;
        if (!ReadConsoleW(input, chunk, 512, &count, nullptr) || count == 0) {
            return std::nullopt;
        }
        line.append(chunk, count);
    } while (line.back() != L'\n');

    if (line[0] == kCtrlZ) {
        return std::nullopt;
    }
    while (!line.empty() && (line.back() == L'\n' || line.back() == L'\r')) {
        line.pop_back();
    }
    return toUtf8(line);
}

}  // namespace

Console::Console() : originalOutputCodePage_(GetConsoleOutputCP()) {
    SetConsoleOutputCP(CP_UTF8);
}

Console::~Console() {
    if (originalOutputCodePage_ != 0) {
        SetConsoleOutputCP(originalOutputCodePage_);
    }
}

std::optional<std::string> Console::readLine(const std::string& prompt) {
    std::cout << prompt << std::flush;
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    return GetConsoleMode(input, &mode) ? readFromConsole(input) : readFromStream();
}

std::optional<std::string> Console::readPassword(const std::string& prompt) {
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    const bool isConsole = GetConsoleMode(input, &mode) != 0;
    if (isConsole) {
        SetConsoleMode(input, mode & ~static_cast<DWORD>(ENABLE_ECHO_INPUT));
    }
    const std::optional<std::string> password = readLine(prompt);
    if (isConsole) {
        SetConsoleMode(input, mode);
    }
    std::cout << '\n';
    return password;
}

}  // namespace ui
