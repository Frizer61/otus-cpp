#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace key_value_store {

constexpr std::size_t pageSize = 4096;
using PageId = std::uint64_t;
using Page = std::array<std::byte, pageSize>;

// Reads can run concurrently. Callers serialize writes and close against all access.
class PageFile {
public:
	static PageFile create(const std::filesystem::path& path);
	static PageFile open(const std::filesystem::path& path);

	PageFile(const PageFile&) = delete;
	PageFile& operator=(const PageFile&) = delete;
	~PageFile();

	PageId pageCount() const noexcept;
	Page read(PageId id) const;
	// An id equal to pageCount() appends a page.
	void write(PageId id, const Page& page);
	void close();

private:
	explicit PageFile(int fd);
	void requireOpen() const;

	int fd_;
	PageId pageCount_ = 0;
};

} // namespace key_value_store
