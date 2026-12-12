#pragma once

// All your code, including helper functions, needs to go into this file
#include <cstdint>
#include <cstring>
#include <span>
#include <utility>

#include "Query.hpp"
#include "Table.hpp"


// From a table (five columns) construct statistics inside the zero-initialized region of 16 kB
void build_statistics(const Table& table, std::span<std::byte> statistics) {
    throw std::runtime_error("Your implementation goes here!");
}

// Interpret your statistics to provide a [lower, upper] cardinality estimate
std::pair<uint64_t, uint64_t> estimate(std::span<const std::byte> statistics, const Query& query) {
    throw std::runtime_error("Your implementation goes here!");
}
