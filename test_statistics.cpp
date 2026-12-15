#include "mapreduce.h"

#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

void check(bool condition, const std::string& message) {
	if (!condition) {
		throw std::runtime_error(message);
	}
}

void close(long double actual, long double expected) {
	check(std::abs(actual - expected) < 0.000001L, "Incorrect statistic");
}

template<typename Function>
void rejects(Function function) {
	bool rejected = false;
	try {
		function();
	} catch (const std::exception&) {
		rejected = true;
	}
	check(rejected, "Invalid input was accepted");
}

std::string row(const std::string& price, const std::string& name = "room") {
	return "1," + name + ",2,host,Manhattan,Midtown,40,-73,Private room," +
		price + ",1,0,,,1,365\n";
}

void testStatistics() {
	Statistics data;
	for (int value : {10, 20, 30, 40}) {
		data.add(value);
	}
	check(data.count == 4, "Incorrect count");
	close(data.mean, 25);
	close(data.variance(), 125);

	Statistics first;
	first.add(10);
	Statistics second;
	for (int value : {20, 30, 40}) {
		second.add(value);
	}
	first.merge(second);
	close(first.mean, data.mean);
	close(first.variance(), data.variance());
	first.merge(Statistics{});
	check(first.count == 4, "Empty part changed count");
	Statistics empty;
	empty.merge(first);
	close(empty.variance(), 125);
	rejects([] { Statistics{}.variance(); });

	Statistics single;
	single.add(99);
	close(single.mean, 99);
	close(single.variance(), 0);
	Statistics equal;
	for (int i = 0; i < 10; ++i) {
		equal.add(3);
	}
	close(equal.variance(), 0);

	Statistics large;
	Statistics left;
	Statistics right;
	for (int i = 0; i < 4; ++i) {
		large.add(1000000000000.L + i);
		if (i < 2) {
			left.add(1000000000000.L + i);
		} else {
			right.add(1000000000000.L + i);
		}
	}
	left.merge(right);
	close(large.mean, 1000000000001.5L);
	close(large.variance(), 1.25L);
	close(left.variance(), 1.25L);
}

void testMapper() {
	std::istringstream input(row("10", "room, with commas") +
		row("20", "\"quoted, room\"") + row("30", "name;with;semicolons"));
	auto data = mapPrices(input);
	check(data.count == 3, "Mapper lost rows");
	close(data.mean, 20);
	close(data.variance(), 200.L / 3);
	std::istringstream header(
		"id,name,host_id,host_name,neighbourhood_group,neighbourhood,latitude,longitude,"
		"room_type,price,minimum_nights,number_of_reviews,last_review,reviews_per_month,"
		"calculated_host_listings_count,availability_365\r\n" + row("0"));
	check(mapPrices(header).count == 1, "Header was not skipped");
	std::istringstream empty("\n\r\n");
	check(mapPrices(empty).count == 0, "Empty input is not empty");
	std::string last = row("12.5");
	last.pop_back();
	std::istringstream noNewline(last);
	close(mapPrices(noNewline).mean, 12.5L);
	for (const auto& price : {"", "abc", "12abc", "-1", "nan", "inf"}) {
		rejects([&] { std::istringstream bad(row(price)); mapPrices(bad); });
	}
	rejects([] { std::istringstream bad("wrong row\n"); mapPrices(bad); });
}

void testReducer() {
	std::istringstream mean("price\t1\t10\nprice\t3\t30\n");
	close(reduceStatistics(mean, false).mean, 25);
	std::istringstream variance("price\t3\t30\t200\nprice\t1\t10\t0\n");
	close(reduceStatistics(variance, true).variance(), 125);
	for (const auto& line : {"", "price 0 10", "price -1 10", "wrong 1 10",
		"price 1 abc", "price 1 10 extra"}) {
		rejects([&] { std::istringstream bad(line); reduceStatistics(bad, false); });
	}
	for (const auto& line : {"price 1 10", "price 1 10 -1", "price 1 10 0 extra"}) {
		rejects([&] { std::istringstream bad(line); reduceStatistics(bad, true); });
	}
}

int main() {
	try {
		testStatistics();
		testMapper();
		testReducer();
	} catch (const std::exception& error) {
		std::cerr << error.what() << '\n';
		return 1;
	}
	return 0;
}
