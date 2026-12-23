#include "Server.hpp"
#include "Commands.hpp"
#include <cctype>

//NICK.cppのみで使用
namespace {
    bool isValidNickname(const std::string& nick) {
        // TODO 長さ制限（005 の NICKLEN=30 と合わせる）
        // 長さチェック（Modern IRC では 30〜31 が一般的。RFC 1459 厳格なら 9）
        if(nick.empty() || nick.size() > 30)
            return false;

        // 先頭文字：英字 または 許可された記号のみ（数字, #, :, $, @ 等を弾く）
        const std::string firstSpecial = "[]\\`_^{|}"; //先頭 1 文字目として許可する記号 9 文字

        //isalphaのためにunsigned charにする
        unsigned char first = static_cast<unsigned char>(nick[0]);

        //英字（A-Z, a-z）ではなく、かつ許可された記号9文字でもない場合
        if (!std::isalpha(first) && firstSpecial.find(nick[0]) == std::string::npos)
            return false;

        // 2文字目以降：英数字 または 許可された記号とハイフン '-'
        const std::string bodySpecial = "[]\\`_^{|}-";

        // i = 1（2文字目）から末尾までチェック
        // 英字または数字0-9とbodySpecial のどちらにも当てはまらない場合
        for (std::size_t i = 1; i < nick.size(); ++i)
        {
            unsigned char c = static_cast<unsigned char>(nick[i]);
            if (!std::isalnum(c) && bodySpecial.find(nick[i]) == std::string::npos)
                return false;
        }
        return true;
    }
}
//ニックネーム設定
//フォーマット `NICK <nickname>`
//? クラシックな仕様では最大9文字。
//主なエラー:
// ERR_NONICKNAMEGIVEN (431)
// ERR_ERRONEUSNICKNAME (432)
// ERR_NICKNAMEINUSE (433)
// ERR_NICKCOLLISION (436) サーバー間通信用の仕様なので、ft_irc では不要
// * NICK は 登録完了後でもいつでも名前を変更できる コマンドなので、先頭で登録済みチェックをして弾いてはいけない。

namespace Commands {
    void nick(Server &server, Client& client, const std::vector<std::string>& params) {
        // 1. 引数なし / 空文字チェック -> 431
        if(params.empty() || params[0].empty()){
            server.sendNumericReply(client, "431", ":No nickname given");
            return;
        }

        const std::string &newNick = params[0];

        // 2. 文字種・長さチェック -> 432
        if (!isValidNickname(newNick)) {
            server.sendNumericReply(client, "432", newNick + " :Erroneus nickname");
            return;
        }

        // 3. 重複チェック（大小文字を区別しない） -> 433
        Client *existing = server.findClientByNick(newNick);
        // 重複が見つかった && 自分自身ではなく他のクライアントが使っている
        if (existing != NULL && existing->getFd() != client.getFd())
        {
            server.sendNumericReply(client, "433", newNick + " :Nickname is already in use");
            return;
        }

        // まだ接続登録が完了していない場合
        if (!client.isRegistered())
        {
            client.setNickname(newNick);
            server.tryRegister(client);
            return;
        }

        // 登録済みで完全一致なら何もしない
        if (client.getNickname() == newNick)
            return;

        // -------- 登録済みのクライアントによるニックネームの変更 --------
        std::string oldPrefix = client.getPrefix();
        client.setNickname(newNick);

        std::string msg = ":" + oldPrefix + " NICK :" + newNick;
        server.sendReply(client.getFd(), msg);

        // TODO: Channel 実装後、同じチャンネルにいる他メンバーにも重複なく msg を送信する
        // 共通チャンネルの他メンバを収集
        std::set<int> recipients = server.getSharedChannelMembers(client.getFd());
        
        // 他メンバに通知
        std::set<int>::const_iterator it;
        for (it = recipients.begin(); it != recipients.end(); ++it)
            server.sendReply(*it, msg);
    }
}
