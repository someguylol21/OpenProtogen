#pragma once
#include <string>
namespace Helper {
    static inline int ToInt(const std::string &s) {
        return strtol(s.c_str(), nullptr, 10);
    }

    static inline void Trim(std::string &s) {
        const char *ws = " \t\r\n";
        size_t start = s.find_first_not_of(ws);
        if (start == std::string::npos) {
            s.clear();
            return;
        }
        size_t end = s.find_last_not_of(ws);
        s = s.substr(start, end - start + 1);
    }
}