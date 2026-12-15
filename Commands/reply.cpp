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