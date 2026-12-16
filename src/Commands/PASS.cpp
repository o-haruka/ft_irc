#include "Server.hpp"


//パスワード認証
//フォーマット `PASS <password>`
//① すでに登録済みか（462）→ ② 引数が足りているか（461）→ ③ Server が持つ password_ と一致するか（不一致なら 464）

void Server::handlePass(Client& client, const std::vector<std::string>& params) {
    //すでに登録されている
    if(client.isRegistered()){
        sendNumericReply(client, "462", ":You may not reregister");
        return;
    }

    if(params.empty()){
        sendNumericReply(client, "461", "PASS :Not enough parameters");
        return;
    }

    // 登録前であれば、後から来た PASS の結果で前の結果を毎回上書きする
    // passが合っているサインをつける→Clientクラスauthenticated_ = true
    client.setAuthenticated(params[0] == _password);
}
