##
# TUMuchData Coding Challenge 2026 - Cardinality Estimation (C++)
#

CXX      ?= g++
CXXFLAGS := -std=c++20 -O2 -g -Wall -Wextra -I.

STATISTICS_LIMIT ?= 16384
export STATISTICS_LIMIT

QUERY   ?= ../queries/having.txt
QUERIES := $(wildcard ../queries/*.txt)

run.out: main.cpp $(wildcard *.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@

## run: one query file (QUERY=../queries/having.txt)
run: run.out
	./run.out $(QUERY)

## run_all: every query file in ../queries/ (filter, group, having)
run_all: run.out
	./run.out $(QUERIES)

clean:
	rm -f *.out

.PHONY: run run_all clean
