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
// チャンネル名から Channel を検索（大小文字を区別しない）
Channel *Server::findChannel(const std::string &name)
{
	std::map<std::string, Channel>::iterator it = _channels.find(toLower(name));
	if (it == _channels.end())
		return NULL;
	return &it->second;
}

// ============================================================
// ヘルパー：パラメータをカンマ区切りで分割 ("#a,#b" -> ["#a", "#b"])
// ============================================================
std::vector<std::string> Server::splitComma(const std::string& str) {
    std::vector<std::string> result;
    std::string::size_type start = 0;

    while (start <= str.size()) {
        std::string::size_type pos = str.find(',', start);
        if (pos == std::string::npos) {
            result.push_back(str.substr(start));
            break;
        }
        result.push_back(str.substr(start, pos - start));
        start = pos + 1;
    }
    return result;
}
