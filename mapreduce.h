#pragma once

#include "statistics.h"

#include <iosfwd>

Statistics mapPrices(std::istream& input);
Statistics reduceStatistics(std::istream& input, bool variance);
