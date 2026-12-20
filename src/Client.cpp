
#include "Client.hpp"

// ============================================================
// 1. Constructor / Destructor
// ============================================================
Client::Client()
    : _fd(-1),
      _authenticated(false),
      _registered(false),
	  _disconnecting(false) {}

Client::Client(int fd, const std::string &hostname)
    : _fd(fd),
      _hostname(hostname),
      _authenticated(false),
      _registered(false),
	  _disconnecting(false) {}

Client::~Client() {}

// ============================================================
// 2. Getters
// ============================================================
int Client::getFd() const {
    return _fd;
}

// int Client::getId() const
// {
// 	return _id;
// }

const std::string& Client::getHostname() const {
    return _hostname;
}

const std::string& Client::getNickname() const {
    return _nickname;
}

const std::string& Client::getUsername() const {
    return _username;
}

const std::string& Client::getRealname() const {
    return _realname;
}

std::string Client::getPrefix() const {
    return _nickname + "!" + _username + "@" + _hostname;
}

bool Client::isAuthenticated() const {
    return _authenticated;
}

bool Client::isRegistered() const {
    return _registered;
}

// ============================================================
// 3. Setters
// ============================================================
void Client::setNickname(const std::string& nick) {
    _nickname = nick;
}

void Client::setUsername(const std::string& user) {
    _username = user;
}

void Client::setRealname(const std::string& real) {
    _realname = real;
}

void Client::setAuthenticated(bool value) {
    _authenticated = value;
}

void Client::setRegistered(bool value) {
    _registered = value;
}

// ============================================================
// 4. Buffers
// ============================================================
std::string& Client::getRecvBuffer() {
    return _recvBuffer;
}

const std::string& Client::getRecvBuffer() const {
    return _recvBuffer;
}

std::string& Client::getSendBuffer() {
    return _sendBuffer;
}

const std::string& Client::getSendBuffer() const {
    return _sendBuffer;
}

// ============================================================
// 5. Disconnect
// ============================================================
bool Client::isDisconnecting() const
{
    return _disconnecting;
}

void Client::setDisconnecting(bool value)
{
    _disconnecting = value;
}
