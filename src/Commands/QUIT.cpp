#include "Server.hpp"
#include "Commands.hpp"

// QUIT [ <Quit Message> ]

namespace Commands {
    void quit(Server &server, Client& client, const std::vector<std::string>& params)
    {
        std::string reason = params.empty() ? "" : params[0];
        std::string quitMsg = "Quit: " + reason;

        // TODO: Channel 実装後、同じチャンネルにいる他メンバーへ
        //       ":" + client.getPrefix() + " QUIT :" + quitMsg
        //       を重複なく（1人1回だけ）配信する

        std::string who = client.getNickname().empty() ? "*" : client.getNickname();
        server.sendReply(
            client.getFd(),
            "ERROR :Closing Link: " + who + " (" + quitMsg + ")"
        );
        client.setDisconnecting(true);
    }
}
