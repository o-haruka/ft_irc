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

// fd から Client を検索
Client *Server::findClientByFd(int fd)
{
	std::map<int, Client>::iterator it = _clients.find(fd);
	if (it == _clients.end())
		return NULL;
	return &it->second;
}

// チャンネル名から Channel を検索（大小文字を区別しない）
Channel *Server::findChannel(const std::string &channelName)
{
	std::map<std::string, Channel>::iterator it = _channels.find(Utils::toLower(channelName));
	if (it == _channels.end())
		return NULL;
	return &it->second;
}
// チャンネルを新規作成（小文字キーで登録。すでに存在すれば既存のものを返す）
Channel &Server::createChannel(const std::string &channelName)
{
	std::string key = Utils::toLower(channelName);
	std::map<std::string, Channel>::iterator it = _channels.find(key);
	if (it != _channels.end())
		return it->second;
	return _channels.insert(std::pair<std::string, Channel>(key, Channel(channelName))).first->second;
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

/* 
引数で渡されたfdと同じチャンネルに所属する、
すべての他クライアントのfdを収集する。
*/
std::set<int> Server::getSharedChannelMembers(int fd) const
{
	std::set<int> recipients;

	// 1. _channelsを操作
	std::map<std::string, Channel>::const_iterator it;

	for (it = _channels.begin(); it != _channels.end(); ++it)
	{
		const Channel &channel = it->second;
		// 2. fdが所属するチャンネルを見つける
		if (channel.hasMember(fd))
		{
			// 3. 全メンバをrecipientsに追加
			const std::set<int> &members = channel.getMembers();
			recipients.insert(members.begin(), members.end());
		}
	}
	// 4. 本人のfdをrecipientsから削除
	recipients.erase(fd);

	return recipients;
}

void Server::broadcastQuit(const Client &client, const std::string &quitMsg)
{
	std::set<int> recipients = getSharedChannelMembers(client.getFd());

	std::string message = ":" + client.getPrefix() + " QUIT :" + quitMsg;
	std::set<int>::const_iterator it;

	for (it = recipients.begin(); it != recipients.end(); ++it)
	{
		sendReply(*it, message);
	}
	
}

/*=====================================================
* Debug
* 
* 
=======================================================*/
// 現在のチャンネル総数を返す（デバッグ用）
std::size_t Server::getChannelCount() const
{
	return _channels.size();
}
