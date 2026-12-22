#include "Server.hpp"
#include "Commands.hpp"

namespace Commands{
    void ping(Server &server, Client& client, const std::vector<std::string>& params) {
        std::string target = client.getNickname().empty() ? "*" : client.getNickname();

        if (params.empty() ){
            server.sendReply(client.getFd(),
                ":ft_irc 461 " + target + " PING :Not enough parameters");
            return;
        }

        if (params.empty() || params[0].empty()) {
            server.sendReply(client.getFd(),
                ":ft_irc 409 " + target + " :No origin specified");
            return;
        }

        server.sendReply(client.getFd(), ":ft_irc PONG ft_irc :" + params[0]);
    }
}
