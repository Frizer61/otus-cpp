#include "async.h"

#include <exception>
#include <iostream>
#include <limits>
#include <string>

int main(int argc, char** argv) {
	if (argc != 2) {
		std::cerr << "Usage: async N\n";
		return 1;
	}

	try {
		std::string argument = argv[1];
		if (argument.empty() || argument.find_first_not_of("0123456789") != std::string::npos) {
			std::cerr << "N must be a positive integer\n";
			return 1;
		}

		auto size = std::stoull(argument);
		if (size == 0 || size > std::numeric_limits<std::size_t>::max()) {
			std::cerr << "N must be a positive integer\n";
			return 1;
		}

		auto handle = async::connect(static_cast<std::size_t>(size));
		std::string command;
		try {
			while (std::getline(std::cin, command)) {
				command += '\n';
				async::receive(handle, command.data(), command.size());
			}
		} catch (...) {
			async::disconnect(handle);
			throw;
		}
		async::disconnect(handle);
	} catch (const std::exception& error) {
		std::cerr << error.what() << '\n';
		return 1;
	}

	return 0;
}
