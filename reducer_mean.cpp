#include "mapreduce.h"

#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

int main() {
	try {
		auto result = reduceStatistics(std::cin, false);
		std::cout << std::setprecision(std::numeric_limits<long double>::max_digits10)
			<< result.mean << '\n';
	} catch (const std::exception& error) {
		std::cerr << error.what() << '\n';
		return 1;
	}
	return 0;
}
