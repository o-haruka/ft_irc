
#include "Client.hpp"

// ============================================================
// 1. Constructor / Destructor
// ============================================================
Client::Client()
    : _fd(-1),
      _authenticated(false),
      _registered(false) {}

Client::Client(int fd, const std::string &hostname)
    : _fd(fd),
      _hostname(hostname),
      _authenticated(false),
      _registered(false) {}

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

// #include "Client.hpp"

// #include <iostream>

// namespace {

// int failures = 0;

// void check(bool condition, const char* description) {
//     if (condition) {
//         std::cout << "[PASS] " << description << std::endl;
//     } else {
//         std::cerr << "[FAIL] " << description << std::endl;
//         ++failures;
//     }
// }

// void check_const_buffers(const Client& client) {
//     check(client.recvBuffer() == "received", "const receive buffer access");
//     check(client.sendBuffer() == "pending", "const send buffer access");
// }

// }

// int main() {
//     Client default_client;
//     check(default_client.getFd() == -1, "default constructor file descriptor");
//     check(default_client.getHostname().empty(), "default constructor hostname");
//     check(default_client.getNickname().empty(), "default constructor nickname");
//     check(default_client.getUsername().empty(), "default constructor username");
//     check(default_client.getRealname().empty(), "default constructor realname");
//     check(!default_client.isAuthenticated(), "default authentication state");
//     check(!default_client.isRegistered(), "default registration state");
//     check(default_client.getPrefix() == "!@", "default client prefix");
//     check(default_client.recvBuffer().empty(), "default receive buffer");
//     check(default_client.sendBuffer().empty(), "default send buffer");

//     Client client(42, "localhost");
//     check(client.getFd() == 42, "constructor file descriptor");
//     check(client.getHostname() == "localhost", "constructor hostname");
//     check(!client.isAuthenticated(), "constructed authentication state");
//     check(!client.isRegistered(), "constructed registration state");

//     client.setNickname("haruka");
//     client.setUsername("user");
//     client.setRealname("Haruka Omura");
//     client.setAuthenticated(true);
//     client.setRegistered(true);
//     client.recvBuffer() = "received";
//     client.sendBuffer() = "pending";

//     check(client.getNickname() == "haruka", "nickname setter and getter");
//     check(client.getUsername() == "user", "username setter and getter");
//     check(client.getRealname() == "Haruka Omura", "realname setter and getter");
//     check(client.getPrefix() == "haruka!user@localhost", "client prefix");
//     check(client.isAuthenticated(), "authentication setter and getter");
//     check(client.isRegistered(), "registration setter and getter");
//     check_const_buffers(client);

//     client.setAuthenticated(false);
//     client.setRegistered(false);
//     check(!client.isAuthenticated(), "authentication state can be cleared");
//     check(!client.isRegistered(), "registration state can be cleared");

//     if (failures != 0) {
//         std::cerr << failures << " Client test(s) failed." << std::endl;
//         return 1;
//     }

//     std::cout << "All Client tests passed." << std::endl;
//     return 0;
// }
