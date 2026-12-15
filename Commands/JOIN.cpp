#include "Server.hpp"
#include <iostream>

void Server::handleJoin(Client &client, const std::vector<std::string> &params)
{
	(void)client;

	if (params.empty())
		return;
	
	std::cout << "JOIN " << params[0] << std::endl;
}