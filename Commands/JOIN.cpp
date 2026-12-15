#include "Server.hpp"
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
	
	std::cout << "JOIN " << params[0] << std::endl;
}	