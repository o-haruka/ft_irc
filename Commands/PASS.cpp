#include "Server.hpp"


//パスワード認証
//フォーマット `PASS <password>`
//引数がなければError処理 → 464 ERR_PASSWDMISMATCH（パスワード不一致）
//① すでに登録済みか（462）→ ② 引数が足りているか（461）→ ③ Server が持つ password_ と一致するか（不一致なら 464）

void Server::handlePass(Client& client, const std::vector<std::string>& params) {
    if(client.isRegistered()){
        sendReply(
            client.getFd(),
            ":ft_irc 462 " + client.getNickname() + " :You may not reregister" //ERR_ALREADYREGISTERED (462)
        );
        return;
    }

    if(params.empty()){
        sendReply(
            client.getFd(),
            ":ft_irc 461 * PASS :Not enough parameters" //ERR_NEEDMOREPARAMS (461) 
        );
        return;
    }

    //登録前であれば、後から来た PASS の結果で前の結果を毎回上書きする
    if(params[0] == _password) {
        client.setAuthenticated(true); //passが合っているサインをつける→Clientクラスauthenticated_ = true
        tryRegister(client);
    } else {
        client.setAuthenticated(false);  //passが間違っているサインをつける→Clientクラスauthenticated_ = false
        sendReply(
            client.getFd(),
            ":ft_irc 464 * :Password incorrect"
        );
    }
}
