#ifndef SERVER_HPP
#define SERVER_HPP

#include "Client.hpp"

#include <vector>
#include <map>
#include <string>
#include <poll.h>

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
		void initSocket(int port);

		// Socket初期化のヘルパ関数
		void createSocket();
		void setReuseAddr();
		void bindSocket(int port);
		void listenSocket();

		// common socket operations 
		void setNonBlocking(int fd);
		// Poll management
		void registerPollfd(int fd);

		// Event loop helpers
		void updatePollEvents();
		void waitForEvents();
		void processPollEvents();

		// Event handlers
		void handleListenEvents(short revents);
		void handleClientEvent(int fd, short revents);


		void acceptClient();
		void receiveData(int fd);
		void sendData(int fd);
		void removeClient(int fd);

		void processMessages(int fd);
		void broadcast(int authorFd, const std::string &message);



	public:
		Server(int port, std::string password);
		~Server();

		void run();
};

#endif