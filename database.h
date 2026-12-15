#pragma once

#include <map>
#include <string>

class Database {
public:
	std::string execute(const std::string& command);

private:
	std::string select(bool intersection) const;

	std::map<int, std::string> a_;
	std::map<int, std::string> b_;
};
