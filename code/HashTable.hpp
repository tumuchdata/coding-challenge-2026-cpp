#pragma once

#include <cstdint>
#include <vector>

// Open addressing hash table (linear probing) from uint32 keys to uint64 sums. The capacity is a
// power of two and doubles whenever the table becomes half full.
class SumHashTable {
public:
    explicit SumHashTable(size_t initial_capacity = 1024) {
        size_t capacity = 16;
        while (capacity < initial_capacity) capacity *= 2;
        allocate(capacity);
    }

    void add(uint32_t key, uint64_t value) {
        if (key == EMPTY) {
            empty_key_sum += value;
            empty_key_present = true;
            return;
        }
        Entry* entry = find_or_insert(key);
        entry->sum += value;
    }

    size_t size() const { return num_entries + empty_key_present; }

    template <typename F>
    void for_each(F&& f) const {
        for (const Entry& entry : entries)
            if (entry.key != EMPTY) f(entry.key, entry.sum);
        if (empty_key_present) f(EMPTY, empty_key_sum);
    }

private:
    static constexpr uint32_t EMPTY = UINT32_MAX;

    struct Entry {
        uint32_t key;
        uint64_t sum;
    };

    std::vector<Entry> entries;
    size_t mask = 0;
    unsigned shift = 0;
    size_t num_entries = 0;
    uint64_t empty_key_sum = 0;
    bool empty_key_present = false;

    void allocate(size_t capacity) {
        entries.assign(capacity, Entry{EMPTY, 0});
        mask = capacity - 1;
        shift = 64 - static_cast<unsigned>(__builtin_ctzll(capacity));
    }

    // Fibonacci hashing.
    size_t slot(uint32_t key) const {
        return static_cast<size_t>((key * 0x9E3779B97F4A7C15ull) >> shift);
    }

    Entry* find_or_insert(uint32_t key) {
        for (size_t i = slot(key);; i = (i + 1) & mask) {
            Entry& entry = entries[i];
            if (entry.key == key) return &entry;
            if (entry.key == EMPTY) {
                if (2 * (num_entries + 1) > entries.size()) {
                    grow();
                    return find_or_insert(key);
                }
                ++num_entries;
                entry.key = key;
                return &entry;
            }
        }
    }

    void grow() {
        std::vector<Entry> old = std::move(entries);
        allocate(old.size() * 2);
        for (const Entry& entry : old) {
            if (entry.key == EMPTY) continue;
            size_t i = slot(entry.key);
            while (entries[i].key != EMPTY) i = (i + 1) & mask;
            entries[i] = entry;
        }
    }
};
