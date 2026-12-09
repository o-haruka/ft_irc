#ifndef SERVER_HPP
#define SERVER_HPP

#include "Client.hpp"
#include "Message.hpp"

#include <vector>
#include <map>
#include <string>
#include <poll.h>
#include <netinet/in.h> // sockaddr_in, INADDR_ANY, uint16_t, htons(), htol()

#include <stdint.h> // uint16_t

class Server
{
	private:
		int							_listenFd;
		int							_nextId;
		std::string					_password;
		std::vector<struct pollfd> 	_pollFds;
		std::map<int, Client>		_clients;

		Server(const Server &other);
		Server &operator=(const Server &other);


		// Socket 初期化
		void initSocket(uint16_t port);

		// Socket初期化のヘルパ関数
		void createSocket();
		void setReuseAddr();
		void bindSocket(uint16_t port);
		void listenSocket();

		// common socket operations 
		void setNonBlocking(int fd);
		// Poll management
		void registerPollfd(int fd);

		// Event loop helpers
		void setPollEvents();
		void executePollAndSetRevents();
		void processRevents();

		// Event handlers
		void handleListenEvents(short revents);
		void handleClientEvent(int fd, short revents);


		// 新規Clientの受付処理
		void acceptClient();
		int acceptConnection();
		// void registerClient(int fd);
		void registerClient(int fd, const struct sockaddr_in &addr);


		void receiveData(int fd);
		void sendData(int fd);
		
		void removeClient(int fd);
		void unregisterPollfd(int fd);


		void processMessages(int fd);
		void broadcast(int authorFd, const std::string &message);

		// コマンド処理
		void handleCommand(int fd, const Message& msg);
		// void handle_pass_(Client& client, const std::vector<std::string>& params);
		// void handle_nick_(Client& client, const std::vector<std::string>& params);
		// void handle_user_(Client& client, const std::vector<std::string>& params);
		// void try_register_(Client &client);
		// void send_reply_(int fd, const std::string& line);

		// // PING / PONG
		// void handle_ping_(Client &client, const std::vector<std::string> &params);



	public:
		Server(uint16_t port, const std::string &password);
		~Server();

		void run();
};

#endif