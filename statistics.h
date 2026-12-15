#pragma once

#include <cstddef>
#include <stdexcept>

struct Statistics {
	std::size_t count = 0;
	long double mean = 0;
	long double m2 = 0;

	void add(long double value) {
		++count;
		auto delta = value - mean;
		mean += delta / count;
		m2 += delta * (value - mean);
	}

	void merge(const Statistics& other) {
		if (other.count == 0) {
			return;
		}
		if (count == 0) {
			*this = other;
			return;
		}
		auto total = count + other.count;
		auto delta = other.mean - mean;
		m2 += other.m2 + delta * delta * count * other.count / total;
		mean += delta * other.count / total;
		count = total;
	}

	long double variance() const {
		if (count == 0) {
			throw std::runtime_error("No prices in input");
		}
		return m2 / count;
	}
};
