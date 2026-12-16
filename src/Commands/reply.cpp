#include "Server.hpp"

void Server::sendReply(int fd, const std::string& line) {
    std::map<int, Client>::iterator it = _clients.find(fd);
    if (it == _clients.end())
        return;

    if (line.size() > MAX_MESSAGE_LENGTH)
        it->second.getSendBuffer().append(line.substr(0, MAX_MESSAGE_LENGTH) + "\r\n");
    else
        it->second.getSendBuffer().append(line + "\r\n");
}

//IRC の数値応答（001 や 451, 461, 462, 464 など）は、必ず以下の共通フォーマット
//* `:<servername> <code> <target> <params...>`
void Server::sendNumericReply(const Client& client, const std::string& code, const std::string& body) {
    std::string target = client.getNickname().empty() ? "*" : client.getNickname();
    sendReply(client.getFd(), ":ft_irc " + code + " " + target + " " + body);
}

// メッセージを送った本人以外のチャンネルないの全員へ配信
    // 第3引数なし → 全員に送る (JOIN/PART/KICK/TOPIC/MODE)
    // 第3引数あり → 第3引数のfd以外の全員に送る (PRIVMSG)
//
void Server::broadcastToChannel(const Channel &channel, const std::string &message, int excludeFd)
{
	//　メンバ一覧を取得
	const std::set<int> &members = channel.getMembers();

	std::set<int>::const_iterator it;

	for (it = members.begin(); it != members.end(); ++it)
	{
		// 除外対象を確認
		if (*it == excludeFd)
			continue;
		sendReply(*it, message);
	}
}

// targetFdが参加している全チャンネルの共有メンバーへ重複なく配信(QUIT,NICK)
    //例) Channel1 {1,2} Channel2 {1,2,3}
    //    ↓ (送信先を集約)
    //   (1),2,3
    //
    //第3引数 本人にもこの通知を送るか？(デフォルトfalse)
    //第3引数省略       本人に送らない(QUIT用)
    //第3引数true指定   本人にも送る(NICK用)
//
void Server::broadcastToSharedChannels(int targetFd, const std::string& message, bool includeSelf) {
    std::set<int> recipients; //重複なしの受取人リスト

    //本人にも送る場合
    if(includeSelf)
        recipients.insert(targetFd);

    for (std::map<std::string, Channel>::iterator it = _channels.begin(); it != _channels.end(); ++it) {
        if(it->second.hasMember(targetFd)) {
            const std::set<int> &members = it->second.getMembers();
            recipients.insert(members.begin(), members.end());
        }
    }

    if(!includeSelf)
        recipients.erase(targetFd);

    for (std::set<int>::const_iterator rit = recipients.begin(); rit != recipients.end(); ++rit) {
        sendReply(*rit, message);
    }
}
