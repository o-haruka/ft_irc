#include "Server.hpp"

void Server::sendReply(int fd, const std::string& line) {
    std::map<int, Client>::iterator it = _clients.find(fd);
    if (it == _clients.end())
        return;

    if (line.size() > MAX_MESSAGE_LENGTH)
        it->second.getSendBuffer().append(line.substr(0, MAX_MESSAGE_LENGTH) + "\r\n");
    else
        it->second.getSendBuffer().append(line + "\r\n");
}