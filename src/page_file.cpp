#include "page_file.h"

#include <cerrno>
#include <fcntl.h>
#include <limits>
#include <stdexcept>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace key_value_store {
namespace {

int openDescriptor(const std::filesystem::path& path, int flags) {
	int fd;
	do {
		fd = ::open(path.c_str(), O_RDWR | O_CLOEXEC | flags, 0666);
	} while (fd < 0 && errno == EINTR);
	if (fd < 0) {
		const int error = errno;
		throw std::system_error(error, std::generic_category(), "open page file");
	}
	return fd;
}

off_t pageOffset(PageId id) {
	constexpr auto maxPageCount = static_cast<PageId>(std::numeric_limits<off_t>::max()) / pageSize;
	if (id >= maxPageCount) {
		throw std::overflow_error("Page offset exceeds the file size limit");
	}
	return static_cast<off_t>(id * pageSize);
}

} // namespace

PageFile PageFile::create(const std::filesystem::path& path) {
	return PageFile(openDescriptor(path, O_CREAT | O_EXCL));
}

PageFile PageFile::open(const std::filesystem::path& path) {
	return PageFile(openDescriptor(path, 0));
}

PageFile::PageFile(int fd) : fd_(fd) {
	try {
		struct stat info {};
		int result;
		do {
			result = ::fstat(fd_, &info);
		} while (result < 0 && errno == EINTR);
		if (result < 0) {
			const int error = errno;
			throw std::system_error(error, std::generic_category(), "stat page file");
		}
		if (!S_ISREG(info.st_mode) || info.st_size < 0 || info.st_size % static_cast<off_t>(pageSize) != 0) {
			throw std::runtime_error("Expected a regular file made of complete pages");
		}
		pageCount_ = static_cast<PageId>(info.st_size) / pageSize;
	} catch (...) {
		::close(fd_);
		throw;
	}
}

PageFile::~PageFile() {
	if (fd_ >= 0) {
		::close(fd_);
	}
}

PageId PageFile::pageCount() const noexcept {
	return pageCount_;
}

Page PageFile::read(PageId id) const {
	requireOpen();
	if (id >= pageCount_) {
		throw std::out_of_range("Page does not exist");
	}
	Page page;
	const auto offset = pageOffset(id);
	std::size_t transferred = 0;
	while (transferred < page.size()) {
		const auto result = ::pread(fd_, page.data() + transferred, page.size() - transferred,
			offset + static_cast<off_t>(transferred));
		if (result < 0) {
			const int error = errno;
			if (error == EINTR) {
				continue;
			}
			throw std::system_error(error, std::generic_category(), "read page");
		}
		if (result == 0) {
			throw std::runtime_error("Unexpected end of page file");
		}
		transferred += static_cast<std::size_t>(result);
	}
	return page;
}

void PageFile::write(PageId id, const Page& page) {
	requireOpen();
	if (id > pageCount_) {
		throw std::out_of_range("Cannot leave a gap between pages");
	}
	const auto offset = pageOffset(id);
	std::size_t transferred = 0;
	while (transferred < page.size()) {
		const auto result = ::pwrite(fd_, page.data() + transferred, page.size() - transferred,
			offset + static_cast<off_t>(transferred));
		if (result < 0) {
			const int error = errno;
			if (error == EINTR) {
				continue;
			}
			throw std::system_error(error, std::generic_category(), "write page");
		}
		if (result == 0) {
			throw std::system_error(std::make_error_code(std::errc::io_error), "write page made no progress");
		}
		transferred += static_cast<std::size_t>(result);
	}
	if (id == pageCount_) {
		++pageCount_;
	}
}

void PageFile::close() {
	if (fd_ < 0) {
		return;
	}
	const int fd = std::exchange(fd_, -1);
	int syncResult;
	do {
		syncResult = ::fsync(fd);
	} while (syncResult < 0 && errno == EINTR);
	const int syncError = syncResult < 0 ? errno : 0;
	const int closeResult = ::close(fd);
	const int closeError = closeResult < 0 ? errno : 0;
	if (syncError != 0) {
		throw std::system_error(syncError, std::generic_category(), "sync page file");
	}
	if (closeError != 0) {
		throw std::system_error(closeError, std::generic_category(), "close page file");
	}
}

void PageFile::requireOpen() const {
	if (fd_ < 0) {
		throw std::logic_error("Page file is closed");
	}
}

} // namespace key_value_store
