#include "Server.hpp"
#include "Utils.hpp"
#include "Commands.hpp"

// 書式
//       Command: KICK
//    Parameters: <channel> <user> *( "," <user> ) [<comment>]

// 例) KICK #42tokyo Bob :Spam
// params[0]："#42tokyo"（チャンネル名）
// params[1]："Bob"（対象ユーザー名。複数の場合は "Bob,Ken"）
// params[2]："Spam"（理由・コメント。省略された場合は存在しない）

namespace {
	Channel *validateKickChannel(Server &server, Client &client, const std::vector<std::string> &params)
	{
		int fd = client.getFd();

		// 1. 引数チェック（<channel> <user> が必須）
		if (params.size() < 2)
		{
			server.sendReply(
				fd,
				":ft_irc 461 " + client.getNickname()
				+ " KICK :Not enough parameters"
			);
			return NULL;
		}

		// 2. チャンネル存在チェック
		const std::string &channelName = params[0];
    	Channel *channelFound = server.findChannel(channelName);
		if (channelFound == NULL)
		{
			server.sendReply(
				fd,
				":ft_irc 403 " + client.getNickname()
				+ " " + channelName + " :No such channel"
			);
			return NULL;
		}

		Channel &channel = *channelFound;

		// 3. 実行者の参加チェック
		if (!channel.hasMember(fd))
		{
			server.sendReply(
				fd,
				":ft_irc 442 " + client.getNickname()
				+ " " + channel.getName() + " :You're not on that channel"
			);
			return NULL;
		}

		// 4. 実行者のオペレーター権限チェック
		if (!channel.isOperator(fd))
		{
			server.sendReply(
				fd,
				":ft_irc 482 " + client.getNickname()
				+ " " + channel.getName() + " :You're not channel operator"
			);
			return NULL;
		}
		return &channel;
	}
}


namespace Commands {
	void kick(Server &server, Client &client, const std::vector<std::string> &params)
	{
		Channel *channel = validateKickChannel(server, client, params);
		if (channel == NULL)
			return ;
		
		int fd = client.getFd();
		const std::string channelName = channel->getName();

		// 理由コメント（省略時または空文字のときは実行者のニックネームをデフォルト理由にする）
		std::string reason = client.getNickname();
		if (params.size() >= 3 && !params[2].empty())
			reason = params[2];

		// 5. 対象ユーザーをカンマ分割して1人ずつ処理
		// params[1]："Bob,Ken"（対象ユーザー名が複数のとき。）
		std::vector<std::string> targets = Utils::splitComma(params[1]);
		for (std::size_t i = 0; i < targets.size(); ++i)
		{
			const std::string &targetNick = targets[i];
			if (targetNick.empty())
				continue ;

			// 6. 対象ユーザーが存在し、かつそのチャンネルに参加しているかチェック
			Client *target = server.findClientByNick(targetNick);
			if (target == NULL || !channel->hasMember(target->getFd()))
			{
				server.sendReply(
					fd,
					":ft_irc 441 " + client.getNickname()
					+ " " + targetNick + " " + channel->getName()
					+ " :They aren't on that channel"
				);
				continue ;
			}

			int targetFd = target->getFd();

			// 7. 先に本人・対象者を含む全員へ KICK 通知を配信（1人につき1通）
			std::string kickMsg = ":" + client.getPrefix()
				+ " KICK " + channel->getName()
				+ " " + target->getNickname() //小文字ではない正式なnickを取得
				+ " :" + reason;
			server.broadcastToChannel(*channel, kickMsg);

			// 8. 対象者をチャンネルから削除（オペレーター権限も同時に外れる）
			// 9. チャンネルが空になったら部屋自体を削除して即終了
			// 例)自分自身をkickして最後の一人がいなくなった時
			server.removeMemberFromChannel(channelName, targetFd);

			// 自分自身をキックした場合、以降のターゲット処理は権限を失うため終了
			// （最後の1人が抜けてチャンネルが消滅した場合も安全に終了）
			if (targetFd == fd || server.findChannel(channelName) == NULL)
				return ;
		}
	}
}
