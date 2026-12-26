#include "Server.hpp"
#include "Utils.hpp"
#include "Commands.hpp"

/* Numeric Replyの分類について

番号 定数名					意味								今回の実装
✅401	ERR_NOSUCHNICK	    	宛先ユーザー・チャンネルが存在しない		必要
✖ 402	ERR_NOSUCHSERVER		宛先サーバが存在しない				   	 不要
✅404	ERR_CANNOTSENDTOCHAN	チャンネルへの送信が許可されていない	  必要
❓407	ERR_TOOMANYTARGETS		宛先の数が多すぎる						上限を設ける場合
✅411	ERR_NORECIPIENT			宛先が指定されていない				     必要
✅412	ERR_NOTEXTTOSEND		メッセージ本文がない					必要
✖ 413	ERR_NOTOPLEVEL			マスクにトップレベルドメインがない			不要
✖ 414	ERR_WILDTOPLEVEL		トップレベルドメインにワイルドカードがある	不要
✖ 301	RPL_AWAY				宛先ユーザーが離席中						不要


方針）
404について：
チャンネルに所属していないユーザからのmsg送信は、常に404で拒否


Libera.Chatで確認したNumeric Replyについてのメモ：
番号	発生条件	実際のメッセージ
401	存在しない宛先	No such nick/channel
404	チャンネルへの送信制限	Cannot send to nick/channel
411	宛先なし	No recipient given (PRIVMSG)
412	本文なし・空文字列	No text to send

*/

/*　処理の流れ
handle Privmsg()
宛先があるか確認　なしは411
メッセージ本文の確認 なしは412
splitComm()で宛先の分割

個人宛の場合：
privmsgToClient()
nicknameからClientを検索 ないは401
sendReply()

#で始まる:
privmsngToChannel()
channel検索 ないは401
所属メンバか確認 未所属は404
broadcastToChannel()


*/
namespace
{
	void privmsgToClient(Server &server, Client &client, const std::string &target, const std::string &text)
	{
		// 1. 宛先クライアントの検索
		Client *recipient = server.findClientByNick(target);

		// 2. 宛先が存在しない、または登録が完了していない場合
		if (recipient == NULL || !recipient->isRegistered())
		{
			server.sendReply(
				client.getFd(),
				":ft_irc 401 " + client.getNickname()
				+ " " + target + " :No such nick/channel"
			);
			return ;
		}

		// 3. PRIVMSGの生成
		std::string message =
			":" + client.getPrefix()
			+ " PRIVMSG " + recipient->getNickname()
			+ " :" + text;

		// 4. 宛先クライアントへの配送
		server.sendReply(recipient->getFd(), message);
	}

	void privmsgToChannel(Server &server, Client &client, const std::string &target, const std::string &text)
	{
		int fd = client.getFd();

		// 1. チャンネルの検索
		Channel *channelFound = server.findChannel(target);

		// 2. チャンネルがあるかどうか確認
		if (channelFound == NULL)
		{
			server.sendReply(
				fd,
				":ft_irc 401 " + client.getNickname()
				+ " " + target + " :No such nick/channel"
			);
			return ;
		}

		Channel &channel = *channelFound;

		// 3. 所属メンバか確認
		//　外部からのメッセージ送信は常に禁止する
		if (!channel.hasMember(fd))
		{
			server.sendReply(
				fd,
				":ft_irc 404 " + client.getNickname()
				+ " " + channel.getName()
				+ " :Cannot send to nick/channel"
			);
			return ;
		}

		// 4. PRIVMSGの生成
		std::string message =
			":" + client.getPrefix()
			+ " PRIVMSG " + channel.getName()
			+ " :" + text;

		// 5. 送信者以外のメンバへ配信をする
		server.broadcastToChannel(channel, message, fd);
	}
}

namespace Commands {
	void privmsg(Server &server, Client &client, const std::vector<std::string> &params)
	{
		// 1. 宛先があるか確認
		if (params.empty() || params[0].empty())
		{
			server.sendReply(
				client.getFd(),
				":ft_irc 411 " + client.getNickname()
				+ " :No recipient given (PRIVMSG)"
			);
			return ;
		}

		// 2.メッセージ本文の確認をする
		if (params.size() < 2 || params[1].empty())
		{
			server.sendReply(
				client.getFd(),
				":ft_irc 412 " + client.getNickname()
				+ " :No text to send"
			);
			return ;
		}

		// 3. 宛先の分割
		std::vector<std::string> targets = Utils::splitComma(params[0]);

		const std::string &text = params[1];

		// 4. 各宛先への配送
		for (std::size_t i = 0; i < targets.size(); ++i)
		{
			if (targets[i].empty())
				continue;
			
			if (targets[i][0] == '#')
				privmsgToChannel(server, client, targets[i], text);
			else
				privmsgToClient(server, client, targets[i], text);
		}
	}
}
