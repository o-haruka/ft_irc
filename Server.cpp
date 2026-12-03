

#include "Server.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>

// for debugging
#include <bitset>

#include <signal.h>
extern volatile sig_atomic_t g_running;

// ============================================================
// 1. Constructor / Destructor
// ============================================================


// errorの場合デストラクタが走らないのでここで_listenfdのcloseをする必要あり
Server::Server(int port, std::string password) :
		_listenFd(-1),
		_nextId(0),
		_password(password)
{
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

// 課題要件ではこっちを使う？
// void Server::setNonBlocking(int fd)
// {
//     if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
//         throw std::runtime_error("fcntl failed");
// }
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

void Server::setNonBlocking(int fd)
{
	// Read カーネルが保持している現在のfile status flagを取得
	int flags = fcntl(fd, F_GETFL);

	if (flags == -1)
		throw std::runtime_error("fcntl F_GETFL failed");

	std::cout << "[Before] " << flags
			  << " : " << std::bitset<16>(flags)
			  << std::endl;

	// modify ユーザ空間でフラグを変更する
	flags = flags | O_NONBLOCK;
	// flags |= O_NONBLOCKと書いてもよい

	std::cout << "[Modify] " << flags
			  << " : " << std::bitset<16>(flags)
			  << std::endl;

	// write 変更後のフラグをカーネルに書き戻す
	if (fcntl(fd, F_SETFL, flags) == -1)
		throw std::runtime_error("fcntl F_SETFL failed");
	
	// verify
	int actual = fcntl(fd, F_GETFL);
	if (actual == -1)
		throw std::runtime_error("fcntl F_GETFL failed");

	std::cout << "[After] " << actual
			  << " : " << std::bitset<16>(actual)
			  << std::endl;
}

void Server::setReuseAddr()
{
	int opt = 1;

    if (setsockopt(_listenFd, SOL_SOCKET,
                   SO_REUSEADDR, &opt, sizeof(opt)) == -1)
    {
        throw std::runtime_error("setsockopt failed");
    }
}

void Server::bindSocket(int port)
{
    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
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

void Server::initSocket(int port)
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

void Server::updatePollEvents()
{
    for (std::size_t i = 0; i < _pollFds.size(); ++i)
    {
        _pollFds[i].events = POLLIN;

        int fd = _pollFds[i].fd;

        if (fd == _listenFd)
            continue;

        std::map<int, Client>::iterator it;

        it = _clients.find(fd);

        if (it != _clients.end()
            && !it->second.getSendBuffer().empty())
        {
            _pollFds[i].events |= POLLOUT;
        }
    }
}

void Server::waitForEvents()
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
	if (revents & (POLLERR | POLLNVAL))
	{
		removeClient(fd);
		return ;
	}

	// Receive
	if (revents & POLLIN)
		receiveData(fd);
	else if (revents & POLLHUP)
		removeClient(fd);

	// Check whether the client still exists
	if (_clients.find(fd) == _clients.end())
		return ;

	// Send
	if (revents & POLLOUT)
		sendData(fd);

}

static void debugPollEvent(int fd, short revents)
{
	if (revents == 0)
		return ;

	if (revents != 0)
	{
		std::cout << "[poll] fd: " << fd;

		if (revents & POLLIN)
			std::cout << " | POLLIN";

		if (revents & POLLOUT)
			std::cout << " | POLLOUT";

		if (revents & POLLHUP)
			std::cout << " | POLLHUP";

		if (revents & POLLERR)
			std::cout << " | POLLERR";

		if (revents & POLLNVAL)
			std::cout << " | POLLNVAL";

		std::cout << std::endl;
	}

}

void Server::processPollEvents()
{
	std::size_t i = 0;

	while (i < _pollFds.size())
	{
		int fd = _pollFds[i].fd;
		short revents = _pollFds[i].revents;

		// DEBUG START
		debugPollEvent(fd, revents);

		// Listening socket
		if (fd == _listenFd)
		{
			handleListenEvents(revents);
		}
		// Connected client socket
		else
		{
			handleClientEvent(fd, revents);
			// Check whether the client still exists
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
		updatePollEvents();
		waitForEvents();

		if (!g_running)
			break;

		processPollEvents();
	}
}



// ============================================================
// 4. Client Connection
// ============================================================

void Server::acceptClient()
{
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);

    int fd = accept(
        _listenFd,
        reinterpret_cast<struct sockaddr *>(&addr),
        &len
    );

    if (fd == -1)
        return;

    try
    {
        // 1. Set non-blocking mode
        setNonBlocking(fd);

        // 2. Register client
        _clients.insert(
            std::make_pair(fd, Client(fd, _nextId))
        );

        // 3. Register client socket in poll
        struct pollfd pfd;

        pfd.fd = fd;
        pfd.events = POLLIN;
        pfd.revents = 0;

        _pollFds.push_back(pfd);
    }
    catch (...)
    {
        _clients.erase(fd);
        close(fd);
        throw;
    }

    // 4. Notify other clients
    std::ostringstream oss;

    oss << "server: client "
        << _nextId
        << " just arrived\n";

    ++_nextId;

    broadcast(fd, oss.str());
}

// ============================================================
// 5. Receive Data
// ============================================================

void Server::receiveData(int fd)
{
    char buffer[4096];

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

    Client &client = _clients.find(fd)->second;

    // Append received bytes
    client.getRecvBuffer().append(buffer, bytes);

    // Extract complete messages
    processMessages(fd);
}

void Server::processMessages(int fd)
{
    Client &client = _clients.find(fd)->second;

    std::string &buffer = client.getRecvBuffer();

    std::size_t pos;

    while ((pos = buffer.find('\n')) != std::string::npos)
    {
        // Extract one complete message
        std::string message = buffer.substr(0, pos + 1);

        // Remove extracted message
        buffer.erase(0, pos + 1);

        // Add client ID
        std::ostringstream oss;

        oss << "client "
            << client.getId()
            << ": "
            << message;

        // Queue message for other clients
        broadcast(fd, oss.str());
    }
}

// ============================================================
// 6. Send Data
// ============================================================

void Server::broadcast(
    int authorFd,
    const std::string &message)
{
    std::map<int, Client>::iterator it;

    for (it = _clients.begin();
         it != _clients.end(); ++it)
    {
        if (it->first == authorFd)
            continue;

        it->second.getSendBuffer().append(message);
    }
}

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
}

// ============================================================
// 7. Client Disconnection
// ============================================================

void Server::removeClient(int fd)
{
    std::map<int, Client>::iterator it;

    it = _clients.find(fd);

    if (it == _clients.end())
        return;

    int id = it->second.getId();

    // 1. Close socket
    close(fd);

    // 2. Remove client
    _clients.erase(it);

    // 3. Remove socket from poll
    for (std::size_t i = 0; i < _pollFds.size(); ++i)
    {
        if (_pollFds[i].fd == fd)
        {
            _pollFds.erase(_pollFds.begin() + i);
            break;
        }
    }

    // 4. Notify other clients
    std::ostringstream oss;

    oss << "server: client "
        << id
        << " just left\n";

    broadcast(fd, oss.str());
}