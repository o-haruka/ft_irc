#include "Message.hpp"
#include <cctype>

// ============================================================
// TEST //コメント外して、
//`c++ Message.cpp -o msg`コンパイル
//`./msg`
//で実行できます。
// ============================================================
// #include <iostream>
// void printMessage(const Message& msg){
//     std::cout << "Valid  : " << (msg.isValid() ? "true" : "false") << std::endl;

//     std::cout << "Prefix : [" << msg.getPrefix() << "]" << std::endl;
//     std::cout << "Command: [" << msg.getCommand() << "]" << std::endl;
    
//     std::vector<std::string> params = msg.getParams();
//     for (size_t i = 0; i < params.size(); ++i) {
//         std::cout << "Param[" << i << "]: [" << params[i] << "]" << std::endl;
//     }
//     std::cout << "-----------------------" << std::endl;
// }

// int main(){
//     // テストケース1：通常のUSERコマンド（Trailingあり）
//     std::string raw_data1 = "USER haruka 0 * :Haruka Omura";
//     std::cout << "【Test 1】 " << raw_data1 << std::endl;
//     Message msg1(raw_data1);
//     printMessage(msg1);

//     // テストケース2：Prefixが含まれるコマンド（JOINなど）
//     std::string raw_data2 = ":haruka!user@localhost JOIN :#42tokyo";
//     std::cout << "【Test 2】 " << raw_data2 << std::endl;
//     Message msg2(raw_data2);
//     printMessage(msg2);

//     // テストケース3：区切りスペースが連続する場合
//     std::string raw_data3 = "NICK   alice";
//     std::cout << "【Test 3】 " << raw_data3 << std::endl;
//     Message msg3(raw_data3);
//     printMessage(msg3);

//     // テストケース4：正常なCRLF
//     std::string raw_data5 = "NICK alice";
//     std::cout << "【Test 5】 Normal CRLF" << std::endl;
//     Message msg5(raw_data5);
//     printMessage(msg5);

//     // テストケース5：文字列途中にCRが存在する場合
//     std::string raw_data6 = "NICK alice\rJOIN #42\n";
//     std::cout << "【Test 6】 Embedded CR" << std::endl;
//     Message msg6(raw_data6);
//     printMessage(msg6);
// }

// ============================================================
// 1. Constructor / Destructor
// ============================================================
//例 raw_line = ":alice PRIVMSG #42 :Hi all"
Message::Message(const std::string& raw_line) : _isValid(false) {
    std::string data = raw_line;

    _isValid =  validateChars(data)
                && parsePrefix(data) 
                && parseCommand(data) 
                && parseParams(data);
}

Message::~Message() {}

// ============================================================
// 2. Getters
// ============================================================
bool Message::isValid() const {
    return _isValid;
}

const std::string& Message::getPrefix() const {
    return _prefix;
}

const std::string& Message::getCommand() const {
    return _command;
}

const std::vector<std::string>& Message::getParams() const {
    return _params;
}

// ============================================================
// 3. Private Validation Helpers
// ============================================================
// 禁止文字チェック（NUL, CR, LF はメッセージ全体で禁止）
bool Message::validateChars(const std::string& data) const {
    for (size_t i = 0; i < data.size(); ++i) {
        if (data[i] == '\0' || data[i] == '\r' || data[i] == '\n')
            return false;
    }
    return true;
}

// parseCommand helper
bool Message::isValidCommand(const std::string& cmd) const {
    if (cmd.empty())
        return false;

    // パターンA: ちょうど3桁の数字（例: "001", "433"）
    if (cmd.size() == 3
        && std::isdigit(static_cast<unsigned char>(cmd[0]))
        && std::isdigit(static_cast<unsigned char>(cmd[1]))
        && std::isdigit(static_cast<unsigned char>(cmd[2]))) {
        return true;
    }

    // パターンB: 1文字以上のASCII英字のみ（例: "NICK", "PRIVMSG"）
    // コマンドには小文字も許され、大文字・小文字を区別しない（case-insensitive）
    // Server::handleCommand() で大文字比較するため、parseCommand() で大文字に変換
    for (size_t i = 0; i < cmd.size(); ++i) {
        if (!std::isalpha(static_cast<unsigned char>(cmd[i])))
            return false;
    }
    return true;
}

// ============================================================
// 4. Private Parsing Helpers
// ============================================================
//* 1. \r\nの削除が終わっている状態
//data = ":alice PRIVMSG #42 :Hi all"

//* 2. 特別ルール：先頭が ':' なら、それは Prefix (送信元情報)
//✅ prefixフォーマット
//[ ":" prefix SPACE ]
// -----------------------------------
//data = ":alice PRIVMSG #42 :Hi all"
//↓
//data = "PRIVMSG #42 :Hi all"
//(_prefix = "alice")

//data.substr(1, space_pos - 1)：先頭の :（インデックス 0）を飛ばしてインデックス 1 から切り出す。

//data.substr(1);ってどういう意味？
//→substr(開始位置, 文字数) は、第2引数（文字数）を省略すると「開始位置から末尾まで全部」を切り取る

//clear()とerase()の違いは？
//clear()は全て消す
//erase()は指定範囲を消す(data.erase()（引数なし）でも全消しはできるが、意図を明確にするため関数を使い分けている)
//!⚠️ ft_ircでは不要かもしれないので、不要な場合は消しましょう〜〜
bool Message::parsePrefix(std::string& data){
    //① prefix の有無をチェックする
    if(data.empty() || data[0] != ':')
        return true; // prefixなしは正常なので true

    // ② ':' があるなら後ろに必ず <SPACE> が必要、':' 直後のスペースは禁止
    size_t pos_space = data.find(' ');
    if(pos_space == std::string::npos || pos_space == 1) //スペースない/スペースのindexが1
        return false;

    // ③ prefix を切り出す
    _prefix = data.substr(1, pos_space - 1);
    data.erase(0, pos_space + 1);

    //④ 後ろの <SPACE>（連続スペース含む）をすべて消費する
    while (!data.empty() && data[0] == ' ')
        data.erase(0, 1);
    return true;
}

//* 3. Command の抽出 (最初のスペースまで)
//✅ commandフォーマット
// <command> ::= <letter> { <letter> } | <number> <number> <number>
// (英字1文字以上の並び、または数字3文字)
// -----------------------------------
//PRIVMSG #42 :Hi all
//↓
//#42 :Hi all
//(_command = "PRIVMSG")
bool Message::parseCommand(std::string& data){
    // 空文字、または行頭スペースは構文エラー
    if (data.empty() || data[0] == ' ')
        return false;


    size_t pos_space = data.find(' ');
    if(pos_space != std::string::npos){
        _command = data.substr(0, pos_space);
        data.erase(0, pos_space);
    } else {
        _command = data; //QUIT のように引数が無いコマンド
        data.clear();
    }

    if(!isValidCommand(_command))
        return false;

    // コマンド名を大文字に統一
    for (size_t i = 0; i < _command.size(); ++i) {
        _command[i] = static_cast<char>(
            std::toupper(static_cast<unsigned char>(_command[i])));
    }

    return true;
}

//* 4. パラメータ (Params) の抽出をループで繰り返す
//✅ paramsフォーマット
//<params> ::= <SPACE> [ ':' <trailing> | <middle> <params> ]
//<SPACE> は1個以上の連続スペース。本文で「最大15個まで」と規定
// -----------------------------------
// #42 :Hi all
//↓
// :Hi all
// (_params = ["#42"])
//↓
// Hi all
// (_params = ["#42", "Hi all"])
bool Message::parseParams(std::string& data) {
    static const size_t MAX_PARAMS = 15;

    while(!data.empty()){
        // 余分なスペースが連続していたら読み飛ばす
        while(!data.empty() && data[0] == ' ')
            data.erase(0, 1);
        
        if (data.empty())
            break;

        // すでに15個ある状態で「16個目」が現れたら構文エラー
        if (_params.size() >= MAX_PARAMS)
            return false;
    
        // 先頭が ':' なら、残り全部を1つの引数（trailing）として終了
        if(data[0] == ':'){
            _params.push_back(data.substr(1));
            break;
        }

        // 通常のパラメータ(空白で区切る)
        size_t pos_space = data.find(' ');
        if(pos_space != std::string::npos){
            _params.push_back(data.substr(0, pos_space));
            data.erase(0, pos_space + 1);
        } else {
            _params.push_back(data);
            break;
        }
    }
    return true;
}
