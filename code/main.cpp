// Local test driver: loads the table (five columns) named in a query file, runs build_statistics
// once (it does not see the queries), then estimate for every query of the file, computes the true
// cardinalities and scores the estimates, all in memory.
//
//   ./run.out <queries.txt>...    (format: Query.hpp)
//
// Environment:
//   STATISTICS_LIMIT  size of the statistics region in bytes (default: 16384)
//
// The official evaluation runs build_statistics and estimate in separate processes, so the
// statistics region is the only thing that carries over between them. This driver mimics that
// by handing estimate a fresh copy of the region; do not rely on global state shared between
// the two functions.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>
#include <vector>

#include "HashTable.hpp"
#include "Query.hpp"
#include "Table.hpp"
#include "User.hpp"

using Clock = std::chrono::steady_clock;

static double seconds_since(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

// "../data/sample.c0.data" -> "sample.c0"
static std::string column_name(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

// Number of groups (among the rows with filter > filter_constant) with SUM(sum) > having_constant.
static uint64_t true_cardinality(const Table& table, const Query& query) {
    const Column filter = table.columns[query.filter_column], group = table.columns[query.group_column],
                 sum = table.columns[query.sum_column];
    SumHashTable sums;
    for (size_t i = 0; i < table.num_rows(); ++i)
        if (filter[i] > query.filter_constant) sums.add(group[i], sum[i]);
    uint64_t groups = 0;
    sums.for_each([&](uint32_t, uint64_t sum) { groups += sum > query.having_constant; });
    return groups;
}

// With estimate [l, u] and true cardinality t:
//   score = 1 + (t + 1) / (t + 1 + (u - l))   if l <= t <= u
//         = 0                             otherwise (also for l > u)
// Every hit scores at least 1, an exact estimate scores 2, a range as wide as t + 1 scores 1.5.
static double score(uint64_t lower, uint64_t upper, uint64_t truth) {
    if (truth < lower || truth > upper) return 0.0;  // also covers lower > upper
    const double t = static_cast<double>(truth);
    return 1.0 + (t + 1.0) / (t + 1.0 + static_cast<double>(upper - lower));
}

int main(int argc, char** argv) {
    if (argc < 2) die(std::string("usage: ") + argv[0] + " <queries.txt>...");
    const size_t statistics_limit = std::strtoull(env_or("STATISTICS_LIMIT", "16384").c_str(), nullptr, 10);

    for (int arg = 1; arg < argc; ++arg) {
        const QueryFile file = read_query(argv[arg]);
        std::vector<InMemoryFile> files;
        for (const std::string& path : file.columns) files.emplace_back(path);
        Table table;
        for (size_t i = 0; i < Table::NUM_COLUMNS; ++i) table.columns[i] = getColumn(files[i], file.columns[i]);
        for (const Column& column : table.columns)
            if (column.size() != table.num_rows()) die("the columns have different row counts");

        auto start = Clock::now();
        std::vector<std::byte> statistics(statistics_limit);  // zero-initialized
        build_statistics(table, std::span<std::byte>(statistics));
        const double build_time = seconds_since(start);
        const std::vector<std::byte> frozen = statistics;  // the estimate phase only sees this copy

        std::printf("== %s: %zu rows, %zu queries, statistics limit %zu bytes, build %.3fs\n", argv[arg],
                    table.num_rows(), file.queries.size(), statistics_limit, build_time);
        double sum = 0.0, estimate_time = 0.0;
        size_t hits = 0;
        for (size_t i = 0; i < file.queries.size(); ++i) {
            const Query& query = file.queries[i];
            start = Clock::now();
            const auto [lower, upper] = estimate(std::span<const std::byte>(frozen), query);
            estimate_time += seconds_since(start);
            const uint64_t truth = true_cardinality(table, query);
            const double s = score(lower, upper, truth);
            sum += s;
            hits += s > 0.0;

            const std::string filter = column_name(file.columns[query.filter_column]),
                              group = column_name(file.columns[query.group_column]),
                              sum_column = column_name(file.columns[query.sum_column]);
            std::printf("%3zu  SELECT %s, SUM(%s) FROM t WHERE %s > %u GROUP BY %s HAVING SUM(%s) > %llu\n", i + 1,
                        group.c_str(), sum_column.c_str(), filter.c_str(), query.filter_constant, group.c_str(),
                        sum_column.c_str(), static_cast<unsigned long long>(query.having_constant));
            std::printf("     true %llu   estimate [%llu, %llu]   score %.2f%s\n",
                        static_cast<unsigned long long>(truth), static_cast<unsigned long long>(lower),
                        static_cast<unsigned long long>(upper), 50.0 * s, s > 0.0 ? "" : "   MISS");
        }
        const double n = static_cast<double>(file.queries.size());
        std::printf("score %.2f / 100   hit rate %.2f   estimate %.3fs\n\n", 50.0 * sum / n, hits / n, estimate_time);
    }
    return 0;
}
