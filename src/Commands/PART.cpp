
#include "Server.hpp"
#include <iostream> // for debugging
#include "Utils.hpp"

/*
PART <channel>{,<channel>}[<reason>]

入力はこんな：
PART #room
PART #room :Goodbye
PART #room,#42,#test :See you tomorrow


処理の流れ：
handlePart()

引数検証、カンマ分割

partChannel() -> チェンネル毎に実行

チャンネル検索

所属メンバーか確認

PART通知を全員に配信

メンバー・オペレータ権限削除

空チャンネルならmapから削除

*/

void Server::partChannel(Client &client, const std::string &channelName, const std::string &reason)
{
	int fd = client.getFd();

	const std::string channelKey = Utils::toLower(channelName);

	std::map<std::string, Channel>::iterator it;
	it = _channels.find(channelKey);

	if (it == _channels.end())
	{
		sendReply(fd,
				":ft_irc 403 " + client.getNickname()
				+ " " + channelName + " :No such channel"
		);
		return ;
	}

	Channel &channel = it->second;

	// 3. 所属メンバーか確認
	if (!channel.hasMember(fd))
	{
		sendReply(
			fd,
			":ft_irc 442 " + client.getNickname()
			+ " " + channel.getName()
			+ " :You're not on that channel"
		);
		return ;
	}

	// 4. PART通知の生成
	std::string message =
		":" + client.getPrefix()
		+ " PART " + channel.getName();
	
	if (!reason.empty())
		message += " :" + reason;

	// 5. チャンネルの全メンバーに通知
	broadcastToChannel(channel, message);

	// 6. メンバーとOperator権限の削除をする
	channel.removeMember(fd);

	// ☆☆DEBUG LOG
	std::cout << "[PART] Channel: "
			<< channel.getName() << std::endl;

	std::cout << "[PART] Remaining members: "
			<< channel.memberCount() << std::endl;	

	// 7. 空チャンネルがあれば削除
	if(channel.isEmpty())
		_channels.erase(it);

	// ☆DEBUG LOG
	std::cout << "[Server] Total channels: "
			  << _channels.size() << std::endl;



}

void Server::handlePart(Client &client, const std::vector<std::string> &params)
{
	// 1. 引数の確認
	if (params.empty() || params[0].empty())
	{
		sendReply(
			client.getFd(),
			":ft_irc 461 " + client.getNickname()
			+ " PART :Not enough parameters"
		);
		return ;
	}

	// 2. チャンネル名の分割
	std::vector<std::string>channels = Utils::splitComma(params[0]);

	// 3. 退出理由の取得
	const std::string reason = params.size() > 1 ? params[1] : "";

	// 4. 各チャンネルから退出
	for (std::size_t i = 0; i < channels.size(); ++i)
	{
		partChannel(client, channels[i], reason);
	}
}






