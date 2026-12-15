#include "mapreduce.h"

#include <cmath>
#include <istream>
#include <sstream>
#include <stdexcept>
#include <string>

Statistics mapPrices(std::istream& input) {
	Statistics result;
	std::string line;
	while (std::getline(input, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty()) {
			continue;
		}
		// После цены идут шесть полей. Читаем справа, чтобы запятые в имени не мешали.
		auto end = line.size();
		for (int i = 0; i < 6; ++i) {
			if (end == 0) {
				throw std::runtime_error("Invalid dataset row");
			}
			end = line.rfind(',', end - 1);
			if (end == std::string::npos) {
				throw std::runtime_error("Invalid dataset row");
			}
		}
		if (end == 0) {
			throw std::runtime_error("Invalid dataset row");
		}
		auto begin = line.rfind(',', end - 1);
		if (begin == std::string::npos) {
			throw std::runtime_error("Invalid dataset row");
		}
		auto field = line.substr(begin + 1, end - begin - 1);
		if (line.compare(0, 3, "id,") == 0 && field == "price") {
			continue;
		}
		std::size_t parsed = 0;
		auto price = std::stold(field, &parsed);
		if (parsed != field.size() || !std::isfinite(price) || price < 0) {
			throw std::runtime_error("Invalid price: " + field);
		}
		result.add(price);
	}
	if (input.bad()) {
		throw std::runtime_error("Cannot read CSV input");
	}
	return result;
}

Statistics reduceStatistics(std::istream& input, bool variance) {
	Statistics result;
	std::string line;
	while (std::getline(input, line)) {
		if (line.empty()) {
			continue;
		}
		std::istringstream stream(line);
		std::string key;
		long long count;
		Statistics part;
		if (!(stream >> key >> count >> part.mean) || key != "price" || count <= 0) {
			throw std::runtime_error("Invalid mapper output");
		}
		if (variance && !(stream >> part.m2)) {
			throw std::runtime_error("Missing M2 in mapper output");
		}
		stream >> std::ws;
		if (!stream.eof() || !std::isfinite(part.mean) || !std::isfinite(part.m2) ||
			part.mean < 0 || part.m2 < 0) {
			throw std::runtime_error("Invalid mapper output");
		}
		part.count = static_cast<std::size_t>(count);
		result.merge(part);
	}
	if (input.bad()) {
		throw std::runtime_error("Cannot read mapper output");
	}
	if (result.count == 0) {
		throw std::runtime_error("No prices in input");
	}
	return result;
}
