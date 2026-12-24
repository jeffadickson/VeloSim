// Optional comparison for a future timed scheduler. Standalone only.
// Each process has one pending wakeup. Updating a deadline retains the
// original enqueue sequence, including when many deadlines coincide.
#include <heapforge/static_indexed_heap.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>

namespace {
constexpr unsigned capacity = 4096;
using Heap = heapforge::static_indexed_heap<unsigned, uint64_t, capacity>;
using Status = heapforge::status;
using Event = std::pair<uint64_t, unsigned>;

void require(bool condition) {
    if (!condition) std::abort();
}

// The ID is the insertion ordinal for this one-wave experiment.
uint64_t deadline(unsigned id, unsigned groups) {
    return ((id * 2654435761u) ^ 530053u) % groups;
}

std::vector<Event> ordered(unsigned groups) {
    std::map<Event, unsigned> table;
    for (unsigned i = 0; i < capacity; ++i) table.emplace(Event{deadline(i, groups), i}, i);
    for (unsigned i = 0; i < capacity; i += 3) {
        require(table.erase({deadline(i, groups), i}) == 1);
        if (i % 2) table.emplace(Event{deadline(i + 17, groups), i}, i);
    }
    std::vector<Event> trace;
    trace.reserve(capacity);
    while (!table.empty()) {
        trace.push_back(table.begin()->first);
        table.erase(table.begin());
    }
    return trace;
}

// Timestamp buckets match the older scheduler's coarse key. Handle
// cancellation lazily and merge changed deadlines by original ordinal.
std::vector<Event> bucketed(unsigned groups) {
    struct Bucket {
        std::vector<unsigned> original;
        std::vector<unsigned> updated;
    };
    std::map<uint64_t, Bucket> calendar;
    std::vector<bool> removed(capacity);
    for (unsigned i = 0; i < capacity; ++i)
        calendar[deadline(i, groups)].original.push_back(i);
    for (unsigned i = 0; i < capacity; i += 3) {
        removed[i] = true;
        if (i % 2) calendar[deadline(i + 17, groups)].updated.push_back(i);
    }
    std::vector<Event> trace;
    trace.reserve(capacity);
    while (!calendar.empty()) {
        const auto& [tick, bucket] = *calendar.begin();
        auto changed = bucket.updated.begin();
        for (unsigned id : bucket.original) {
            while (changed != bucket.updated.end() && *changed < id)
                trace.emplace_back(tick, *changed++);
            if (!removed[id]) trace.emplace_back(tick, id);
        }
        while (changed != bucket.updated.end()) trace.emplace_back(tick, *changed++);
        calendar.erase(calendar.begin());
    }
    return trace;
}

std::vector<Event> indexed(unsigned groups) {
    heapforge::ownership_domain domain;
    auto heap = std::make_unique<Heap>(domain);
    std::vector<Heap::handle_type> handles(capacity);
    for (unsigned i = 0; i < capacity; ++i)
        require(heap->try_push(i, deadline(i, groups), handles[i]) == Status::ok);
    Heap::handle_type extra;
    require(heap->try_push(0, 0, extra) == Status::full);
    for (unsigned i = 0; i < capacity; i += 3) {
        if (i % 2) require(heap->try_update(handles[i], deadline(i + 17, groups)) == Status::ok);
        else require(heap->try_erase(handles[i]) == Status::ok);
    }
    require(heap->try_update(handles[0], 1) == Status::invalid_handle);
    require(heap->validate());
    std::vector<Event> trace;
    trace.reserve(capacity);
    while (!heap->empty()) {
        unsigned id = 0;
        uint64_t tick = 0;
        require(heap->try_pop(id, tick) == Status::ok);
        trace.emplace_back(tick, id);
    }
    return trace;
}
} // namespace

int main() {
    std::printf("groups,events,heap_bytes,map_median_us,indexed_median_us,bucket_median_us\n");
    for (unsigned groups : {1u, 64u, 4096u}) {
        const auto expected = ordered(groups);
        std::array<double, 31> map_us{}, heap_us{}, bucket_us{};
        auto measure = [&](auto run) {
            const auto start = std::chrono::steady_clock::now();
            const auto actual = run(groups);
            const auto elapsed = std::chrono::steady_clock::now() - start;
            require(actual == expected);
            return std::chrono::duration<double, std::micro>(elapsed).count();
        };
        for (unsigned i = 0; i < map_us.size(); ++i) {
            if (i % 2) heap_us[i] = measure(indexed);
            else bucket_us[i] = measure(bucketed);
            map_us[i] = measure(ordered);
            if (i % 2) bucket_us[i] = measure(bucketed);
            else heap_us[i] = measure(indexed);
        }
        std::sort(map_us.begin(), map_us.end());
        std::sort(heap_us.begin(), heap_us.end());
        std::sort(bucket_us.begin(), bucket_us.end());
        std::printf("%u,%zu,%zu,%.2f,%.2f,%.2f\n", groups, expected.size(), sizeof(Heap),
                    map_us[15], heap_us[15], bucket_us[15]);
    }
}
