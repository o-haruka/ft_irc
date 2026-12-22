#include "Server.hpp"
#include "Utils.hpp"

// 書式
// コマンド: TOPIC
// パラメータ: <channel> [<topic>]

void Server::handleTopic(Client &client, const std::vector<std::string> &params)
{
    int fd = client.getFd();

    // 1. 引数チェック（<channel> が必須）
    if(params.empty()) {
        sendReply(fd, ":ft_irc 461 " + client.getNickname() + " TOPIC :Not enough parameters");
        return;
    }

    // 2. チャンネル存在チェック（キーは小文字に統一して検索）
    const std::string &channelName = params[0];
    const std::string channelKey = Utils::toLower(channelName);

    std::map<std::string, Channel>::iterator it = _channels.find(channelKey);
    if(it == _channels.end()){
        sendReply(fd, ":ft_irc 403 " + client.getNickname() + " " + channelName + " :No such channel");
        return;
    }

    Channel &channel = it->second;

    // 3. 実行者がそのチャンネルに参加しているかチェック
    if(!channel.hasMember(fd)){
        sendReply(
			fd, ":ft_irc 442 " + client.getNickname() + " " + channel.getName() + " :You're not on that channel");
		return ;
    }

    // 4. 第2引数がない場合：現在のトピックを閲覧
    if(params.size() == 1){
        if(channel.getTopic().empty())
            sendReply(fd, ":ft_irc 331 " + client.getNickname() + " " + channel.getName() + " :No topic is set");
        else
            sendReply(fd, ":ft_irc 332 " + client.getNickname() + " " + channel.getName() + " :" + channel.getTopic());
        return;
    }

    //第2引数がある場合：保護モード (+t) の権限チェック
    if (channel.isTopicRestricted() && !channel.isOperator(fd))
	{
		sendReply(fd, ":ft_irc 482 " + client.getNickname() + " " + channel.getName() + " :You're not channel operator");
		return ;
	}

    // 6. トピックを更新（空文字なら消去）し、本人を含む全員へ配信
    const std::string &newTopic = params[1];
    channel.setTopic(newTopic);

    std::string topicMsg =  ":" + client.getPrefix()
		                    + " TOPIC " + channel.getName()
		                    + " :" + newTopic;
    broadcastToChannel(channel, topicMsg);
}
