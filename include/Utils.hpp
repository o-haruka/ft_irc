#ifndef UTILS_HPP
#define UTILS_HPP

#include <string>
#include <vector>

namespace Utils
{
	std::string              toLower(const std::string &str);
	std::vector<std::string> splitComma(const std::string &str);
}

#endif
