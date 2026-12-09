#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>

/* 
サーバがクライアントの通信
*/
class Client
{
	private:
		int	_fd;
		int _id;
		std::string _recvBuffer; // このClientから受信したデータ
		std::string _sendBuffer; // このClientへ送信する予定のデータ
	
	public:
		Client(int fd, int id);

		int getFd() const;
		int getId() const;

		std::string &getRecvBuffer();
		std::string &getSendBuffer();
};

#endif

