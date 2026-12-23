#include "Server.hpp"

#include <iostream>
#include <sstream>
#include <exception>
#include <stdexcept>
#include <string>
#include <signal.h>

volatile sig_atomic_t g_running = 1;

/*
方針）
- ASCIIの数字のみを許容する
- 空白や符号は許容しない
- 1〜65535の範囲のみを許容する

手順：
1. 字句検証 -> 数字だけで構成されているか？
find_first_not_of()

2. 数値変換 -> int型として表現可能か？
stringstream/fail()

3. semanticな検証 -> ポート番号として有効な範囲か？
1 <= port <= 65535

*/

static uint16_t checkPort(const char *arg)
{
	int port;
	std::string str(arg);

	if (str.empty() || str.find_first_not_of("0123456789") != std::string::npos)
		throw std::invalid_argument("Invalid port format");

	std::stringstream ss(str);
	ss >> port;

	if (ss.fail() ||!ss.eof())
		throw std::invalid_argument("Invalid port format");
	if (port < 1 || port > 65535)
		throw std::out_of_range("Invalid port range");
	
	return static_cast<uint16_t>(port);
}

/*
パスワードの長さについて
理論上の最大長は、
512 - 4 - 1 - 2 = 505
*/

static std::string checkPassword(const std::string &password)
{
	// TODO: IRCプロトコルの仕様と、リファレンスIRCクライアントの挙動を確認し、
	// パスワードの許容文字と最大バイト数を決めること。
	if (password.empty())
		throw std::invalid_argument("Invalid password");

	return password;
}

static void signalHandler(int signum)
{
	(void)signum;
	g_running = 0;
}

// static void setSignal()
// {
// 	if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
// 		throw std::runtime_error("signal failed");
// 	if (signal(SIGINT, signalHandler) == SIG_ERR)
// 		throw std::runtime_error("SIGINT setup failed");
// 	if (signal(SIGTERM, signalHandler) == SIG_ERR)
// 		throw std::runtime_error("SIGTERM setup failed");
// }

static void setSignal()
{
	struct sigaction sa = {};
	//1. シグナルマスクを初期化する
	if (sigemptyset(&sa.sa_mask) == -1)
		throw std::runtime_error("sigemptyset failed");
	
	// 2. 追加フラグを設定
	sa.sa_flags = 0;

	// 3. SIGPIPEを無視する
	sa.sa_handler = SIG_IGN;
	if (sigaction(SIGPIPE, &sa, NULL) == -1)
		throw std::runtime_error("SIGPIPE setup failed");

	// 4. SIGINT / SIGTERMのハンドラを登録
	sa.sa_handler = signalHandler;

	if (sigaction(SIGINT, &sa, NULL) == -1)
		throw std::runtime_error("SIGINT setup failed");
	if (sigaction(SIGTERM, &sa, NULL) == -1)
		throw std::runtime_error("SIGTERM setup failed");

}

int main(int argc, char **argv)
{
	// 引数チェック
	if (argc != 3)
	{
		std::cerr << "Usage: ./ircserv <port> <password>"
				  << std::endl;
		return 1;
	}

	try
	{
		uint16_t port = checkPort(argv[1]);
		std::string password = checkPassword(argv[2]);
		setSignal();
		Server server(port, password);
		server.run();
	}
	catch(const std::exception& e)
	{
		std::cerr << "Error: "
				  << e.what()
				  << std::endl;
		return 1;
	}
	return 0;
}
