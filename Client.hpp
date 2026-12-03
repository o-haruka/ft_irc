#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>

class Client
{
	private:
		int	_fd;
		int _id;
		std::string _recvBuffer;
		std::string _sendBuffer;
	
	public:
		Client(int fd, int id);

		int getFd() const;
		int getId() const;

		std::string &getRecvBuffer();
		std::string &getSendBuffer();
};

#endif

