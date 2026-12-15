#include "Server.hpp"
#include "Channel.hpp"
#include <iostream>

/*
IRC プロトコルにおけるJOINの基本構文
JOIN <channel> [<key>]

*/

/*
1. 引数の存在確認
2. チャンネル名の検証

*/

static bool isValidChannelName(const std::string &name)
{
	if (name.size() < 2 || name.size() > 50)
		return false;
	if (name[0] != '#')
		return false;
	
	for (std::size_t i = 1; i < name.size(); ++i)
	{
		if (name[i] == ' ' 	||
			name[i] == ',' 	||
			name[i] == '\a'	||
			name[i] == '\r' ||
			name[i] == '\n' ||
			name[i] == '\0'
		)
		return false;
	}
	return true;
}


void Server::handleJoin(Client &client, const std::vector<std::string> &params)
{
	(void)client;

	// 1. 引数の存在確認
	if (params.empty())
	{
		sendReply(client.getFd(),
				":ft_irc 461 " + client.getNickname()
				+ " JOIN :Not enough parameters"
			);
		return ;
	}

	// 2. チャンネル名の取得
	const std::string &channelName = params[0];

	if (!isValidChannelName(channelName))
	{
		sendReply(client.getFd(),
				":ft_irc 476 " + client.getNickname()
				+ " " + channelName + " :Bad channel Mask"
			);
		return ;
	}

	int fd = client.getFd();

	// 3. チャンネルの検索
	std::map<std::string, Channel>::iterator it;
	it = _channels.find(channelName);

	// 新規チャンネルの場合
	if (it == _channels.end())
	{
		Channel channel(channelName);

		channel.addMember(fd);
		channel.addOperator(fd);

		std::pair<std::string, Channel> entry(channelName, channel);

		it = _channels.insert(entry).first;

		std::cout << "[JOIN] Created channel: "
				  << channelName << std::endl;
	}
	else
	{
		Channel &channel = it->second;

		if (channel.hasMember(fd))
		{
			std::cout << "[JOIN] Already a member"
					  << std::endl;
			return ;
		}
		channel.addMember(fd);
	}


	// DEBUG 
	// map内部のChannelオブジェクトを取得
	Channel &channel = it->second;

	// 5. JOIN通知の生成
    std::string message =
        ":" + client.getNickname()
        + "!" + client.getUsername()
        + "@" + client.getHostname()
        + " JOIN " + channel.getName();

    // 6. チャンネルの全メンバーにJOIN通知を配信
	broadcastToChannel(channel, message);

	std::cout << "[Channel] Name: "
			  << channel.getName() << std::endl;
	
	std::cout << "[Channel] Members: "
			  << channel.memberCount() << std::endl;

	std::cout << "[Server] Total channels: "
			  << _channels.size() << std::endl;

	std::cout << "[Channel] fd: " << fd
			  << " Operator: "
			  << (channel.isOperator(fd) ? "YES" : "NO")
			  << std::endl;
}	