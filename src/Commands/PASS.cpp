#include "Server.hpp"
#include "Commands.hpp"

//パスワード認証
//フォーマット `PASS <password>`
//① すでに登録済みか（462）→ ② 引数が足りているか（461）→ ③ Server が持つ password_ と一致するか（不一致なら 464）
namespace Commands {
    void pass(Server &server, Client& client, const std::vector<std::string>& params) {
        //すでに登録されている
        if(client.isRegistered()){
            server.sendNumericReply(client, "462", ":You may not reregister");
            return;
        }

        if(params.empty()){
            server.sendNumericReply(client, "461", "PASS :Not enough parameters");
            return;
        }

        // 登録前であれば、後から来た PASS の結果で前の結果を毎回上書きする
        // passが合っているサインをつける→Clientクラスauthenticated_ = true
        client.setAuthenticated(server.verifyPassword(params[0]));
    }
}
