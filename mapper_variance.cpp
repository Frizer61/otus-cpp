#include "mapreduce.h"

#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

int main() {
	try {
		auto result = mapPrices(std::cin);
		if (result.count != 0) {
			std::cout << std::setprecision(std::numeric_limits<long double>::max_digits10)
				<< "price\t" << result.count << '\t' << result.mean << '\t' << result.m2 << '\n';
		}
	} catch (const std::exception& error) {
		std::cerr << error.what() << '\n';
		return 1;
	}
	return 0;
}
