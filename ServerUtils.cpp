#include "Server.hpp"

#include <cctype>

// ASCII の英大文字のみを小文字に変換（CASEMAPPING=ascii 対応）
std::string Server::toLower(const std::string &str)
{
	std::string result = str;
	for (std::size_t i = 0; i < result.size(); ++i)
	{
		result[i] = static_cast<char>(
			std::tolower(static_cast<unsigned char>(result[i]))
		);
	}
	return result;
}

// ニックネームから Client を検索（大小文字を区別しない）
Client *Server::findClientByNick(const std::string &nick)
{
	if (nick.empty())
		return NULL;

	std::string lowerNick = toLower(nick);
	for (std::map<int, Client>::iterator it = _clients.begin();
		 it != _clients.end(); ++it)
	{
		if (toLower(it->second.getNickname()) == lowerNick)
			return &(it->second);
	}
	return NULL;
}
