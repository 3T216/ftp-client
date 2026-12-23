#include "ui/CommandParser.h"

#include <stdexcept>

namespace ui {

std::vector<std::string> splitCommandLine(const std::string& line) {
    std::vector<std::string> words;
    std::string current;
    bool inQuotes = false;
    bool hasWord = false;

    for (const char c : line) {
        if (c == '"') {
            inQuotes = !inQuotes;
            hasWord = true;
        } else if (!inQuotes && (c == ' ' || c == '\t')) {
            if (hasWord) {
                words.push_back(current);
                current.clear();
                hasWord = false;
            }
        } else {
            current += c;
            hasWord = true;
        }
    }
    if (inQuotes) {
        throw std::invalid_argument("Thiếu dấu nháy kép đóng");
    }
    if (hasWord) {
        words.push_back(current);
    }
    return words;
}

}  // namespace ui
