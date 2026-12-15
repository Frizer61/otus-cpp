CXX = c++
CXXFLAGS = -std=c++14 -Wall -Wextra -pedantic -Werror -O2

PROGRAMS = bin/mapper_mean bin/reducer_mean bin/mapper_variance bin/reducer_variance

.PHONY: all test clean

all: $(PROGRAMS)

bin:
	mkdir -p bin

bin/mapreduce.o: mapreduce.cpp mapreduce.h statistics.h | bin
	$(CXX) $(CXXFLAGS) -c mapreduce.cpp -o $@

$(PROGRAMS): bin/%: %.cpp bin/mapreduce.o mapreduce.h statistics.h
	$(CXX) $(CXXFLAGS) $< bin/mapreduce.o -o $@

bin/test_statistics: test_statistics.cpp bin/mapreduce.o mapreduce.h statistics.h
	$(CXX) $(CXXFLAGS) $< bin/mapreduce.o -o $@

test: all bin/test_statistics
	./bin/test_statistics
	python3 test_pipeline.py bin input/AB_NYC_2019.csv

clean:
	rm -rf bin output
