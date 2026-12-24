#include "page_file.h"

#include <cstdlib>
#include <fstream>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unistd.h>
#include <vector>

namespace {

using key_value_store::Page;
using key_value_store::PageFile;

class TestDirectory {
public:
	TestDirectory() {
		auto name = (std::filesystem::temp_directory_path() / "key-value-pages-XXXXXX").string();
		if (::mkdtemp(name.data()) == nullptr) {
			throw std::runtime_error("Cannot create the test directory");
		}
		path_ = name;
	}

	~TestDirectory() {
		std::error_code error;
		std::filesystem::remove_all(path_, error);
	}

	const std::filesystem::path& path() const {
		return path_;
	}

private:
	std::filesystem::path path_;
};

void check(bool condition, const char* message) {
	if (!condition) {
		throw std::runtime_error(message);
	}
}

template <typename Error, typename Action>
void expectError(Action action, const char* message) {
	try {
		action();
	} catch (const Error&) {
		return;
	}
	throw std::runtime_error(message);
}

void testPersistence(const std::filesystem::path& path) {
	auto file = PageFile::create(path);
	Page first{};
	Page second{};
	second.back() = std::byte{0xff};
	check(file.pageCount() == 0, "A new file must be empty");
	expectError<std::out_of_range>([&] { file.read(0); }, "An empty file accepted a read");
	expectError<std::out_of_range>([&] { file.write(1, second); }, "Write accepted a gap");

	file.write(0, first);
	file.write(1, second);
	first.front() = std::byte{0x42};
	file.write(0, first);
	check(file.pageCount() == 2, "Overwriting a page changed the page count");
	file.close();
	file.close();
	expectError<std::logic_error>([&] { file.read(0); }, "A closed file accepted a read");
	check(std::filesystem::file_size(path) == 2 * key_value_store::pageSize, "Wrong file size");
	expectError<std::system_error>([&] { PageFile::create(path); }, "Create accepted an existing file");

	auto reopened = PageFile::open(path);
	check(reopened.pageCount() == 2, "Wrong page count after reopening");
	check(reopened.read(0) == first && reopened.read(1) == second, "Wrong page data after reopening");
	reopened.close();
}

void testOpenErrors(const std::filesystem::path& directory) {
	const auto missing = directory / "missing.bin";
	expectError<std::system_error>([&] { PageFile::open(missing); }, "Open accepted a missing file");
	const auto incomplete = directory / "incomplete.bin";
	std::ofstream output(incomplete, std::ios::binary);
	output.put('x');
	output.close();
	check(static_cast<bool>(output), "Could not write an incomplete test page");
	expectError<std::runtime_error>([&] { PageFile::open(incomplete); }, "Open accepted an incomplete page");
}

void testConcurrentReads(const std::filesystem::path& path) {
	auto file = PageFile::create(path);
	std::array<Page, 16> expected{};
	for (std::size_t id = 0; id < expected.size(); ++id) {
		expected[id].fill(static_cast<std::byte>(id));
		file.write(id, expected[id]);
	}

	constexpr std::size_t readerCount = 8;
	std::vector<std::future<void>> readers;
	readers.reserve(readerCount);
	std::promise<void> start;
	const auto ready = start.get_future().share();
	for (std::size_t thread = 0; thread < readerCount; ++thread) {
		readers.push_back(std::async(std::launch::async, [&, thread, ready] {
			ready.get();
			for (std::size_t i = 0; i < 1280; ++i) {
				const auto id = (i + thread) % expected.size();
				check(file.read(id) == expected[id], "Concurrent read returned the wrong page");
			}
		}));
	}
	start.set_value();
	for (auto& reader : readers) {
		reader.get();
	}
	file.close();
}

} // namespace

int main() {
	try {
		const TestDirectory directory;
		testPersistence(directory.path() / "pages.bin");
		testOpenErrors(directory.path());
		testConcurrentReads(directory.path() / "concurrent.bin");
	} catch (const std::exception& error) {
		std::cerr << error.what() << '\n';
		return 1;
	}
	return 0;
}
