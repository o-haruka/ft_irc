#include "Message.hpp"

// ============================================================
// TEST //コメント外して、
//`c++ Message.cpp -o msg`コンパイル
//`./msg`
//で実行できます。
// ============================================================
#include <iostream>
// void printMessage(const Message& msg){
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
//     std::string raw_data1 = "USER haruka 0 * :Haruka Omura\r\n";
//     std::cout << "【Test 1】 " << raw_data1;
//     Message msg1(raw_data1);
//     printMessage(msg1);

//     // テストケース2：Prefixが含まれるコマンド（JOINなど）
//     std::string raw_data2 = ":haruka!user@localhost JOIN :#42tokyo\r\n";
//     std::cout << "【Test 2】 " << raw_data2;
//     Message msg2(raw_data2);
//     printMessage(msg2);

//     // テストケース3：区切りスペースが連続する場合
//     std::string raw_data3 = "NICK   alice\r\n";
//     std::cout << "【Test 3】 " << raw_data3;
//     Message msg3(raw_data3);
//     printMessage(msg3);
// }

// ============================================================
// 1. Constructor / Destructor
// ============================================================
//例 raw_line = ":alice PRIVMSG #42 :Hi all\r\n"
Message::Message(const std::string& raw_line) {
    std::string data = raw_line;

    removeCrlf(data);
    parsePrefix(data);
    parseCommand(data);
    parseParams(data);
}

Message::~Message() {}

// ============================================================
// 2. Getters
// ============================================================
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
// 3. Private Parsing Helpers
// ============================================================
//* 1. \r\nを削除
//data = ":alice PRIVMSG #42 :Hi all\r\n"
//↓
//data = ":alice PRIVMSG #42 :Hi all"

//find_first_of("\r\n")：文字列の中から「\r または \n のどちらかが最初に出てくる位置」を探す。
//❌find("\r\n") だと \n だけの文字列（nc など）を消せない
//⭕️find_first_of("\r\n") なら \r\n でも \n 単体でも一発で改行以降をすべて消せるため安全。

void Message::removeCrlf(std::string& data){
    size_t pos = data.find_first_of("\r\n"); //!finf_first_of()確認
    if(pos != std::string::npos)
        data.erase(pos);
}

//* 2. 特別ルール：先頭が ':' なら、それは Prefix (送信元情報)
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
void Message::parsePrefix(std::string& data){
    if(data.empty() || data[0] != ':')
        return;

    size_t pos_space = data.find(' ');
    if(pos_space != std::string::npos){
        _prefix = data.substr(1, pos_space - 1); //!なぜ-1??
        data.erase(0, pos_space + 1);
    }else{
        //末尾にスペースがない不正な行の時
        //!elseわからん
        _prefix = data.substr(1);
        data.clear();
    }
}

//* 3. Command の抽出 (最初のスペースまで)
//PRIVMSG #42 :Hi all
//↓
//#42 :Hi all
//(_command = "PRIVMSG")
void Message::parseCommand(std::string& data){
    while(!data.empty() && data[0] == ' ') //RFC 1459→スペースは連続してもよい
        data.erase(0, 1);

    if(data.empty())
        return;

    size_t pos_space = data.find(' ');
    if(pos_space != std::string::npos){
        _command = data.substr(0, pos_space);
        data.erase(0, pos_space + 1);
    } else {
        //!elseわからん
        _command = data; //QUIT のように引数が無いコマンド
        data.clear();
    }
}

//* 4. パラメータ (Params) の抽出をループで繰り返す
// #42 :Hi all
//↓
// :Hi all
// (_params = ["#42"])
//↓
// Hi all
// (_params = ["#42", "Hi all"])
void Message::parseParams(std::string& data) {
    while(!data.empty()){
        // 余分なスペースが連続していたら読み飛ばす
        while(!data.empty() && data[0] == ' ')
            data.erase(0, 1);
        
        if (data.empty())
            break;
    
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
}
