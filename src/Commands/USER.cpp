#include "Server.hpp"
#include "Commands.hpp"

// ユーザー情報設定
// フォーマット: USER <username> 0 * :<realname>
// 主なエラー:
//   ERR_NEEDMOREPARAMS (461)
//   ERR_ALREADYREGISTERED (462)
namespace Commands {
    void user(Server &server, Client& client, const std::vector<std::string>& params) {
        // 1. 登録済みチェック -> 462
        if (client.isRegistered()) {
            server.sendNumericReply(client, "462", ":You may not reregister");
            return;
        }
        
        // 2. 引数不足・username 空文字チェック -> 461
        if(params.size() < 4 || params[0].empty()){
            server.sendNumericReply(client, "461", "USER :Not enough parameters");
            return;
        }

        // 3. username と realname を保存して登録判定へ（第2・第3引数は無視）
        client.setUsername(params[0]);
        client.setRealname(params[3]);
        server.tryRegister(client);
    }
}
