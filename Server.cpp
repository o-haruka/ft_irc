

#include "Server.hpp"
#include "Message.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <cstring>
#include <cctype> //std::toupper
#include <ctime>

#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h> // sockaddr_in, INADDR_ANY, uint16_t, htons(), htol()
#include <arpa/inet.h> // htons()

// for debuggin
#include <bitset>
#include <iomanip>

#include <signal.h>
extern volatile sig_atomic_t g_running;



// ====== COLOR CODE
// Reset
#define RESET       "\033[0m"

// Regular colors
#define BLACK       "\033[30m"
#define RED         "\033[31m"
#define GREEN       "\033[32m"
#define YELLOW      "\033[33m"
#define BLUE        "\033[34m"
#define MAGENTA     "\033[35m"
#define CYAN        "\033[36m"
#define WHITE       "\033[37m"
#define GRAY        "\033[90m"

// Bold colors
#define BOLD_RED     "\033[1;31m"
#define BOLD_GREEN   "\033[1;32m"
#define BOLD_YELLOW  "\033[1;33m"
#define BOLD_BLUE    "\033[1;34m"
#define BOLD_MAGENTA "\033[1;35m"
#define BOLD_CYAN    "\033[1;36m"
#define BOLD_WHITE   "\033[1;37m"

// ============================================================
// 1. Constructor / Destructor
// ============================================================


// errorの場合デストラクタが走らないのでここで_listenfdのcloseをする必要あり
Server::Server(uint16_t port, const std::string &password) :
		_listenFd(-1),
		_nextId(0),
		_password(password)
{
    // コンストラクタ内で _createdAt を1回だけ生成します。std::ctime() の返り値には末尾に \n が含まれるため、そのまま送ると IRC の1行が途中で切れてしまいます。必ず末尾の \n を除去
    std::time_t now = std::time(NULL);
    const char *timeStr = std::ctime(&now);
    _createdAt = timeStr ? timeStr : "unknown";
    if (!_createdAt.empty() && _createdAt[_createdAt.size() - 1] == '\n')
        _createdAt.erase(_createdAt.size() - 1);

    try
    {
        initSocket(port);
    }
    catch (...)
    {
        if (_listenFd >= 0)
            close(_listenFd);
        throw;
    }
}

Server::~Server()
{
    for (std::map<int, Client>::iterator it = _clients.begin();
         it != _clients.end(); ++it)
    {
        close(it->first);
    }

    if (_listenFd >= 0)
        close(_listenFd);
}

// ============================================================
// 2. Socket Initialization
// ============================================================

void Server::createSocket()
{    
	_listenFd = socket(AF_INET, SOCK_STREAM, 0);

    if (_listenFd == -1)
        throw std::runtime_error("socket failed");
}

void Server::setNonBlocking(int fd)
{
    if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
        throw std::runtime_error("fcntl failed");
}
// これだと既存の設定されているフラグが解除される。ircでは副作用はないが。

/*
 * fcntl()　ファイルディスクリプタを通じて、カーネルが管理しているファイルの動作設定などを取得、変更する
 * Read-Modify-Write pattern
 *
 * 既存のファイルステータスフラグを保持したまま、
 * O_NONBLOCKを有効にする。
 *
 * ハードウェアのレジスタ操作など、
 * 低レイヤプログラミングでも頻繁に用いられる。
 */

// I/O処理によってプログラムの実行が停止し続けることを防ぐ仕組み。


// void Server::setNonBlocking(int fd)
// {
// 	// Read カーネルが保持している現在のfile status flagを取得
// 	int flags = fcntl(fd, F_GETFL);

// 	if (flags == -1)
// 		throw std::runtime_error("fcntl F_GETFL failed");


// 	std::cout << BOLD_GREEN << "== SET NON-BLOCKING ==" << RESET << std::endl;
// 	std::cout << "[Before] " << std::setw(5) << flags
// 			  << " : " << std::bitset<16>(flags)
// 			  << std::endl;

// 	// modify ユーザ空間でフラグを変更する
// 	flags = flags | O_NONBLOCK;
// 	// flags |= O_NONBLOCKと書いてもよい

// 	std::cout << "[Modify] " << std::setw(5) << flags
// 			  << " : " << std::bitset<16>(flags)
// 			  << std::endl;

// 	// write 変更後のフラグをカーネルに書き戻す
// 	if (fcntl(fd, F_SETFL, flags) == -1)
// 		throw std::runtime_error("fcntl F_SETFL failed");
	
// 	// verify
// 	int actual = fcntl(fd, F_GETFL);
// 	if (actual == -1)
// 		throw std::runtime_error("fcntl F_GETFL failed");

// 	std::cout << "[After]  " << std::setw(5) << actual
// 			  << " : " << std::bitset<16>(actual)
// 			  << std::endl;
// }

void Server::setReuseAddr()
{
	int opt = 1;

    if (setsockopt(_listenFd, SOL_SOCKET,
                   SO_REUSEADDR, &opt, sizeof(opt)) == -1)
    {
        throw std::runtime_error("setsockopt failed");
    }
}

void Server::bindSocket(uint16_t port)
{
    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

	if (bind(_listenFd,
        reinterpret_cast<struct sockaddr *>(&addr),
        sizeof(addr)) == -1)
    {
        throw std::runtime_error("bind failed");
    }
}

void Server::listenSocket()
{
	if (listen(_listenFd, SOMAXCONN) == -1)
        throw std::runtime_error("listen failed");

}
/*
* これからpoll()で監視したいファイルディスクリプタを
* 監視対象リストに追加する
*/
void Server::registerPollfd(int fd)
{
	struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = POLLIN;
    pfd.revents = 0;

    _pollFds.push_back(pfd);
}

void Server::initSocket(uint16_t port)
{
    // 1. Create socket
	createSocket();
    // 2. Set non-blocking mode
    setNonBlocking(_listenFd);
    // 3. Allow address reuse
	setReuseAddr();
    // 5. Bind socket
	bindSocket(port);
    // 6. Listen
	listenSocket();
    // 7. Register listening socket in poll
	registerPollfd(_listenFd);

    std::cout << "Listening on port "
              << port << std::endl;
}

// ============================================================
// 3. Event Loop
// ============================================================


/*　　　　意味　				 対応する処理	
POLLIN 読み取り可能				recv(), accept()
POLLOUT 書き込み可能 			send()
POLLERR エラーが発生した		エラー処理
POLLHUP ハングアップが発生した   切断処理
POLLNVAL 無効なfd				エラー処理

定数	10進数	2進数
POLLIN	1	00000001
POLLPRI	2	00000010
POLLOUT	4	00000100
POLLERR	8	00001000
POLLHUP	16	00010000
POLLNVAL	32	00100000
*/

/*
1. すべてのfdに対してPOLLINを設定
2. Listening socketであればそれ以上何もしない
3. Client socketで未送信データがあればPOLLOUTを追加
*/

void Server::setPollEvents()
{
    for (std::size_t i = 0; i < _pollFds.size(); ++i)
    {
        _pollFds[i].events = POLLIN;

		// _pollFds[i]番目に登録されているfd番号を入れる
        int fd = _pollFds[i].fd;

		// もしサーバsocketだったら何も変更しない
        if (fd == _listenFd)
            continue;

		// key : ファイルディスクリプタ
		// value: Clientオブジェクト
        std::map<int, Client>::iterator it;

        it = _clients.find(fd);

	
		if (it != _clients.end())
		{
			Client &client = it->second;
			bool isEmpty = client.getSendBuffer().empty();

			if (!isEmpty)
			{
				_pollFds[i].events |= POLLOUT;
			}
		}

		// fdに対してクライアントが存在するか？
		// Clientのオブジェクトの中身の送信バッファは空ではないか？
        // if (it != _clients.end()
        //     && !it->second.getSendBuffer().empty())
        // {
        //     _pollFds[i].events |= POLLOUT;
        // }
    }
}

/*
どこから操作するか -> &_pollFds[0]
どこまで操作するか -> _pollfds.size()

fds[i].fdを確認
fds[i].eventsを参照
fds[i].reventsに結果を書き込む

*/
void Server::executePollAndSetRevents()
{
	int ready = poll(
		&_pollFds[0],
		_pollFds.size(),
		1000
	);

	if (ready == -1 && g_running)
		throw std::runtime_error("poll failed");
}

void Server::handleListenEvents(short revents)
{
	if (revents & (POLLERR | POLLHUP | POLLNVAL))
		throw std::runtime_error("listen socket failed");

	if (revents & POLLIN)
		acceptClient();
}

void Server::handleClientEvent(int fd, short revents)
{
	// 致命的な異常を優先して処理する
	if (revents & (POLLERR | POLLNVAL))
	{
		removeClient(fd);
		return ;
	}

	// 未読データの受信を切断処理よりも優先する
	if (revents & POLLIN)
		receiveData(fd);
	else if (revents & POLLHUP)
		removeClient(fd);

	// 処理によって変化したClientの状態を再確認する
	if (_clients.find(fd) == _clients.end())
		return ;

	// Clientが存在していれば送信処理を行う
	if (revents & POLLOUT)
		sendData(fd);

}

// static void debugPollEvent(int fd, short revents)
// {
// 	if (revents == 0)
// 		return ;

// 	if (revents != 0)
// 	{
// 		std::cout << BOLD_GREEN << "=== POLLイベントの確認===" << RESET << std::endl;
// 		std::cout << "[poll] fd: " << fd;

// 		if (revents & POLLIN)
// 			std::cout << " | POLLIN";

// 		if (revents & POLLOUT)
// 			std::cout << " | POLLOUT";

// 		if (revents & POLLHUP)
// 			std::cout << " | POLLHUP";

// 		if (revents & POLLERR)
// 			std::cout << " | POLLERR";

// 		if (revents & POLLNVAL)
// 			std::cout << " | POLLNVAL";

// 		std::cout << std::endl;
// 	}

// }

// 監視結果を読み取り、各ソケットにたいして　必要な処理を振り分ける
void Server::processRevents()
{
	std::size_t i = 0;

	while (i < _pollFds.size())
	{
		int fd = _pollFds[i].fd;
		short revents = _pollFds[i].revents;

		// DEBUG START
        #ifdef DEBUG
		debugPollEvent(fd, revents);
        #endif

		// Listening socket
		if (fd == _listenFd)
		{
			handleListenEvents(revents);
		}
		// Connected client socket
		else
		{
			handleClientEvent(fd, revents);
			// clientが見つからなかった場合、deleteClientされているため、
			// iのポインタは次の処理対象をすでにさしている。
			// continueによって++iを実行しない
			if (_clients.find(fd) == _clients.end())
				continue;
		}
		++i;
	}
}

void Server::run()
{
	while (g_running)
	{
		setPollEvents();
		executePollAndSetRevents();

		if (!g_running)
			break;
		processRevents();
	}
}



// ============================================================
// 4. Client Connection
// ============================================================


static void debugSocketBuffer(int fd)
{
	int sndbuf = 0;
	int rcvbuf = 0;
	socklen_t len = sizeof(int);

	if (getsockopt(fd, SOL_SOCKET, SO_SNDBUF,
					&sndbuf, &len) == -1)
	{
		std::cerr << "getsockopt SO_SNDBUF failed" << std::endl;
		return ;
	}
	len = sizeof(int);

    if (getsockopt(fd, SOL_SOCKET, SO_RCVBUF,
                   &rcvbuf, &len) == -1)
    {
        std::cerr << "getsockopt SO_RCVBUF failed" << std::endl;
        return;
    }

	std::cout << BOLD_GREEN << "=== カーネルの送受信バッファ容量を確認 ===" << RESET << std::endl;

	std::cout << "[Socket buffer] fd: " << fd << std::endl;
	std::cout << " SO_SNDBUF: " << sndbuf << " bytes" << std::endl;
	std::cout << " SO_RCVBUF: " << rcvbuf << " bytes" << std::endl;
}

// int Server::acceptConnection()
// {
// 	struct sockaddr_in addr;
// 	socklen_t len = sizeof(addr);
//     int fd = accept(
//         _listenFd,
//         reinterpret_cast<struct sockaddr *>(&addr),
//         &len);
// 	return (fd);
// }

// void Server::registerClient(int fd)
// {
// 	Client client(fd, _nextId);

// 	std::pair<int, Client> entry(fd, client);

// 	_clients.insert(entry);

// 	++_nextId;
// }

void Server::registerClient(int fd, const struct sockaddr_in &addr)
{
     //IPアドレス文字列を作って Client に渡す
    char ip[INET_ADDRSTRLEN];
    const char* ip_str = inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
    std::string hostname = (ip_str ? ip_str : "unknown");

	Client client(fd, hostname);

	std::pair<int, Client> entry(fd, client);

	_clients.insert(entry);
}

void Server::acceptClient()
{	

	struct sockaddr_in addr;
	socklen_t len = sizeof(addr);
    int fd = accept(
        _listenFd,
        reinterpret_cast<struct sockaddr *>(&addr),
        &len);
	// int fd = acceptConnection();
	if (fd == -1)
		return;
	
	// DEBUG: Kernel socket buffer
	debugSocketBuffer(fd);

    try
    {
        // 1. Set non-blocking mode
        setNonBlocking(fd);
		// 2. 新しいクライアントの登録
		registerClient(fd, addr);
        // 3. Register client socket in poll
		registerPollfd(fd);
    }
    catch (...)
    {
        _clients.erase(fd);
        close(fd);
        throw;
    }


	// あとでrefactoring...
	// 4. Notify other clients
    // std::ostringstream oss;

    // oss << "server: client "
    //     << _clients.find(fd)->second.getId()
    //     << " just arrived\n";

    // broadcast(fd, oss.str());
}

// ============================================================
// 5. Receive Data
// ============================================================

// サーバがクライアントから送られてきたデータを受信する
void Server::receiveData(int fd)
{
    char buffer[4096];

	// クライアントから届いたデータを取得
    ssize_t bytes = recv(
        fd,
        buffer,
        sizeof(buffer),
        0
    );

    if (bytes <= 0)
    {
        removeClient(fd);
        return;
    }

	// fdからmapの要素を探す
	std::map<int, Client>::iterator it;
	it = _clients.find(fd);

	// map内部のClientオブジェクトへの参照を取得する
	Client &client = it->second;

	// Client内部の受信バッファへ、受信したデータを追加する
	client.getRecvBuffer().append(buffer, bytes);

	// 改行を送らずにバッファを溢れさせる攻撃（DoS）対策
	if (client.getRecvBuffer().size() > 4096)
	{
		removeClient(fd);
		return;
	}

    // 完全なメッセージを抽出して処理する
    processMessages(fd);
}

// static void debugMessage(const Message &msg)
// {
//     // Normalize command
//     // const std::string command = normalizeCommand(msg.getCommand());

// 	std::cout << "========== Message ==========" << std::endl;
// 	std::cout << "Prefix: "
// 				<< msg.getPrefix() << std::endl;
// 	std::cout << "Command: "
// 				<< msg.getCommand() << std::endl;
// 	const std::vector<std::string> &params = msg.getParams();
// 	for (std::size_t i = 0; i < params.size(); ++i)
// 	{
// 		std::cout << "Params[" << i << "]: ";

// 		// if (command == "PASS")
// 		// 	std::cout << "********";
// 		// else
// 		// 	std::cout << params[i];
//         std::cout << params[i];

// 		std::cout << std::endl;
// 	}
// }
static void debugMessage(int fd, const Message& msg)
{
    const std::string prefix = msg.getPrefix();
    std::string cmd = msg.getCommand();
    const std::vector<std::string>& params = msg.getParams();

    std::cout << "=============================\n";
    std::cout << "fd: "     << fd << "\n";
    std::cout << "Prefix: " << prefix << "\n";
    std::cout << "cmd: "    << cmd << "\n";

    for (size_t i = 0; i < params.size(); ++i)
        std::cout << " param[" << i << "]: " << params[i] << "\n";

    std::cout << "=============================\n\n";
}

// [方針] フレーミングとパースに役割を分担する
// processMessages()  フレーミング (改行を見つけて1行を整える仕事)
// \n を見つけて切り出す → \r を削る → 空行と510バイト超えを弾く」までを担当し、改行のない純粋な1行を Message に渡す

// Message   整った1行を部品に分ける仕事 (パース)
// 分割のみ（ parsePrefix()・parseCommand()・parseParams() ）
void Server::processMessages(int fd)
{
	std::map<int, Client>::iterator it = _clients.find(fd);
	if (it == _clients.end())
		return;

	Client &client = it->second;
	std::string &buffer = client.getRecvBuffer(); // 中身を消す可能性があるので参照
	std::size_t pos;

	while ((pos = buffer.find('\n')) != std::string::npos)
	{
		// 1. '\n' の手前まで切り出し、末尾に '\r' があれば削る
		std::string message = buffer.substr(0, pos);
		if (!message.empty() && message[message.size() - 1] == '\r')
			message.erase(message.size() - 1);
			
		// 2. 処理済みの1行（'\n' まで）をバッファから削除
		buffer.erase(0, pos + 1);

		// 3. 空行をスキップ
		if (message.empty())
			continue;

		// 4. IRCの1行上限（510バイト）超えをスキップ
		if (message.size() > MAX_MESSAGE_LENGTH)
			continue;

		// 5. 改行のない綺麗な1行を Message に渡して分割してもらう
		Message msg(message);
        if(!msg.isValid()){
            std::cerr << "Invalid message\n";
            continue;
        }

        debugMessage(fd, msg);
        handleCommand(fd, msg);

		// 6. コマンド処理中にクライアントが削除されたら即抜ける
		if (_clients.find(fd) == _clients.end())
			return;

        // QUITで切断されたらループを抜ける
        if (client.isDisconnecting())
            break;
	}
}

// ============================================================
// 6. Send Data
// ============================================================

// 指定されたクライアントを覗く、全てのクライアントの送信バッファにメッセージを追加する機能
// IRC protocolのとき要変更
// void Server::broadcast(
//     int authorFd,
//     const std::string &message)
// {
//     std::map<int, Client>::iterator it;

//     for (it = _clients.begin();
//          it != _clients.end(); ++it)
//     {
//         if (it->first == authorFd)
//             continue;

//         it->second.getSendBuffer().append(message);
//     }
// }
// int fdは送る先のfd
void Server::sendData(int fd)
{
    Client &client = _clients.find(fd)->second;

    std::string &buffer = client.getSendBuffer();

    if (buffer.empty())
        return;

    ssize_t bytes = send(
        fd,
        buffer.c_str(),
        buffer.size(),
        0
    );

    if (bytes <= 0)
    {
        removeClient(fd);
        return;
    }

    // Remove only the bytes accepted by send()
    buffer.erase(0, bytes);

    // ★ ERROR を最後まで送り切ったこの瞬間に切断する
    if (buffer.empty() && client.isDisconnecting())
        removeClient(fd);
}

// ============================================================
// 7. Client Disconnection
// ============================================================


void Server::unregisterPollfd(int fd)
{
    for (std::size_t i = 0; i < _pollFds.size(); ++i)
    {
        if (_pollFds[i].fd == fd)
        {
            _pollFds.erase(_pollFds.begin() + i);
            break;
        }
    }	
}
// 削除対象のClientのリソースの解放と削除
void Server::removeClient(int fd)
{
    std::map<int, Client>::iterator it;

    it = _clients.find(fd);
    
    if (it == _clients.end())
        return;
	
		// 切断通知するときにidが必要
    // int id = it->second.getId();
    
    removeClientFromChannels(fd);

    // 1. Close socket
    close(fd);
    // 2. Remove client
    _clients.erase(it);
    // 3. Remove socket from poll
	unregisterPollfd(fd);


    // // 4. Notify other clients
    // std::ostringstream oss;

    // oss << "server: client "
    //     << id
    //     << " just left\n";

    // broadcast(fd, oss.str());
}

void Server::removeClientFromChannels(int fd)
{
    std::map<std::string, Channel>::iterator it;

    it = _channels.begin();

    while (it != _channels.end())
    {
        Channel &channel = it->second;

        if (channel.hasMember(fd))
        {
            std::cout << "[Channel] Removing fd "
                      << fd << " from "
                      << channel.getName()
                      << std::endl;
        }

        channel.removeMember(fd);
        channel.removeInvite(fd);

        if (channel.isEmpty())
        {
            std::cout << "[Channel] Deleting empty channel: "
                      << channel.getName()
                      << std::endl;

            _channels.erase(it++);
        }
        else
        {
            ++it;
        }
    }

    std::cout << "[Server] Total channels: "
              << _channels.size() << std::endl;
}


// ============================================================
// 8. Handle Command
// ============================================================
void Server::handleCommand(int fd, const Message& msg) {
    // ① 送信元の Client を名簿から安全に探す
    std::map<int, Client>::iterator it = _clients.find(fd);
    if (it == _clients.end())
        return;

    // 各コマンドの関数の第1引数に渡すので後で復元
    Client& client = it->second;

    // ② コマンド名と引数を取り出す
    const std::string& cmd = msg.getCommand();
    const std::vector<std::string>& params = msg.getParams();

    if (cmd == "PASS")
        handlePass(client, params);
    else if (cmd == "NICK")
        handleNick(client, params);
    else if (cmd == "USER")
        handleUser(client, params);
    else if (cmd == "QUIT")
        handleQuit(client, params);
    else if(!client.isRegistered()){
        // 登録完了前に他コマンド（JOIN や PRIVMSG 等）が来たら 451 で弾く
        // sendReply(fd, ":ft_irc 451 " + target + " :You have not registered");
        sendNumericReply(client, "451", ":You have not registered");
        // ! これより下のコマンドは、認証前に使用不可。
    }
    else if (cmd == "PING")
        handlePing(client, params);
    else if (cmd == "PONG"){
        // TODO: 仕様上 PONG への返信は不要（将来タイムアウト監視を入れる際にここで時刻更新）
        // handle_pong();
        // ! 登録完了後のコマンドはここより下に書く（PING / JOIN / PRIVMSG 等をここに追加）
    } else if (cmd == "JOIN")
		handleJoin(client, params);
    else if (cmd == "PRIVMSG")
        std::cout << "Execute PRIVMSG" << std::endl;
    else if (cmd == "PART")
        std::cout << "Execute PART" << std::endl;
    else if (cmd == "KICK")
        std::cout << "Execute KICK" << std::endl;
    else if (cmd == "INVITE")
        std::cout << "Execute INVITE" << std::endl;
    else if (cmd == "TOPIC")
        std::cout << "Execute TOPIC" << std::endl;
    else if (cmd == "MODE")
        std::cout << "Execute MODE" << std::endl;
    else
        std::cout << "Unknown command: " << cmd << std::endl;
}
