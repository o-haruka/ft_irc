#ifndef MESSAGE_HPP
#define MESSAGE_HPP

#include <string>
#include <vector>

class Message {
public:
    explicit Message(const std::string& raw_line);
    ~Message();

    // 情報の取得（ゲッター）
    const std::string&              getPrefix() const;
    const std::string&              getCommand() const;
    const std::vector<std::string>& getParams() const;

private:
    // パース結果を格納する3つの部品
    std::string              _prefix;
    std::string              _command;
    std::vector<std::string> _params;

    // パース処理の4ステップ（裏方メソッド）
    void removeCrlf(std::string& data);
    void parsePrefix(std::string& data);
    void parseCommand(std::string& data);
    void parseParams(std::string& data);
};

#endif
