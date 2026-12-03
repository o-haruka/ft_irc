#include "Client.hpp"

Client::Client(int fd, int id) : _fd(fd), _id(id)
{
}

int Client::getFd() const
{
	return _fd;
}

int Client::getId() const
{
	return _id;
}

std::string &Client::getRecvBuffer()
{
	return _recvBuffer;
}

std::string &Client::getSendBuffer()
{
	return _sendBuffer;
}

