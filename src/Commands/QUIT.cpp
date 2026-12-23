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

        // // 1. 通知先のfd集合の取得
        // std::set<int> recipients = getSharedChannelMembers(client.getFd());

        // // 2. QUIT 通知メッセージの送信予約
        // std::string message = ":" + client.getPrefix() + " QUIT :" + quitMsg;
        // // 3. 各通知先にメッセージを送信予約
        // std::set<int>::const_iterator it;
        // for (it = recipients.begin(); it != recipients.end(); ++it)
        // {
        // 	sendReply(*it, message);
        // }

        server.broadcastQuit(client, quitMsg);
        // 4. 全チャンネルから退出
        server.removeClientFromChannels(client.getFd());
        // 5. 本人に接続終了を通知
        std::string who = client.getNickname().empty() ? "*" : client.getNickname();
        server.sendReply(
            client.getFd(),
            "ERROR :Closing Link: " + who + " (" + quitMsg + ")"
        );
        // 6. 切断予定の状態にする
        client.setDisconnecting(true);
    }
}
