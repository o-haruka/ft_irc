#include "Server.hpp"
#include "Channel.hpp"

// 書式 :
// コマンド: INVITE
// パラメータ: <nickname> <channel>

//
// 応答:
//   RPL_INVITING (341)
//   ERR_NOSUCHNICK (401)
//   ERR_NOSUCHCHANNEL (403)
//   ERR_NOTONCHANNEL (442)
//   ERR_USERONCHANNEL (443)
//   ERR_NEEDMOREPARAMS (461)
//   ERR_CHANOPRIVSNEEDED (482)

void Server::handleInvite(const Client &client, const std::vector<std::string> &params)
{
    int fd = client.getFd();

    // 1. パラメータ不足チェック -> 461
    if(params.size() < 2 || params[0].empty() || params[1].empty()) {
        sendReply(fd, ":ft_irc 461 " + client.getNickname() + " INVITE :Not enough parameters");
        return;
    }

    const std::string &targetNick = params[0];
    const std::string &channelName = params[1];

    // 2. チャンネル存在チェック（小文字キーで検索） -> 403
    const std::string channelKey = toLower(channelName);
    std::map<std::string, Channel>::iterator it = _channels.find(channelKey);
    if(it == _channels.end()){
        sendReply(fd, ":ft_irc 403 " + client.getNickname() + " " + channelName + " :No such channel");
		return;
    }

    Channel &channel = it->second;

    // 3. 送信者がチャンネルに参加しているか -> 442
    if(channel.hasMember(fd)){
        sendReply(fd, ":ft_irc 442 " + client.getNickname() + " " + channel.getName() + " :You're not on that channel");
		return;
    }

    // 4. 招待専用モード(+i)のとき、送信者がオペレーターか -> 482
	if (channel.isInviteOnly() && !channel.isOperator(fd))
	{
		sendReply(fd, ":ft_irc 482 " + client.getNickname() + " " + channel.getName() + " :You're not channel operator");
		return;
	}

    // 5. 招待対象のユーザーが存在するか（未登録クライアントは除外） -> 401
	Client *target = findClientByNick(targetNick);
	if (target == NULL || !target->isRegistered())
	{
		sendReply(fd, ":ft_irc 401 " + client.getNickname() + " " + targetNick + " :No such nick/channel");
		return;
	}

    // 6. 対象ユーザーがすでにチャンネルに参加しているか -> 443
	if (channel.hasMember(target->getFd()))
	{
		sendReply(fd, ":ft_irc 443 " + client.getNickname() + " " + target->getNickname() + " " + channel.getName() + " :is already on channel");
		return;
	}

    // 7. 招待リストへ登録
	channel.addInvite(target->getFd());

	// 8. 送信者へ 341 RPL_INVITING を返信
	sendReply(
		fd,
		":ft_irc 341 " + client.getNickname()
		+ " " + target->getNickname()
		+ " " + channel.getName()
	);

    // 9. 対象ユーザーへ INVITE メッセージを送信（他メンバーには通知しない）
	sendReply(target->getFd(), ":" + client.getPrefix() + " INVITE " + target->getNickname() + " " + channel.getName());
}
