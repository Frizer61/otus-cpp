#include "async.h"

#include "bulk.h"
#include "logger.h"

#include <condition_variable>
#include <ctime>
#include <deque>
#include <exception>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace {

struct LogEntry {
	Bulk bulk;
	std::time_t time;
};

class Workers {
public:
	Workers() {
		try {
			log_ = std::thread(&Workers::run, this, 0);
			file1_ = std::thread(&Workers::run, this, 1);
			file2_ = std::thread(&Workers::run, this, 2);
		} catch (...) {
			stop();
			throw;
		}
	}

	~Workers() {
		stop();
	}

	void push(const Bulk& bulk, std::time_t time) {
		auto entry = std::make_shared<LogEntry>(LogEntry{bulk, time});
		{
			std::lock_guard<std::mutex> lock(mutex_);
			consoleQueue_.push_back(entry);
			try {
				fileQueue_.push_back(entry);
			} catch (...) {
				consoleQueue_.pop_back();
				throw;
			}
		}
		ready_.notify_all();
	}

private:
	void run(int worker) {
		ConsoleLogger console;
		FileLogger file(worker);
		auto& queue = worker == 0 ? consoleQueue_ : fileQueue_;
		for (;;) {
			std::shared_ptr<const LogEntry> entry;
			{
				std::unique_lock<std::mutex> lock(mutex_);
				ready_.wait(lock, [&] { return stopping_ || !queue.empty(); });
				if (queue.empty()) {
					return;
				}
				entry = queue.front();
				queue.pop_front();
			}

			try {
				if (worker == 0) {
					console.write(entry->bulk);
				} else {
					file.write(entry->bulk, entry->time);
				}
			} catch (const std::exception& error) {
				std::lock_guard<std::mutex> lock(mutex_);
				std::cerr << error.what() << '\n';
			}
		}
	}

	void stop() {
		{
			std::lock_guard<std::mutex> lock(mutex_);
			stopping_ = true;
		}
		ready_.notify_all();
		for (auto thread : {&log_, &file1_, &file2_}) {
			if (thread->joinable()) {
				thread->join();
			}
		}
	}

	std::mutex mutex_;
	std::condition_variable ready_;
	std::deque<std::shared_ptr<const LogEntry>> consoleQueue_;
	std::deque<std::shared_ptr<const LogEntry>> fileQueue_;
	bool stopping_ = false;
	std::thread log_;
	std::thread file1_;
	std::thread file2_;
};

std::mutex connectionsMutex;
std::weak_ptr<Workers> workers;

class Context : public ILogger {
public:
	Context(std::size_t size, const std::shared_ptr<Workers>& output, Context* shared)
		: output_(output), parser_(size, shared ? &shared->parser_ : nullptr) {
		parser_.addLogger(*this);
	}

	~Context() override {
		std::lock_guard<std::mutex> lock(connectionsMutex);
		output_.reset();
	}

	void receive(const char* data, std::size_t size) {
		if (size == 0) {
			return;
		}
		auto previousSize = pending_.size();
		pending_.append(data, size);
		std::size_t start = 0;
		for (auto end = pending_.find('\n', previousSize); end != std::string::npos;
			end = pending_.find('\n', start)) {
			parser_.process(pending_.substr(start, end - start));
			start = end + 1;
		}
		pending_.erase(0, start);
	}

	void finish() {
		if (!pending_.empty()) {
			parser_.process(pending_);
		}
		parser_.finish();
	}

	void flush() {
		parser_.finish();
	}

	void onBulkStart() override {
		time_ = std::time(nullptr);
	}

	void write(const Bulk& bulk) override {
		output_->push(bulk, time_);
	}

private:
	std::shared_ptr<Workers> output_;
	BulkParser parser_;
	std::string pending_;
	std::time_t time_ = 0;
};

}

namespace async {

handle_t connect(std::size_t bulk) {
	return connect(bulk, nullptr);
}

handle_t connect(std::size_t bulk, handle_t shared) {
	std::lock_guard<std::mutex> lock(connectionsMutex);
	auto output = workers.lock();
	if (!output) {
		output = std::make_shared<Workers>();
		workers = output;
	}
	return new Context(bulk, output, static_cast<Context*>(shared));
}

void receive(handle_t handle, const char* data, std::size_t size) {
	static_cast<Context*>(handle)->receive(data, size);
}

void flush(handle_t handle) {
	static_cast<Context*>(handle)->flush();
}

void disconnect(handle_t handle) {
	std::unique_ptr<Context> context(static_cast<Context*>(handle));
	context->finish();
}

}
