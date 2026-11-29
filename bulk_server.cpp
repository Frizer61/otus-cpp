#include "async.h"

#include <boost/asio.hpp>

#include <array>
#include <csignal>
#include <exception>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

using boost::asio::ip::tcp;

void disconnect(async::handle_t handle) {
	try {
		async::disconnect(handle);
	} catch (const std::exception& error) {
		std::cerr << error.what() << '\n';
	}
}

class Input {
public:
	explicit Input(std::size_t bulkSize)
		: bulkSize_(bulkSize), shared_(async::connect(bulkSize)) {}

	~Input() {
		disconnect(shared_);
	}

	async::handle_t open() {
		auto handle = async::connect(bulkSize_, shared_);
		++clients_;
		return handle;
	}

	void close(async::handle_t handle) {
		disconnect(handle);
		if (--clients_ == 0) {
			try {
				async::flush(shared_);
			} catch (const std::exception& error) {
				std::cerr << error.what() << '\n';
			}
		}
	}

private:
	std::size_t bulkSize_;
	async::handle_t shared_;
	std::size_t clients_ = 0;
};

class Session : public std::enable_shared_from_this<Session> {
public:
	Session(tcp::socket socket, Input& input)
		: socket_(std::move(socket)), input_(input), handle_(input.open()) {}

	~Session() {
		input_.close(handle_);
	}

	void read() {
		auto self = shared_from_this();
		socket_.async_read_some(boost::asio::buffer(buffer_),
			[self](const boost::system::error_code& error, std::size_t size) {
				async::receive(self->handle_, self->buffer_.data(), size);
				if (!error) {
					self->read();
				}
			});
	}

private:
	tcp::socket socket_;
	Input& input_;
	async::handle_t handle_;
	std::array<char, 4096> buffer_;
};

class Server {
public:
	Server(boost::asio::io_context& io, unsigned short port, Input& input)
		: acceptor_(io), input_(input) {
		acceptor_.open(tcp::v6());
		acceptor_.set_option(boost::asio::ip::v6_only(false));
		acceptor_.set_option(tcp::acceptor::reuse_address(true));
		acceptor_.bind(tcp::endpoint(tcp::v6(), port));
		acceptor_.listen();
	}

	void accept() {
		acceptor_.async_accept([this](const boost::system::error_code& error, tcp::socket socket) {
			if (!error) {
				std::make_shared<Session>(std::move(socket), input_)->read();
			} else if (error != boost::asio::error::connection_aborted) {
				throw boost::system::system_error(error);
			}
			accept();
		});
	}

private:
	tcp::acceptor acceptor_;
	Input& input_;
};

unsigned long long positiveNumber(const std::string& value) {
	if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos) {
		throw std::invalid_argument("Port and bulk size must be positive integers");
	}
	auto number = std::stoull(value);
	if (number == 0) {
		throw std::invalid_argument("Port and bulk size must be positive integers");
	}
	return number;
}

}

int main(int argc, char** argv) {
	if (argc != 3) {
		std::cerr << "Usage: bulk_server <port> <bulk_size>\n";
		return 1;
	}

	try {
		auto port = positiveNumber(argv[1]);
		auto bulkSize = positiveNumber(argv[2]);
		if (port > 65535 || bulkSize > std::numeric_limits<std::size_t>::max()) {
			throw std::out_of_range("Port or bulk size is too large");
		}

		// Контексты клиентов уничтожаются вместе с io, пока общий контекст ещё жив.
		Input input(static_cast<std::size_t>(bulkSize));
		boost::asio::io_context io;
		Server server(io, static_cast<unsigned short>(port), input);
		boost::asio::signal_set signals(io, SIGINT, SIGTERM);
		signals.async_wait([&io](const boost::system::error_code& error, int) {
			if (!error) {
				io.stop();
			}
		});
		server.accept();
		io.run();
	} catch (const std::exception& error) {
		std::cerr << error.what() << '\n';
		return 1;
	}

	return 0;
}
