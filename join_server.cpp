#include "database.h"

#include <boost/asio.hpp>

#include <csignal>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

using boost::asio::ip::tcp;

class Session : public std::enable_shared_from_this<Session> {
public:
	Session(tcp::socket socket, Database& database)
		: socket_(std::move(socket)), database_(database) {}

	void read() {
		auto self = shared_from_this();
		boost::asio::async_read_until(socket_, input_, '\n',
			[self](const boost::system::error_code& error, std::size_t) {
				if (error) {
					return;
				}
				std::istream stream(&self->input_);
				std::string command;
				std::getline(stream, command);
				self->output_ = self->database_.execute(command);
				self->write();
			});
	}

private:
	void write() {
		auto self = shared_from_this();
		boost::asio::async_write(socket_, boost::asio::buffer(output_),
			[self](const boost::system::error_code& error, std::size_t) {
				if (!error) {
					self->read();
				}
			});
	}

	tcp::socket socket_;
	Database& database_;
	boost::asio::streambuf input_;
	std::string output_;
};

class Server {
public:
	Server(boost::asio::io_context& io, unsigned short port, Database& database)
		: acceptor_(io), database_(database) {
		acceptor_.open(tcp::v6());
		acceptor_.set_option(boost::asio::ip::v6_only(false));
		acceptor_.set_option(tcp::acceptor::reuse_address(true));
		acceptor_.bind(tcp::endpoint(tcp::v6(), port));
		acceptor_.listen();
	}

	void accept() {
		acceptor_.async_accept([this](const boost::system::error_code& error, tcp::socket socket) {
			if (!error) {
				std::make_shared<Session>(std::move(socket), database_)->read();
			} else if (error != boost::asio::error::connection_aborted) {
				throw boost::system::system_error(error);
			}
			accept();
		});
	}

private:
	tcp::acceptor acceptor_;
	Database& database_;
};

}

int main(int argc, char** argv) {
	if (argc != 2) {
		std::cerr << "Usage: join_server <port>\n";
		return 1;
	}
	try {
		std::string value = argv[1];
		if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos) {
			throw std::invalid_argument("Port must be an integer from 1 to 65535");
		}
		auto port = std::stoul(value);
		if (port == 0 || port > 65535) {
			throw std::out_of_range("Port must be an integer from 1 to 65535");
		}

		Database database;
		boost::asio::io_context io;
		Server server(io, static_cast<unsigned short>(port), database);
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
