#include "mlp.h"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

double calculateAccuracy(std::istream& input, const Mlp& model) {
	std::size_t total = 0;
	std::size_t correct = 0;
	std::string line;
	Mlp::Image image;
	while (std::getline(input, line)) {
		++total;
		std::istringstream row(line);
		int label;
		if (!(row >> label) || label < 0 || label >= Mlp::classCount) {
			throw std::runtime_error("Invalid class in CSV row " + std::to_string(total));
		}
		for (auto& pixel : image) {
			char delimiter;
			int value;
			if (!(row >> delimiter) || delimiter != ',' ||
				!(row >> value) || value < 0 || value > 255) {
				throw std::runtime_error("Invalid pixel in CSV row " + std::to_string(total));
			}
			pixel = value / 255.0f;
		}
		row >> std::ws;
		if (!row.eof()) {
			throw std::runtime_error("Extra data in CSV row " + std::to_string(total));
		}
		if (model.predict(image) == label) {
			++correct;
		}
	}
	if (input.bad()) {
		throw std::runtime_error("Cannot read CSV input");
	}
	if (total == 0) {
		throw std::runtime_error("CSV input is empty");
	}
	return static_cast<double>(correct) / total;
}

} // namespace

int main(int argc, char** argv) {
	if (argc != 3) {
		std::cerr << "Usage: " << argv[0] << " test.csv model\n";
		return 1;
	}
	try {
		std::ifstream input(argv[1]);
		if (!input) {
			throw std::runtime_error(std::string("Cannot open CSV file: ") + argv[1]);
		}
		const Mlp model(argv[2]);
		std::cout << std::setprecision(10) << calculateAccuracy(input, model) << '\n';
	} catch (const std::exception& error) {
		std::cerr << error.what() << '\n';
		return 1;
	}
	return 0;
}
