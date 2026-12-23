// 書式
// Command: MODE
//   Parameters: <target> [<modestring> [<mode arguments>...]]

#include "Commands.hpp"
#include "Server.hpp"
#include <cctype>
#include <limits>
#include <sstream>
#include <cstddef> // std::size_t

// 例) MODE #test +ok Bob secret
// params[0]："#test"（対象チャンネル）
// params[1]："+ok"（変更するモード文字列）
// params[2]："Bob"（モードの引数1）
// params[3]："secret"（モードの引数2）


// =========================================================================
// ファイル内ヘルパー（モード変更の記録・パース・個別適用）
// =========================================================================
// 名前を付けずに namespace { ... } で囲むと、その中に書いた構造体や関数は MODE.cpp の中からしか見えない専用パーツ になる
// （C言語でファイル内限定の関数に static を付けるのと同じ役割)

// 対象                        | static      | 無名 namespace { ... }
//-------------------------------------------------------------------
// 関数 (applyModeKey など)     | 使用可能     | 使用可能
// グローバル変数・定数            | 使用可能     | 使用可能
// 構造体・クラス (ModeChanges)   | 使用不可     | ファイル内に限定可能

namespace {
	struct ModeChanges {
		std::string					flags; //モード文字と符号（+ / -）を並べて貯める文字列 初期値: 空文字, 適用後:"+it-k" 
		char 						lastSign; //modeFlags へ書き込んだ符号が '+' だったか '-' だったかを覚えておく変数
		std::vector<std::string>	args; //modeの引数リスト 例) {"secret", "Bob"}

		ModeChanges() : lastSign('\0') {}
	};

	// 変更記録・文字列/数値ユーティリティ
	void        appendModeChange(ModeChanges &changes, bool adding, char mode, const std::string &arg = "");
	std::string buildModeBroadcast(const Client &client, const Channel &channel, const ModeChanges &changes);
	bool        parsePositiveLimit(const std::string &str, std::size_t &outLimit);
	std::string sizeToString(std::size_t value);

	// 事前チェック（461 / User mode無視 / 403 / 442 / 482）
	Channel     *resolveChannel(Server &server, Client &client,
	                const std::vector<std::string> &params);
	bool        hasPermission(Server &server, Client &client,
	                const Channel &channel);

	// 各モードの適用 I/T/K/L/O （実際に変化があれば true を返す）
	bool        applyModeI(Channel &channel, bool adding);
	bool        applyModeT(Channel &channel, bool adding);
	bool        applyModeK(Channel &channel, bool adding,
	                const std::vector<std::string> &params, std::size_t &argIdx,
	                std::string &appliedArg);
	bool        applyModeL(Channel &channel, bool adding,
	                const std::vector<std::string> &params, std::size_t &argIdx,
	                std::string &appliedArg);
	bool        applyModeO(Server &server, Client &client, Channel &channel,
	                bool adding, const std::vector<std::string> &params,
	                std::size_t &argIdx, std::string &appliedArg);
}

namespace
{
	// =====================================================================
	// 変更記録・文字列/数値ユーティリティ
	// =====================================================================
	void appendModeChange(ModeChanges &changes, bool adding, char mode,
		const std::string &arg)
	{
		char sign = adding ? '+' : '-';
		if (changes.lastSign != sign)
		{
			changes.flags += sign;
			changes.lastSign = sign;
		}
		changes.flags += mode;
		if (!arg.empty())
			changes.args.push_back(arg);
	}

	std::string buildModeBroadcast(const Client &client, const Channel &channel,
		const ModeChanges &changes)
	{
		std::string msg = ":" + client.getPrefix()
			+ " MODE " + channel.getName()
			+ " " + changes.flags;
		for (std::size_t i = 0; i < changes.args.size(); ++i)
			msg += " " + changes.args[i];
		return msg;
	}

	bool parsePositiveLimit(const std::string &str, std::size_t &outLimit)
	{
		if (str.empty())
			return false;

		std::size_t value = 0;
		const std::size_t maxVal = std::numeric_limits<std::size_t>::max();
		for (std::size_t i = 0; i < str.size(); ++i)
		{
			unsigned char ch = static_cast<unsigned char>(str[i]);
			if (!std::isdigit(ch))
				return false;
			std::size_t digit = static_cast<std::size_t>(ch - '0');
			if (value > (maxVal - digit) / 10)
				return false;
			value = value * 10 + digit;
		}
		if (value == 0)
			return false;

		outLimit = value;
		return true;
	}

	std::string sizeToString(std::size_t value)
	{
		std::ostringstream oss;
		oss << value;
		return oss.str();
	}

	// =========================================================================
	// 事前チェック（461 / User mode無視 / 403 / 442 / 482）
	// =========================================================================
	Channel *resolveChannel(Server &server, Client &client,
		const std::vector<std::string> &params)
	{
		int fd = client.getFd();

		if (params.empty())
		{
			server.sendReply(fd, ":ft_irc 461 " + client.getNickname() + " MODE :Not enough parameters");
			return NULL;
		}

		const std::string &target = params[0];
		if (target.empty() || target[0] != '#')
			return NULL;

		Channel *channel = server.findChannel(target);
		if (channel == NULL)
		{
			server.sendReply(fd, ":ft_irc 403 " + client.getNickname() + " " + target + " :No such channel");
			return NULL;
		}
		return channel;
	}

	bool hasPermission(Server &server, Client &client, const Channel &channel)
	{
		int fd = client.getFd();

		if (!channel.hasMember(fd))
		{
			server.sendReply(fd, ":ft_irc 442 " + client.getNickname() + " " + channel.getName() + " :You're not on that channel");
			return false;
		}
		if (!channel.isOperator(fd))
		{
			server.sendReply(fd, ":ft_irc 482 " + client.getNickname() + " " + channel.getName() + " :You're not channel operator");
			return false;
		}
		return true;
	}

	// =====================================================================
	// 各モードの適用 I/T/K/L/O （実際に変化があれば true を返す）
	// =====================================================================
	bool applyModeI(Channel &channel, bool adding)
	{
		if (channel.isInviteOnly() == adding)
			return false;
		channel.setInviteOnly(adding);
		return true;
	}

	bool applyModeT(Channel &channel, bool adding)
	{
		if (channel.isTopicRestricted() == adding)
			return false;
		channel.setTopicRestricted(adding);
		return true;
	}

	bool applyModeK(Channel &channel, bool adding,
		const std::vector<std::string> &params, std::size_t &argIdx,
		std::string &appliedArg)
	{
		if (!adding)
		{
			if (!channel.hasKey())
				return false;
			channel.clearKey();
			return true;
		}
		if (argIdx >= params.size())
			return false;

		const std::string &key = params[argIdx];
		argIdx++;
		if (key.empty() || (channel.hasKey() && channel.getKey() == key))
			return false;

		channel.setKey(key);
		appliedArg = key;
		return true;
	}

	bool applyModeL(Channel &channel, bool adding,
		const std::vector<std::string> &params, std::size_t &argIdx,
		std::string &appliedArg)
	{
		if (!adding)
		{
			if (!channel.hasUserLimit())
				return false;
			channel.clearUserLimit();
			return true;
		}
		if (argIdx >= params.size())
			return false;

		const std::string &limitStr = params[argIdx];
		argIdx++;
		std::size_t limit = 0;
		if (!parsePositiveLimit(limitStr, limit))
			return false;
		if (channel.hasUserLimit() && channel.getUserLimit() == limit)
			return false;

		channel.setUserLimit(limit);
		appliedArg = sizeToString(limit);
		return true;
	}

	bool applyModeO(Server &server, Client &client, Channel &channel,
		bool adding, const std::vector<std::string> &params,
		std::size_t &argIdx, std::string &appliedArg)
	{
		if (argIdx >= params.size())
			return false;

		const std::string &targetNick = params[argIdx];
		argIdx++;
		Client *target = server.findClientByNick(targetNick);
		if (target == NULL || !channel.hasMember(target->getFd()))
		{
			server.sendReply(
				client.getFd(),
				":ft_irc 441 " + client.getNickname()
				+ " " + targetNick + " " + channel.getName()
				+ " :They aren't on that channel"
			);
			return false;
		}

		int targetFd = target->getFd();
		if (channel.isOperator(targetFd) == adding)
			return false;

		if (adding)
			channel.addOperator(targetFd);
		else
			channel.removeOperator(targetFd);

		appliedArg = target->getNickname();
		return true;
	}
}

// =========================================================================
// メイン処理：MODE <target> [<modestring> [<mode arguments>...]]
// =========================================================================
namespace Commands
{
	void mode(Server &server, Client &client,
		const std::vector<std::string> &params)
	{
		Channel *channel = resolveChannel(server, client, params);
		if (channel == NULL)
			return ;

		if (params.size() == 1)
		{
			server.sendReply(
				client.getFd(),
				":ft_irc 324 " + client.getNickname()
				+ " " + channel->getName() + " " + channel->getModeString()
			);
			return ;
		}

		if (!hasPermission(server, client, *channel))
			return ;

		const std::string &modeStr = params[1];
		std::size_t argIdx = 2;
		bool adding = true;
		ModeChanges changes;

		for (std::size_t i = 0; i < modeStr.size(); ++i)
		{
			char modeChar = modeStr[i];
			bool changed = false;
			std::string appliedArg;

			switch (modeChar)
			{
				case '+': adding = true; continue ;
				case '-': adding = false; continue ;
				case 'i': changed = applyModeI(*channel, adding); break ;
				case 't': changed = applyModeT(*channel, adding); break ;
				case 'k': changed = applyModeK(*channel, adding, params, argIdx, appliedArg); break ;
				case 'l': changed = applyModeL(*channel, adding, params, argIdx, appliedArg); break ;
				case 'o': changed = applyModeO(server, client, *channel, adding, params, argIdx, appliedArg); break ;
				default:
					server.sendReply(
						client.getFd(),
						":ft_irc 472 " + client.getNickname()
						+ " " + std::string(1, modeChar)
						+ " :is unknown mode char to me"
					);
					continue ;
			}

			if (changed)
				appendModeChange(changes, adding, modeChar, appliedArg);
		}

		if (!changes.flags.empty())
			server.broadcastToChannel(*channel, buildModeBroadcast(client, *channel, changes));
	}
}
