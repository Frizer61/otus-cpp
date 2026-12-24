#pragma once

#include <array>
#include <string>

class Mlp {
public:
	static constexpr int classCount = 10;
	using Image = std::array<float, 28 * 28>;

	explicit Mlp(const std::string& modelPath);
	int predict(const Image& image) const;

private:
	static constexpr int hiddenSize = 128;
	std::array<std::array<float, hiddenSize>, std::tuple_size<Image>::value> w1_;
	std::array<std::array<float, classCount>, hiddenSize> w2_;
};
