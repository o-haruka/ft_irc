#include "Server.hpp"
#include "Utils.hpp"

// クライアントから送られたパスワードが一致するか検証
bool Server::verifyPassword(const std::string &input) const
{
	return _password == input;
}

// ニックネームから Client を検索（大小文字を区別しない）
Client *Server::findClientByNick(const std::string &nick)
{
	if (nick.empty())
		return NULL;

	std::string lowerNick = Utils::toLower(nick);
	for (std::map<int, Client>::iterator it = _clients.begin();
		 it != _clients.end(); ++it)
	{
		if (Utils::toLower(it->second.getNickname()) == lowerNick)
			return &(it->second);
	}
	return NULL;
}
// チャンネル名から Channel を検索（大小文字を区別しない）
Channel *Server::findChannel(const std::string &name)
{
	std::map<std::string, Channel>::iterator it = _channels.find(Utils::toLower(name));
	if (it == _channels.end())
		return NULL;
	return &it->second;
}

// チャンネルからメンバーを削除し、空になったら Channel 自体も削除
void Server::removeMemberFromChannel(const std::string &channelName, int fd)
{
	std::map<std::string, Channel>::iterator it = _channels.find(Utils::toLower(channelName));
	if (it == _channels.end())
		return ;
	it->second.removeMember(fd);
	if (it->second.isEmpty())
		_channels.erase(it);
}
