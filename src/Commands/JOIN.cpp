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

/*
=== 既存チャンネルへのJOIN ===

すでに参加している？		->	処理終了
hasMember(fd)

招待制なのに未招待? 		-> 473
isInviteOnly && !isInvited(fd)

keyが設定されて不一致?		-> 475
hasKey()&&getKey() != key

人数制限に達している?		-> 471
hasUserLimit() && 人数 >= 上限

addMmeber(fd)		--->>JOIN成功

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

	// 検索、登録用のキーを小文字に統一
	const std::string channelKey = toLower(channelName);

	int fd = client.getFd();

	// 3. チャンネルの検索
	std::map<std::string, Channel>::iterator it;
	it = _channels.find(channelKey);

	// 新規チャンネルの場合
	if (it == _channels.end())
	{
		Channel channel(channelName);

		channel.addMember(fd);
		channel.addOperator(fd);

		std::pair<std::string, Channel> entry(channelKey, channel);

		it = _channels.insert(entry).first;

		std::cout << "[JOIN] Created channel: "
				  << channelName << std::endl;
	}
	else
	{
		Channel &channel = it->second;

		//　重複JOINの防止
		if (channel.hasMember(fd))
		{
			std::cout << "[JOIN] Already a member"
					  << std::endl;
			return ;
		}
		// +i: 招待制限の確認
		if (channel.isInviteOnly() && !channel.isInvited(fd))
		{
			sendReply(client.getFd(),
				":ft_irc 473 " + client.getNickname()
				+ " " + channelName
				+ " :Cannot join channel (+i)"
			);
			return ;
		}
		// +k: パスワード条件
		if (channel.hasKey())
		{
			if (params.size() < 2 || params[1] != channel.getKey())
			{
				sendReply(
					client.getFd(),
					":ft_irc 475 " + client.getNickname()
					+ " " + channelName
					+ " :Cannot joint channel (+k)"
				);
				return ;
			}
		}

		// +l: 人数制限
		if (channel.hasUserLimit() && channel.memberCount() >= channel.getUserLimit())
		{
			sendReply(
				client.getFd(),
				":ft_irc 471 " + client.getNickname()
				+ " " + channelName
				+ " :Cannot join channel (+l)"
			);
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

	// 7. Topicの返信 (332 RPL_TOPIC)  -> 
	// *** TOPICコマンドが統合されたら動作検証 ***
	if (!channel.getTopic().empty())
	{
		sendReply(
			fd,
			":ft_irc 332 " + client.getNickname()
			+ " " + channel.getName()
			+ " :" + channel.getTopic()
		);
	}

	// 8. メンバ一覧の返信(353 R{:+NAMREPLY)
	std::string names;

	const std::set<int> &members = channel.getMembers();

	for (std::set<int>::const_iterator memberIt = members.begin(); memberIt != members.end(); ++memberIt)
	{
		int memberFd = *memberIt;

		std::map<int, Client>::iterator clientIt;
		clientIt = _clients.find(memberFd);

		if (clientIt == _clients.end())
			continue;
			
		if (!names.empty())
			names += " ";

		if (channel.isOperator(memberFd))
			names += "@";

		names += clientIt->second.getNickname();
	}

	sendReply(
		fd,
		":ft_irc 353 " + client.getNickname()
		+ " = " + channel.getName()
		+ " :" + names
	);


	// 9. メンバ一覧の終了通知 (366 RPL_ENDOFNAMES)
	sendReply(
		fd,
		":ft_irc 366 " + client.getNickname()
		+ " " + channel.getName()
		+ " :End of /NAMES list"
	);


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