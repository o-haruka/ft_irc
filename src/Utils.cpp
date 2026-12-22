#include "Server.hpp"
#include <cctype>

namespace Utils
{
    // ASCII の英大文字のみを小文字に変換（CASEMAPPING=ascii 対応）
    std::string toLower(const std::string &str)
    {
        std::string result = str;
        for (std::size_t i = 0; i < result.size(); ++i)
        {
            result[i] = static_cast<char>(
                std::tolower(static_cast<unsigned char>(result[i]))
            );
        }
        return result;
    }

    // ============================================================
    // ヘルパー：パラメータをカンマ区切りで分割 ("#a,#b" -> ["#a", "#b"])
    // ============================================================
    std::vector<std::string> splitComma(const std::string& str) {
        std::vector<std::string> result;
        std::string::size_type start = 0;

        while (start <= str.size()) {
            std::string::size_type pos = str.find(',', start);
            if (pos == std::string::npos) {
                result.push_back(str.substr(start));
                break;
            }
            result.push_back(str.substr(start, pos - start));
            start = pos + 1;
        }
        return result;
    }
}
