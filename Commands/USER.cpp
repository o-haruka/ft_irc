#include "Server.hpp"

//ユーザー情報設定
//USER <username> <hostname> <servername> :<realname> の4引数が必要なので、params.size() < 4 なら 461 を返す
void Server::handleUser(Client& client, const std::vector<std::string>& params) {
    if (client.isRegistered()) {
        sendReply(client.getFd(),
            ":ft_irc 462 " + client.getNickname() + " :You may not reregister");
        return;
    }

    if(params.size() < 4){
        std::string target = client.getNickname().empty() ? "*" : client.getNickname();
        sendReply(
            client.getFd(),
            ":ft_irc 461 " + target + " USER :Not enough parameters"
        );
        return;
    }

    client.setUsername(params[0]);
    client.setRealname(params[3]);
    tryRegister(client);
}
