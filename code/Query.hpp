#pragma once

#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Table.hpp"

struct Query {
    size_t filter_column = 0;  // index into Table::columns
    size_t group_column = 0;   // index into Table::columns
    size_t sum_column = 0;     // index into Table::columns
    uint32_t filter_constant = 0;
    uint64_t having_constant = 0;
};

struct QueryFile {
    std::array<std::string, Table::NUM_COLUMNS> columns;  // paths of the column files
    std::vector<Query> queries;
};

inline QueryFile read_query(const std::string& path) {
    std::ifstream in(path);
    if (!in) die("cannot open " + path);
    const std::string dir = path.substr(0, path.find_last_of('/') + 1);

    QueryFile file;
    bool have_columns = false;
    size_t line_number = 0;
    for (std::string line; std::getline(in, line);) {
        ++line_number;
        line = line.substr(0, line.find('#'));
        std::istringstream s(line);
        std::string key;
        if (!(s >> key)) continue;
        const std::string where = path + ":" + std::to_string(line_number) + ": ";
        std::vector<std::string> values;
        for (std::string value; s >> value;) values.push_back(value);

        auto constant = [&](const std::string& value, const char* name, uint64_t max) {
            errno = 0;
            char* end;
            const unsigned long long c = std::strtoull(value.c_str(), &end, 10);
            if (!std::isdigit(static_cast<unsigned char>(value[0])) || *end != '\0')
                die(where + name + " must be a non-negative integer");
            if (errno == ERANGE || c > max) die(where + name + " is too large (at most " + std::to_string(max) + ")");
            return static_cast<uint64_t>(c);
        };

        if (key == "columns") {
            if (have_columns) die(where + "duplicate columns line");
            if (values.size() != Table::NUM_COLUMNS)
                die(where + "columns needs " + std::to_string(Table::NUM_COLUMNS) + " paths, got " + std::to_string(values.size()));
            for (size_t i = 0; i < Table::NUM_COLUMNS; ++i)
                file.columns[i] = values[i][0] == '/' ? values[i] : dir + values[i];
            have_columns = true;
        } else if (key == "query") {
            if (values.size() != 5) die(where + "query needs 5 values (filter group sum x y), got " + std::to_string(values.size()));
            Query q;
            q.filter_column = constant(values[0], "filter", Table::NUM_COLUMNS - 1);
            q.group_column = constant(values[1], "group", Table::NUM_COLUMNS - 1);
            q.sum_column = constant(values[2], "sum", Table::NUM_COLUMNS - 1);
            q.filter_constant = static_cast<uint32_t>(constant(values[3], "x", UINT32_MAX));
            q.having_constant = constant(values[4], "y", UINT64_MAX);
            file.queries.push_back(q);
        } else {
            die(where + "unknown key " + key + " (expected columns or query)");
        }
    }
    if (!have_columns) die(path + ": missing columns line");
    if (file.queries.empty()) die(path + ": no queries");
    return file;
}
