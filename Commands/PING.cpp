#include "Server.hpp"

void Server::handlePing(Client& client, const std::vector<std::string>& params) {
    if (params.empty() || params[0].empty()) {
        sendReply(client.getFd(),
            ":ft_irc 409 " + client.getNickname() + " :No origin specified");
        return;
    }

    sendReply(client.getFd(), ":ft_irc PONG ft_irc :" + params[0]);
}