#ifndef FTPCLIENT_UI_COMMANDPARSER_H
#define FTPCLIENT_UI_COMMANDPARSER_H

#include <string>
#include <vector>

namespace ui {

// Tách dòng lệnh thành các từ theo khoảng trắng. Phần nằm trong nháy kép được giữ nguyên,
// ví dụ: put "C:\Tai lieu\bao cao.txt" -> {put, C:\Tai lieu\bao cao.txt}.
// Ném std::invalid_argument nếu thiếu dấu nháy đóng.
std::vector<std::string> splitCommandLine(const std::string& line);

}  // namespace ui

#endif  // FTPCLIENT_UI_COMMANDPARSER_H
