
#include "Server.hpp"
#include <iostream> // for debugging
#include "Utils.hpp"
#include "Commands.hpp"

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

namespace {
	void partChannel(Server &server, Client &client, const std::string &channelName, const std::string &reason)
	{
		int fd = client.getFd();

		// const std::string channelKey = Utils::toLower(channelName);
    	Channel *channelFound = server.findChannel(channelName);
		if(channelFound == NULL)
		{
			server.sendReply(
					fd,
					":ft_irc 403 " + client.getNickname()
					+ " " + channelName + " :No such channel"
			);
			return ;
		}

		Channel &channel = *channelFound;

		// 3. 所属メンバーか確認
		if (!channel.hasMember(fd))
		{
			server.sendReply(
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
		server.broadcastToChannel(channel, message);

		// 6. メンバーとOperator権限の削除をする
		// 7. 空チャンネルがあれば削除
		const std::string resolvedName = channel.getName();
		server.removeMemberFromChannel(resolvedName, fd);

		// ☆☆DEBUG LOG
		std::cout << "\n------------[PART]------------\n";
		Channel *after = server.findChannel(resolvedName);
		std::cout << "[PART] Channel: "
				<< resolvedName << std::endl;

		std::cout << "[PART] Remaining members: "
				<< (after != NULL ? after->memberCount() : 0) << std::endl;

		std::cout << "[Server] Total channels: "
				<< server.getChannelCount() << std::endl;
		std::cout << "------------[/PART]------------\n";
	}
}

namespace Commands {
	void part(Server &server, Client &client, const std::vector<std::string> &params)
	{
		// 1. 引数の確認
		if (params.empty() || params[0].empty())
		{
			server.sendReply(
				client.getFd(),
				":ft_irc 461 " + client.getNickname()
				+ " PART :Not enough parameters"
			);
			return ;
		}

		// 2. チャンネル名の分割
		std::vector<std::string> channels = Utils::splitComma(params[0]);

		// 3. 退出理由の取得
		const std::string reason = params.size() > 1 ? params[1] : "";

		// 4. 各チャンネルから退出
		for (std::size_t i = 0; i < channels.size(); ++i)
		{
			partChannel(server, client, channels[i], reason);
		}
	}
}
