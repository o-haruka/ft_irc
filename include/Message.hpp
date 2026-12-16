#ifndef MESSAGE_HPP
#define MESSAGE_HPP

#include <string>
#include <vector>

class Message {
public:
    explicit Message(const std::string& raw_line);
    ~Message();

    bool                            isValid() const;

    // 情報の取得（ゲッター）
    const std::string&              getPrefix() const;
    const std::string&              getCommand() const;
    const std::vector<std::string>& getParams() const;

private:
    bool                     _isValid;

    // パース結果を格納する3つの部品
    std::string              _prefix;
    std::string              _command;
    std::vector<std::string> _params;

    bool validateChars(const std::string& data) const;
    bool isValidCommand(const std::string& cmd) const;

    bool parsePrefix(std::string& data);
    bool parseCommand(std::string& data);
    bool parseParams(std::string& data);
};

#endif
