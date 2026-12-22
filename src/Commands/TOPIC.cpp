#include "Server.hpp"
#include "Utils.hpp"
#include "Commands.hpp"

// 書式
// コマンド: TOPIC
// パラメータ: <channel> [<topic>]
namespace Commands{
    void topic(Server &server, Client &client, const std::vector<std::string> &params)
{
    int fd = client.getFd();

    // 1. 引数チェック（<channel> が必須）
    if(params.empty()) {
        server.sendReply(fd, ":ft_irc 461 " + client.getNickname() + " TOPIC :Not enough parameters");
        return;
    }

    // 2. チャンネル存在チェック（キーは小文字に統一して検索）
    const std::string &channelName = params[0];
    Channel *channelFound = server.findChannel(channelName);

    if (channelFound == NULL) {
        server.sendReply(
            client.getFd(),
            ":ft_irc 403 " + client.getNickname()
            + " " + channelName + " :No such channel"
        );
        return ;
    }

    Channel &channel = *channelFound;

    // 3. 実行者がそのチャンネルに参加しているかチェック
    if(!channel.hasMember(fd)){
        server.sendReply(
			fd, ":ft_irc 442 " + client.getNickname() + " " + channel.getName() + " :You're not on that channel");
		return ;
    }

    // 4. 第2引数がない場合：現在のトピックを閲覧
    if(params.size() == 1){
        if(channel.getTopic().empty())
            server.sendReply(fd, ":ft_irc 331 " + client.getNickname() + " " + channel.getName() + " :No topic is set");
        else
            server.sendReply(fd, ":ft_irc 332 " + client.getNickname() + " " + channel.getName() + " :" + channel.getTopic());
        return;
    }

    //第2引数がある場合：保護モード (+t) の権限チェック
    if (channel.isTopicRestricted() && !channel.isOperator(fd))
	{
		server.sendReply(fd, ":ft_irc 482 " + client.getNickname() + " " + channel.getName() + " :You're not channel operator");
		return ;
	}

    // 6. トピックを更新（空文字なら消去）し、本人を含む全員へ配信
    const std::string &newTopic = params[1];
    channel.setTopic(newTopic);

    std::string topicMsg =  ":" + client.getPrefix()
		                    + " TOPIC " + channel.getName()
		                    + " :" + newTopic;
    server.broadcastToChannel(channel, topicMsg);
    }
}
