#include "Server.hpp"

//ニックネーム設定
//フォーマット `PASS <nickname>`
//? クラシックな仕様では最大9文字。
//主なエラー:
// ERR_NONICKNAMEGIVEN (431)
// ERR_ERRONEUSNICKNAME (432)
// ERR_NICKNAMEINUSE (433)
// ERR_NICKCOLLISION (436)
// * NICK は 登録完了後でもいつでも名前を変更できる コマンドなので、先頭で登録済みチェックをして弾いてはいけない。
void Server::handleNick(Client& client, const std::vector<std::string>& params){
    if(params.empty() || params[0].empty()){
        std::string target = client.getNickname().empty() ? "*" : client.getNickname();
        sendReply(client.getFd(),
            ":ft_irc 431 " + target + " :No nickname given");
        return;
    }

    const std::string &new_nick = params[0];

    // 他のクライアントとニックネームが重複していないかチェック
    for (std::map<int, Client>::const_iterator it = _clients.begin(); it != _clients.end(); ++it){
        if(it->first != client.getFd() && it->second.getNickname() == new_nick){
            std::string target = client.getNickname().empty() ? "*" : client.getNickname();
            sendReply(
                client.getFd(),
                ":ft_irc 433 " + target + " " + new_nick + " :Nickname is already in use"
            );
            return;
        }
    }

    client.setNickname(new_nick);
    tryRegister(client);
}