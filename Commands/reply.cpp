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

//IRC の数値応答（001 や 451, 461, 462, 464 など）は、必ず以下の共通フォーマット
//* `:<servername> <code> <target> <params...>`
void Server::sendNumericReply(const Client& client, const std::string& code, const std::string& body) {
    std::string target = client.getNickname().empty() ? "*" : client.getNickname();
    sendReply(client.getFd(), ":ft_irc " + code + " " + target + " " + body);
}
