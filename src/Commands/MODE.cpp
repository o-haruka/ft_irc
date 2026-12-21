// 書式
// Command: MODE
//   Parameters: <target> [<modestring> [<mode arguments>...]]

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
		std::string					modeFlags; //モード文字と符号（+ / -）を並べて貯める文字列 初期値: 空文字, 適用後:"+it-k" 
		char 						lastSign; //modeFlags へ書き込んだ符号が '+' だったか '-' だったかを覚えておく変数
		std::vector<std::string>	args; //modeの引数リスト 例) {"secret", "Bob"}

		ModeChanges() : lastSign('\0') {}
	};

	// 引数なしのモード i, t, -k, -l
	// 引数ありのモード +k, +l, +o, -o (例)+k(第3引数) secret(第4引数)
	void appendModeChange(ModeChanges &changes, bool adding, char mode, const std::string &arg = "") {
		char sign = adding ? '+' : '-';

		// 符号が変わった時だけ符号を書き足す
		if(changes.lastSign != sign){
			changes.modeFlags += sign;
			changes.lastSign = sign;
		}

		changes.modeFlags += mode;
		if(!arg.empty())
			changes.args.push_back(arg);
	}
	
	bool parsePositiveLimit(const std::string &limitStr, std::size_t &limitResult)
	{
		if (limitStr.empty())
			return false;

		std::size_t value = 0;
		const std::size_t maxLimit = std::numeric_limits<std::size_t>::max();
		for (std::size_t i = 0; i < limitStr.size(); ++i)
		{
			if (!std::isdigit(static_cast<unsigned char>(limitStr[i])))
				return false;
			
			// 文字 '0'〜'9' を数値 0〜9 に変換
			std::size_t digit = static_cast<std::size_t>(limitStr[i] - '0');
			if (value > (maxLimit - digit) / 10)
				return false;
			value = value * 10 + digit;
		}
		if (value == 0)
			return false;

		limitResult = value;
		return true;
	}

	// 数値を文字列に戻して記録する
	// 0010 と先頭にゼロを付けて打った場合でも、数値 10 から作り直すことで、全員へ配信される表記がきれいな "10" に揃う
	std::string sizeToString(std::size_t value)
	{
		std::ostringstream oss; //メモリ上の文字列バッファ（書き込み専用のストリーム）を作る
		oss << value; //数値 value を文字列としてバッファに流し込む（std::cout << value と同じ感覚）
		return oss.str(); //バッファに溜まった中身を std::string として取り出して返す
	}

	// パスワード（キー）を設定・解除する
	void applyModeKey(Channel &channel, bool adding,
		const std::vector<std::string> &params, std::size_t &paramIndex,
		ModeChanges &changes) {
		if(adding){
			if (!(paramIndex < params.size())) //引数が足りない場合
				return;

			const std::string &key = params[paramIndex++];
			//すでに同じパスワードが設定済みの場合（変化がないので無駄な配信を防ぐ）
			if(key.empty() || (channel.hasKey() && channel.getKey() == key))
				return;
			channel.setKey(key);
			appendModeChange(changes, true, 'k', key);
		} else {
			if (!channel.hasKey())
				return ;
			channel.clearKey();
			appendModeChange(changes, false, 'k');
		}
	}

	// 人数制限（+l / -l）を設定・解除する
	void applyModeLimit(Channel &channel, bool adding,
		const std::vector<std::string> &params, std::size_t &paramIndex,
		ModeChanges &changes)
	{
		if(adding) {
			if (!(paramIndex < params.size()))
				return;

			const std::string &limitStr = params[paramIndex++];
			std::size_t limit = 0;
			if(!parsePositiveLimit(limitStr, limit))
				return;

			// すでに上限人数が設定されていて、なおかつ同じ人数の場合（変化がないので無駄な配信を防ぐ）
			if(channel.hasUserLimit() && channel.getUserLimit() == limit)
				return;

			// 上限をセット
			channel.setUserLimit(limit);

			appendModeChange(changes, true, 'l', sizeToString(limit));
		}
		else
		{
			if(!channel.hasUserLimit())
				return;
			channel.clearUserLimit();
			appendModeChange(changes, false, 'l');
		}
	}

	// changes に溜めたメモから、チャンネル全員へ配信する1本のメッセージ文字列を完成させる関数
	std::string buildModeBroadcast(const Client &client, const Channel &channel, const ModeChanges &changes) {
		//   ":<送信者プレフィックス> MODE <チャンネル名> <変更フラグ>"
		//例) :Alice!alice@localhost MODE #test +ik-l
		std::string msg = 	":" + client.getPrefix()
								+ " MODE "
								+ channel.getName()
								+ " "
								+ changes.modeFlags;
		
		// modeの引数をスペース区切りで末尾に追加
		for (std::size_t i = 0; i < changes.args.size(); ++i)
			msg += " " + changes.args[i];

		//完成系 
		// 引数なし ":Alice!alice@localhost MODE #test +it"
		// 引数あり ":Alice!alice@localhost MODE #test +iko-l secret Bob"
		return msg;
	}
}


// =========================================================================
// Server 側ヘルパー（事前チェック・権限確認・オペレーター変更）
// =========================================================================
Channel *Server::resolveModeChannel(Client &client, const std::vector<std::string> &params) {
	int fd = client.getFd();

	// 1. 引数はあるか？(paramsが空でない)
	if(params.empty()){
		sendReply(fd, ":ft_irc 461 " + client.getNickname() + " MODE :Not enough parameters");
		return NULL;
	}

	// 2. target は '#' で始まるか？ (チャンネル宛てか)
	const std::string &channelName = params[0];
	if(channelName.empty() || channelName[0] != '#')
		return NULL;

	// 3. チャンネルは存在するか？ (_channels に見つかる)
	const std::string channelKey = toLower(channelName);
	std::map<std::string, Channel>::iterator it = _channels.find(channelKey);
	if (it == _channels.end()){
		sendReply(
			fd,
			":ft_irc 403 " + client.getNickname()
			+ " " + channelName + " :No such channel"
		);
		return NULL;
	}
	return &it->second;
}

//このユーザーがモードを変更する権限があるか？」を true / false で返す
bool Server::hasModePermission(Client &client, const Channel &channel){
	int fd = client.getFd();
	
	// 5. 本人は参加中か？(hasMemberがtrue)
	if(!channel.hasMember(fd)) {
		sendReply(
			fd,
			":ft_irc 442 " + client.getNickname()
			+ " " + channel.getName() + " :You're not on that channel"
		);
		return false;
	}

	// 6. 本人はオペレーターか？(isOperator が true)
	if(!channel.isOperator(fd)){
		sendReply(
			fd,
			":ft_irc 482 " + client.getNickname()
			+ " " + channel.getName() + " :You're not channel operator"
		);
		return false;
	}
	return true;
}

// オペレーター権限を付与・剥奪する
//	? なぜ無名namespaceではなくServer::のメンバ関数なのか？
//	→ この関数の中では Server が持つ findClientByNick（ユーザー検索）と sendReply（441 エラー送信）を呼び出す必要があるため
bool Server::applyModeOperator(Client &client, Channel &channel, bool adding,
			const std::string &targetNick, std::string &resolvedNick) {
	Client *target = findClientByNick(targetNick);
	if(target == NULL || !channel.hasMember(target->getFd())) {
		sendReply(
			client.getFd(),
			":ft_irc 441 " + client.getNickname()
			+ " " + targetNick + " " + channel.getName()
			+ " :They aren't on that channel"
		);
		return false;
	}

	int targetFd = target->getFd();
	if(adding){
		if(channel.isOperator(targetFd))
			return false;
		channel.addOperator(targetFd);
	} else {
		if(!channel.isOperator(targetFd))
			return false;
		channel.removeOperator(targetFd);
	}

	resolvedNick = target->getNickname();
	return true;
}

// =========================================================================
// メイン処理：MODE <target> [<modestring> [<mode arguments>...]]
// =========================================================================
// 例) MODE #test +ok Bob secret
// params[0]："#test"（対象チャンネル）
// params[1]："+ok"（変更するモード文字列）
// params[2]："Bob"（モードの引数1）
// params[3]："secret"（モードの引数2）
void Server::handleMode(Client &client, const std::vector<std::string> &params)
{
	Channel *channel = resolveModeChannel(client, params);
	if(channel == NULL)
		return;

	// modestring が無ければ現在のモードを返す（324）
	if(params.size() == 1){
		sendReply(client.getFd(), ":ft_irc 324 " + client.getNickname() + " " + channel->getName() + " " + channel->getModeString());
		return;
	}

	//5. 本人は参加中か？ + 6. 本人はオペレーターか？
	if(!hasModePermission(client, *channel))
		return;

	// modestring を1文字ずつ走査して適用
	const std::string &modeStr = params[1];
	std::size_t paramIndex = 2; //modeの引数はindex 2から
	bool adding = true; // 今読んでいるモード文字は追加（+）か、解除（-）か。
	ModeChanges changes; //構造体ModeChange ・・・ 実際に変更が起きたモードと引数だけ を溜めていくための入れ物

	for (std::size_t i = 0; i < modeStr.size(); ++i) {
		char modeChar = modeStr[i];

		switch (modeChar) {
			case '+':
				adding = true;
				break;
			case '-':
				adding = false;
				break;
			case 'i':
				if (channel->isInviteOnly() != adding)
				{
					channel->setInviteOnly(adding);
					appendModeChange(changes, adding, 'i');
				}
				break ;
			case 't':
				if(channel->isTopicRestricted() != adding)
				{
					channel->setTopicRestricted(adding);
					appendModeChange(changes, adding, 't');
				}
				break;
			case 'k':
				applyModeKey(*channel, adding, params, paramIndex, changes);
				break;
			case 'l':
				applyModeLimit(*channel, adding, params, paramIndex, changes);
				break;
			case 'o':
				if (paramIndex < params.size()) //引数が足りている場合
				{
					const std::string &targetNick = params[paramIndex++];
					std::string resolveNick; //applyModeOperator から 「正式な表記のニックネーム」を受け取るための空箱(例 `MODE #test +o bob`と打った場合でも、配信メッセージには正式な Bob を使う)
					if(applyModeOperator(client, *channel, adding, targetNick, resolveNick))
					appendModeChange(changes, adding, 'o', resolveNick);
				}
				break;
			default:
				// + / - でもなく、課題で対応する5つのモード（i, t, k, l, o）でもない文字（例：+m や +b や +z）が来たとき
				sendReply(
					client.getFd(),
					":ft_irc 472 "
					+ client.getNickname()
					+ " "
					+ std::string(1, modeChar) //指定した文字を、指定した個数だけ並べた std::string（文字列）をその場で作る 例) std::string(3, 'a') → "aaa" / char 型（1文字）を std::string 型（文字列）に変換するため
					+ " :is unknown mode char to me"
				);
				//ここでreturnしない。
				//MODE #test +zi のように、未対応の`z`の後ろに[[有効な `i`]]が続いている場合、`z`はエラーを返しつつ残りの`i`はちゃんと適用するのがIRCのルール
				break ;
		}
	}

	// 1つ以上変更があった場合のみ、全員へ1通にまとめて配信
	if (!changes.modeFlags.empty())
		broadcastToChannel(*channel, buildModeBroadcast(client, *channel, changes));
}
