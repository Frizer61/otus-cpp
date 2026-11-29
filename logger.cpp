#include "logger.h"

#include "bulk.h"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void writeBulk(std::ostream& output, const Bulk& bulk) {
	output << "bulk: ";
	for (std::size_t i = 0; i < bulk.commands.size(); ++i) {
		if (i > 0) {
			output << ", ";
		}
		output << bulk.commands[i];
	}
	output << '\n';
}

}

void ConsoleLogger::write(const Bulk& bulk) {
	writeBulk(std::cout, bulk);
	std::cout.flush();
}

FileLogger::FileLogger(int worker)
	: worker_(worker) {}

void FileLogger::write(const Bulk& bulk, std::time_t time) {
	std::string base = "bulk" + std::to_string(time) + "_" + std::to_string(worker_);
	std::string filename;
	do {
		filename = base + "_" + std::to_string(number_++) + ".log";
	} while (std::ifstream(filename).good());

	std::ofstream file(filename);
	if (!file) {
		throw std::runtime_error("Cannot open log file: " + filename);
	}
	writeBulk(file, bulk);
	file.close();
	if (!file) {
		throw std::runtime_error("Cannot write log file: " + filename);
	}
}
