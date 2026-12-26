#ifndef COMMANDS_HPP
#define COMMANDS_HPP

#include <string>
#include <vector>

class Server;
class Client;

namespace Commands
{
	void pass(Server &server, Client &client, const std::vector<std::string> &params);
	void nick(Server &server, Client &client, const std::vector<std::string> &params);
	void user(Server &server, Client &client, const std::vector<std::string> &params);
	void quit(Server &server, Client &client, const std::vector<std::string> &params);
	void ping(Server &server, Client &client, const std::vector<std::string> &params);
	void join(Server &server, Client &client, const std::vector<std::string> &params);
	void privmsg(Server &server, Client &client, const std::vector<std::string> &params);
	void part(Server &server, Client &client, const std::vector<std::string> &params);
	void kick(Server &server, Client &client, const std::vector<std::string> &params);
	void invite(Server &server, const Client &client, const std::vector<std::string> &params);
	void topic(Server &server, Client &client, const std::vector<std::string> &params);
	void mode(Server &server, Client &client, const std::vector<std::string> &params);
}

#endif
