#include "mlp.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

std::ifstream openWeights(const std::string& path) {
	std::ifstream input(path);
	if (!input) {
		throw std::runtime_error("Cannot open model file: " + path);
	}
	return input;
}

template <std::size_t Rows, std::size_t Columns>
void readWeights(std::istream& input, const std::string& path,
	std::array<std::array<float, Columns>, Rows>& weights) {
	std::string line;
	for (auto& row : weights) {
		if (!std::getline(input, line)) {
			throw std::runtime_error("Missing weight rows in: " + path);
		}
		std::istringstream values(line);
		for (auto& weight : row) {
			if (!(values >> weight) || !std::isfinite(weight)) {
				throw std::runtime_error("Invalid weight row in: " + path);
			}
		}
		values >> std::ws;
		if (!values.eof()) {
			throw std::runtime_error("Extra weights in a row in: " + path);
		}
	}
}

void checkModelEnd(std::istream& input, const std::string& path) {
	input >> std::ws;
	if (input.bad() || !input.eof()) {
		throw std::runtime_error("Invalid end of model file: " + path);
	}
}

} // namespace

Mlp::Mlp(const std::string& modelPath) {
	auto input = openWeights(modelPath);
	readWeights(input, modelPath, w1_);

#ifdef _WIN32
	const auto fileStart = modelPath.find_last_of("/\\");
#else
	const auto fileStart = modelPath.find_last_of('/');
#endif
	const auto nameOffset = fileStart == std::string::npos ? 0 : fileStart + 1;
	input >> std::ws;
	if (input.eof() && !input.bad() && modelPath.compare(nameOffset, std::string::npos, "w1.txt") == 0) {
		const auto secondPath = modelPath.substr(0, nameOffset) + "w2.txt";
		auto secondLayer = openWeights(secondPath);
		readWeights(secondLayer, secondPath, w2_);
		checkModelEnd(secondLayer, secondPath);
	} else {
		readWeights(input, modelPath, w2_);
		checkModelEnd(input, modelPath);
	}
}

int Mlp::predict(const Image& image) const {
	std::array<float, hiddenSize> hidden{};
	// Умножаем строку пикселей на W1 в том порядке, в котором веса записаны в файле.
	for (std::size_t pixel = 0; pixel < image.size(); ++pixel) {
		for (std::size_t neuron = 0; neuron < hidden.size(); ++neuron) {
			hidden[neuron] += image[pixel] * w1_[pixel][neuron];
		}
	}
	for (auto& value : hidden) {
		value = 1.0f / (1.0f + std::exp(-value));
	}

	std::array<float, classCount> scores{};
	for (std::size_t neuron = 0; neuron < hidden.size(); ++neuron) {
		for (std::size_t label = 0; label < scores.size(); ++label) {
			scores[label] += hidden[neuron] * w2_[neuron][label];
		}
	}
	// Softmax сохраняет порядок оценок классов.
	return static_cast<int>(std::max_element(scores.begin(), scores.end()) - scores.begin());
}
