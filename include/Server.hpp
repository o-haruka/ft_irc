#ifndef SERVER_HPP
#define SERVER_HPP

#include "Client.hpp"
#include "Message.hpp"
#include "Channel.hpp"

#include <vector>
#include <map>
#include <string>
#include <poll.h>
#include <netinet/in.h> // sockaddr_in, INADDR_ANY, uint16_t, htons(), htol()

#include <stdint.h> // uint16_t

class Server
{
	private:
		static const std::size_t IRC_LINE_LENGTH = 512;
		static const std::size_t MAX_MESSAGE_LENGTH = IRC_LINE_LENGTH - 2; // "\r\n" を除いた1行の上限
		
		int							_listenFd;
		int							_nextId;
		std::string					_password;
		std::string                 _createdAt;
		std::vector<struct pollfd> 	_pollFds;
		std::map<int, Client>		_clients;
		std::map<std::string, Channel> _channels;		

		Server(const Server &other);
		Server &operator=(const Server &other);


		/*=====================================================
		* Server.cpp
		*
		*
		=======================================================*/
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
		void registerClient(int fd, const struct sockaddr_in &addr);


		void receiveData(int fd);
		void sendData(int fd);
		
		void removeClient(int fd);
		void unregisterPollfd(int fd);
		void removeClientFromChannels(int fd);

		void processMessages(int fd);
		void broadcast(int authorFd, const std::string &message);

		void handleCommand(int fd, const Message& msg);

		/*=====================================================
		* Commands directory
		*
		* -handleCommand()から分岐されるコマンド別の認証
		=======================================================*/
		// PASS, NICK, USER, PING
		void handlePass(Client& client, const std::vector<std::string>& params);
		void handleNick(Client& client, const std::vector<std::string>& params);
		void handleUser(Client& client, const std::vector<std::string>& params);
		void handleQuit(Client& client, const std::vector<std::string>& params);
		void handlePing(Client &client, const std::vector<std::string>& params);
		
		void tryRegister(Client &client);

		void sendReply(int fd, const std::string& line);
		void sendNumericReply(const Client &client, const std::string &code, const std::string &body);
		void broadcastToChannel(const Channel &channel, const std::string &message, int excludeFd = -1);
		void broadcastToSharedChannels(int targetFd, const std::string &message, bool includeSelf);

		// Channel commands - JOIN
		void handleJoin(Client &client, const std::vector<std::string> &params);
		void joinChannel(Client &client, const std::string &channelName, const std::string &key);
		void sendNames(const Client &client, const Channel &channel);

		// Channel commands - PART
		void handlePart(Client &client, const std::vector<std::string> &params);
		void partChannel(Client &client, const std::string &channelName, const std::string &reason);

		Channel* validateKickChannel(Client &client, const std::vector<std::string> &params);
		void handleKick(Client &client, const std::vector<std::string> &params);
		void handleTopic(Client &client, const std::vector<std::string> &params);
		void handleInvite(const Client &client, const std::vector<std::string> &params);

		// Channel commands - PRIVMSG
		void handlePrivmsg(Client &client, const std::vector<std::string> &params);
		void privmsgToClient(Client &client, const std::string &target, const std::string &text);
		void privmsgToChannel(Client &client, const std::string &taregt, const std::string &text);
		
		//* mode
		void    handleMode(Client &client, const std::vector<std::string> &params);
		Channel *resolveModeChannel(Client &client, const std::vector<std::string> &params);
		bool    hasModePermission(Client &client, const Channel &channel);
		Client  *resolveModeTarget(Client &client, const Channel &channel,
			const std::vector<std::string> &params, std::size_t &paramIndex);

		//文字列・クライアント検索ヘルパー
		static std::string	toLower(const std::string &str);
		Client				*findClientByNick(const std::string &nick);
		std::vector<std::string> splitComma(const std::string &str);

	public:
		Server(uint16_t port, const std::string &password);
		~Server();

		void run();
};

#endif
