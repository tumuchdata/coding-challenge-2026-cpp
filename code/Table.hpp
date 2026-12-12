#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <vector>

using Column = std::span<const uint32_t>;

// A table: five columns with the same number of rows
struct Table {
    static constexpr size_t NUM_COLUMNS = 5;
    std::array<Column, NUM_COLUMNS> columns;

    size_t num_rows() const { return columns[0].size(); }
};

[[noreturn]] inline void die(const std::string& msg) {
    std::fprintf(stderr, "error: %s\n", msg.c_str());
    std::exit(1);
}

inline std::string env_or(const char* name, const char* fallback) {
    const char* v = std::getenv(name);
    return (v && *v) ? std::string(v) : std::string(fallback);
}

struct ColumnFile {
    uint32_t num_values;
    uint32_t values[];

    std::span<const uint32_t> getValues() const {
        return {values, num_values};
    }
};

class InMemoryFile {
private:
    std::vector<char> buffer;

public:
    explicit InMemoryFile(const std::string& fileName) {
        std::ifstream file(fileName, std::ios::binary | std::ios::ate);
        if (!file) {
            std::cerr << "Failed to open file: " << fileName << std::endl;
            exit(2);
        }

        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);

        buffer.resize(size);
        if (!file.read(buffer.data(), size)) {
            std::cerr << "Failed to read file: " << fileName << std::endl;
            exit(3);
        }
    }

    const char* begin() const {
        return buffer.data();
    }

    const char* end() const {
        return buffer.data() + buffer.size();
    }

    uintptr_t size() const {
        return buffer.size();
    }
};

inline std::span<const uint32_t> getColumn(const InMemoryFile& file, const std::string& fileName) {
    const auto* column = reinterpret_cast<const ColumnFile*>(file.begin());
    if (file.size() < sizeof(ColumnFile) ||
        file.size() != sizeof(ColumnFile) + uint64_t{column->num_values} * sizeof(uint32_t)) {
        std::cerr << "Size mismatch in column file: " << fileName << std::endl;
        exit(4);
    }
    return column->getValues();
}
