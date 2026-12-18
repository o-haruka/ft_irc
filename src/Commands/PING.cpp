#include "Server.hpp"

void Server::handlePing(Client& client, const std::vector<std::string>& params) {
    std::string target = client.getNickname().empty() ? "*" : client.getNickname();

    if (params.empty() ){
        sendReply(client.getFd(),
            ":ft_irc 461 " + target + " PING :Not enough parameters");
        return;
    }

    if (params.empty() || params[0].empty()) {
        sendReply(client.getFd(),
            ":ft_irc 409 " + target + " :No origin specified");
        return;
    }

    sendReply(client.getFd(), ":ft_irc PONG ft_irc :" + params[0]);
}
