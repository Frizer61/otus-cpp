#include "database.h"

#include <boost/algorithm/string.hpp>

#include <cctype>
#include <stdexcept>
#include <vector>

std::string Database::execute(const std::string& command) {
	std::vector<std::string> parts;
	boost::split(parts, command, boost::is_any_of(" "), boost::token_compress_off);
	for (const auto& part : parts) {
		if (part.empty()) {
			return "ERR invalid command\n";
		}
		for (unsigned char c : part) {
			if (std::iscntrl(c) || std::isspace(c)) {
				return "ERR invalid command\n";
			}
		}
	}

	if (parts.size() == 1 && parts[0] == "INTERSECTION") {
		return select(true);
	}
	if (parts.size() == 1 && parts[0] == "SYMMETRIC_DIFFERENCE") {
		return select(false);
	}
	bool insert = parts[0] == "INSERT" && parts.size() == 4;
	bool truncate = parts[0] == "TRUNCATE" && parts.size() == 2;
	if (!insert && !truncate) {
		return "ERR invalid command\n";
	}
	if (parts[1] != "A" && parts[1] != "B") {
		return "ERR unknown table " + parts[1] + "\n";
	}
	auto& table = parts[1] == "A" ? a_ : b_;
	if (truncate) {
		table.clear();
		return "OK\n";
	}

	int id;
	try {
		std::size_t end = 0;
		id = std::stoi(parts[2], &end);
		if (end != parts[2].size()) {
			return "ERR invalid id\n";
		}
	} catch (const std::invalid_argument&) {
		return "ERR invalid id\n";
	} catch (const std::out_of_range&) {
		return "ERR invalid id\n";
	}
	if (!table.emplace(id, parts[3]).second) {
		return "ERR duplicate " + std::to_string(id) + "\n";
	}
	return "OK\n";
}

std::string Database::select(bool intersection) const {
	std::string result;
	auto a = a_.begin();
	auto b = b_.begin();
	while (a != a_.end() || b != b_.end()) {
		if (b == b_.end() || (a != a_.end() && a->first < b->first)) {
			if (!intersection) {
				result += std::to_string(a->first) + "," + a->second + ",\n";
			}
			++a;
		} else if (a == a_.end() || b->first < a->first) {
			if (!intersection) {
				result += std::to_string(b->first) + ",," + b->second + "\n";
			}
			++b;
		} else {
			if (intersection) {
				result += std::to_string(a->first) + "," + a->second + "," + b->second + "\n";
			}
			++a;
			++b;
		}
	}
	return result + "OK\n";
}
