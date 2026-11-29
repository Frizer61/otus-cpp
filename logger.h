#pragma once

#include "ILogger.h"

#include <cstddef>
#include <ctime>

class ConsoleLogger : public ILogger {
public:
	void write(const Bulk& bulk) override;
};

class FileLogger {
public:
	explicit FileLogger(int worker);
	void write(const Bulk& bulk, std::time_t time);

private:
	int worker_;
	std::size_t number_ = 0;
};
