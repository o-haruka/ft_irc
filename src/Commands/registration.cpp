#include "Server.hpp"

// ============================================================
// registration
// ============================================================
//PASSを使うので、必ずNICKとUSERが必要。 → 3つ揃う必要がある。
//PASS  USER  NICKが揃ったかを確認する関数
//成功時に送信される文字列の例):ft_irc 001 haruka :Welcome to the Internet Relay Network haruka!haruka@127.0.0.1\r\n 

//IRC のメッセージ構造に当てはめると、RFC 1459 の 001 RPL_WELCOME の仕様
// //*prefix： :ft_irc（このサーバーの名前）
// //*command： 001（登録完了の数値応答）
// //*params[0]： haruka（宛先のニックネーム）
// //*trailing： :Welcome to the Internet Relay Network haruka!haruka@127.0.0.1（本文。末尾の haruka!haruka@127.0.0.1 を client.getPrefix() が自動生成）

void Server::tryRegister(Client& client) {
    if(client.isRegistered()) //登録済みなら何もしない
        return;

    // ⭐️厳密パターン（PASSが最後ではないようにする）
    // 1. まず NICK と USER が両方揃っているかを確認（まだ片方なら審査スタートしない）
    if (client.getNickname().empty() || client.getUsername().empty())
        return;

    // 2. 両方揃った時点で PASS を検証（未送信・不一致なら 464）
    if (!client.isAuthenticated()) {
        sendNumericReply(client, "464", ":Password incorrect");
        return;
    }

    // 3. 全て揃っていれば登録完了
    client.setRegistered(true);

    // 001 RPL_WELCOME
    sendNumericReply(client, "001", ":Welcome to the Internet Relay Network " + client.getPrefix());
    // 002 RPL_YOURHOST
    sendNumericReply(client, "002", ":Your host is ft_irc, running version 1.0");
    // 003 RPL_CREATED
    sendNumericReply(client, "003", ":This server was created " + _createdAt);
    // 004 RPL_MYINFO
    sendNumericReply(client, "004", "ft_irc 1.0 o itkol kol");
    // 005 RPL_ISUPPORT
    sendNumericReply(client, "005", "CASEMAPPING=ascii NICKLEN=30 CHANTYPES=# PREFIX=(o)@ CHANMODES=,k,l,it :are supported by this server");
    // 422 ERR_NOMOTD
    sendNumericReply(client, "422", ":MOTD File is missing");
}


//! ⭐️3つ揃いさえすればOKパターン
//PASS コマンドで正しいパスワードが認証済みか（authenticated_ == true）
//NICK コマンドでニックネームが設定済みか（空文字でないか）
//USER コマンドでユーザー名が設定済みか（空文字でないか）
// void Server::tryRegister(Client& client) {
//     if(client.isRegistered()) //登録済みなら何もしない
//         return;

//     //PASS コマンドで正しいパスワードが認証済みか（authenticated_ == true）
//     //NICK コマンドでニックネームが設定済みか（空文字でないか）
//     //USER コマンドでユーザー名が設定済みか（空文字でないか）
//     if(client.isAuthenticated() &&
//         !client.getNickname().empty() &&
//         !client.getUsername().empty())
//     {
//         //この瞬間から、handle_command_() にある未登録ブロック（451 エラー）を通過できるようになり、JOIN や PRIVMSG といった通常コマンドが使えるようになる
//         client.setRegistered(true); //bool registered_;をtrueにする
//         sendReply(
//             client.getFd(), //誰に送るか
//             ":ft_irc 001 " + client.getNickname() + " :Welcome to the Internet Relay Network " + client.getPrefix()
//         );
//     }
// }
