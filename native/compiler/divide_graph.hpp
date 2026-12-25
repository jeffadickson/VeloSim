// Divides a graph of work over the threads of a simulation model.
//
// The pieces come in an order in which one thread could run them. The result keeps that property for the tasks: a task is a set
// of pieces that one lane runs without waiting in between, and the lanes only wait for tasks with lower numbers.
//
// Handing a value to another processor costs as much as hundreds of instructions, so this is about few paths between lanes
// first and about even lanes second. It works as graph partitioners do: join pieces that belong together into larger clusters,
// give clusters to lanes, then move single clusters as long as that helps.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <numeric>
#include <queue>
#include <set>
#include <utility>
#include <vector>

namespace velosim::compiler {

struct GraphPiece {
    std::uint64_t cost = 1;
    std::vector<int> from; // Earlier pieces whose results it needs
};

struct GraphCosts {
    std::uint64_t handover = 600; // Waiting for another lane, in the unit of GraphPiece::cost
    std::uint64_t transfer = 150; // Fetching what one piece of another lane has written
};

struct GraphDivision {
    std::vector<int> task;                // Of each piece
    std::vector<int> lane;                // Of each task
    std::vector<std::set<int>> needs;     // Tasks that each task needs, on any lane
    std::uint64_t total = 0, longest_path = 0, length = 0;
    std::size_t clusters = 0, crossing = 0; // Pairs of a piece and another lane that uses its result
};

class GraphDivider {
public:
    GraphDivider(const std::vector<GraphPiece>& pieces, std::size_t lanes, GraphCosts costs) : pieces_(pieces), lanes_(lanes), costs_(costs) {}

    GraphDivision divide() {
        GraphDivision result;
        const std::size_t count = pieces_.size();
        std::vector<std::uint64_t> end(count, 0);
        for (std::size_t p = 0; p < count; ++p) {
            for (int f : pieces_[p].from) end[p] = std::max(end[p], end[at(f)]);
            end[p] += pieces_[p].cost;
            result.total += pieces_[p].cost;
            result.longest_path = std::max(result.longest_path, end[p]);
        }
        // Large clusters pass little between lanes, small ones fill them evenly. Which is better depends on the design.
        GraphDivider best(pieces_, lanes_, costs_);
        double least = 0;
        for (const std::uint64_t parts : {12, 24, 60, 150, 400}) {
            coarsen(std::max<std::uint64_t>(costs_.handover, result.total / (lanes_ * parts)));
            place();
            const double now = improve();
            if (parts != 12 && now >= least) continue;
            least = now;
            best.cluster_ = cluster_;
            best.clusters_ = clusters_;
            best.rank_ = rank_;
            best.home_ = home_;
        }
        cluster_ = std::move(best.cluster_);
        clusters_ = std::move(best.clusters_);
        rank_ = std::move(best.rank_);
        home_ = std::move(best.home_);
        result.clusters = clusters_.size();
        tasks(result);
        return result;
    }

private:
    struct Cluster {
        std::uint64_t cost = 0;
        std::map<int, int> from, to; // Clusters, with the number of results that pass
    };
    static std::size_t at(int i) { return static_cast<std::size_t>(i); }

    // Clusters from `cluster_`, renumbered in an order in which they can run.
    void rebuild() {
        std::map<int, int> number;
        for (int& c : cluster_) c = number.emplace(c, static_cast<int>(number.size())).first->second;
        std::vector<Cluster> made(number.size());
        std::set<std::pair<int, int>> passed;
        for (std::size_t p = 0; p < pieces_.size(); ++p) {
            made[at(cluster_[p])].cost += pieces_[p].cost;
            for (int f : pieces_[p].from)
                if (cluster_[at(f)] != cluster_[p] && passed.emplace(f, cluster_[p]).second) {
                    ++made[at(cluster_[p])].from[cluster_[at(f)]];
                    ++made[at(cluster_[at(f)])].to[cluster_[p]];
                }
        }
        std::vector<int> waiting(made.size()), order(made.size(), -1);
        std::queue<int> ready;
        level_.assign(made.size(), 0);
        for (std::size_t c = 0; c < made.size(); ++c)
            if (!(waiting[c] = static_cast<int>(made[c].from.size()))) ready.push(static_cast<int>(c));
        std::vector<int> sorted;
        while (!ready.empty()) {
            const int c = ready.front();
            ready.pop();
            order[at(c)] = static_cast<int>(sorted.size());
            sorted.push_back(c);
            for (const auto& [t, n] : made[at(c)].to)
                if (!--waiting[at(t)]) ready.push(t);
        }
        if (sorted.size() != made.size()) std::abort(); // A circle: some join was wrong
        for (int& c : cluster_) c = order[at(c)];
        clusters_.assign(made.size(), {});
        for (std::size_t c = 0; c < made.size(); ++c) {
            Cluster& to = clusters_[at(order[c])];
            to.cost = made[c].cost;
            for (const auto& [o, n] : made[c].from) to.from[order[at(o)]] = n;
            for (const auto& [o, n] : made[c].to) to.to[order[at(o)]] = n;
        }
        for (std::size_t c = 0; c < clusters_.size(); ++c)
            for (const auto& [f, n] : clusters_[c].from) level_[c] = std::max(level_[c], level_[at(f)] + 1);
    }

    // Applies joins of clusters: `into` names another cluster or the cluster itself.
    void apply(std::vector<int>& into) {
        const auto root = [&](int c) {
            while (into[at(c)] != c) c = into[at(c)] = into[at(into[at(c)])];
            return c;
        };
        for (int& c : cluster_) c = root(c);
        rebuild();
    }

    void coarsen(std::uint64_t limit) {
        cluster_.resize(pieces_.size());
        std::iota(cluster_.begin(), cluster_.end(), 0);
        rebuild();
        for (int round = 0; round < 40; ++round) {
            const std::size_t before = clusters_.size();
            // What only one cluster uses goes to it, and what needs only one cluster too. Neither can close a circle.
            for (const bool back : {true, false}) {
                std::vector<int> into(clusters_.size());
                std::iota(into.begin(), into.end(), 0);
                std::vector<std::uint64_t> size;
                for (const Cluster& c : clusters_) size.push_back(c.cost);
                const auto root = [&](int c) {
                    while (into[at(c)] != c) c = into[at(c)];
                    return c;
                };
                const int n = static_cast<int>(clusters_.size());
                for (int i = 0; i < n; ++i) {
                    const int c = back ? n - 1 - i : i;
                    const auto& near = back ? clusters_[at(c)].to : clusters_[at(c)].from;
                    if (near.empty()) continue;
                    const int target = root(near.begin()->first);
                    if (size[at(target)] + size[at(c)] > limit ||
                        std::any_of(near.begin(), near.end(), [&](const auto& o) { return root(o.first) != target; })) continue;
                    into[at(c)] = target;
                    size[at(target)] += size[at(c)];
                }
                apply(into);
            }
            // Clusters on the same level have no path between them. Join those that share most of what they need or feed.
            std::vector<int> into(clusters_.size());
            std::iota(into.begin(), into.end(), 0);
            std::vector<char> taken(clusters_.size(), 0);
            std::vector<int> order(clusters_.size());
            std::iota(order.begin(), order.end(), 0);
            std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return clusters_[at(a)].cost < clusters_[at(b)].cost; });
            for (int c : order) {
                if (taken[at(c)]) continue;
                std::map<int, int> shared;
                const auto look = [&](const std::map<int, int>& near, bool from) {
                    for (const auto& [o, n] : near) {
                        const auto& others = from ? clusters_[at(o)].to : clusters_[at(o)].from;
                        if (others.size() > 64) continue; // Shared by all, which says nothing
                        for (const auto& [other, m] : others)
                            if (other != c && level_[at(other)] == level_[at(c)] && !taken[at(other)]) shared[other] += std::min(n, m);
                    }
                };
                look(clusters_[at(c)].from, true);
                look(clusters_[at(c)].to, false);
                int best = -1, most = 0;
                for (const auto& [o, n] : shared)
                    if (n > most && clusters_[at(o)].cost + clusters_[at(c)].cost <= limit) {
                        most = n;
                        best = o;
                    }
                if (best < 0) continue;
                into[at(c)] = best;
                taken[at(c)] = taken[at(best)] = 1;
            }
            apply(into);
            for (int parity : {0, 1}) join_neighbors(limit, parity);
            if (clusters_.size() * 100 > before * 99) break;
        }
        // What is still small and on one level goes together, neighbors in the design first.
        std::vector<int> into(clusters_.size());
        std::iota(into.begin(), into.end(), 0);
        std::map<int, std::pair<int, std::uint64_t>> open; // By level: the cluster that takes in more, and its size
        for (std::size_t p = 0; p < pieces_.size(); ++p) {
            const int c = cluster_[p];
            const std::uint64_t cost = clusters_[at(c)].cost;
            if (into[at(c)] != c || cost * 4 > limit) continue;
            const auto [place, fresh] = open.try_emplace(level_[at(c)], c, cost);
            if (fresh || place->second.first == c) continue;
            if (place->second.second + cost > limit) { place->second = {c, cost}; continue; }
            into[at(c)] = place->second.first;
            place->second.second += cost;
        }
        apply(into);
    }

    // Joins clusters with one that uses their results on the next level. Another path between the two would need a level in
    // between. Two such joins can close a circle only if each reaches the other, so a join that both reaches earlier ones
    // and is reached by them is left out. Joins on every second pair of levels don't meet.
    void join_neighbors(std::uint64_t limit, int parity) {
        struct Edge { int weight, from, to; };
        std::vector<Edge> edges;
        for (std::size_t c = 0; c < clusters_.size(); ++c)
            if (level_[c] % 2 == parity)
                for (const auto& [t, n] : clusters_[c].to)
                    if (level_[at(t)] == level_[c] + 1 && clusters_[c].cost + clusters_[at(t)].cost <= limit) edges.push_back({n, static_cast<int>(c), t});
        std::stable_sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.weight > b.weight; });
        std::vector<int> into(clusters_.size());
        std::iota(into.begin(), into.end(), 0);
        std::vector<char> joined(clusters_.size(), 0);
        for (const Edge& e : edges) {
            if (joined[at(e.from)] || joined[at(e.to)]) continue;
            // Only joins between the same two levels matter; those of other pairs of levels lie wholly before or after.
            const bool reaches = std::any_of(clusters_[at(e.from)].to.begin(), clusters_[at(e.from)].to.end(), [&](const auto& o) { return joined[at(o.first)] && level_[at(o.first)] == level_[at(e.to)]; });
            const bool reached = std::any_of(clusters_[at(e.to)].from.begin(), clusters_[at(e.to)].from.end(), [&](const auto& o) { return joined[at(o.first)] && level_[at(o.first)] == level_[at(e.from)]; });
            if (reaches && reached) continue;
            into[at(e.from)] = e.to;
            joined[at(e.from)] = joined[at(e.to)] = 1;
        }
        apply(into);
    }

    // The time that each cluster ends if the lanes run theirs in the order of `rank_`. `home_` says where.
    std::uint64_t length(std::size_t* crossing = nullptr) const {
        std::vector<std::uint64_t> end(clusters_.size(), 0), free(lanes_, 0);
        std::uint64_t last = 0;
        for (int c : rank_) {
            const Cluster& own = clusters_[at(c)];
            const int lane = home_[at(c)];
            std::uint64_t start = free[at(lane)], fetched = 0;
            for (const auto& [f, n] : own.from) {
                const bool other = home_[at(f)] != lane;
                start = std::max(start, end[at(f)] + (other ? costs_.handover : 0));
                if (other) fetched += costs_.transfer * static_cast<std::uint64_t>(n);
                if (other && crossing) *crossing += static_cast<std::size_t>(n);
            }
            last = std::max(last, end[at(c)] = free[at(lane)] = start + fetched + own.cost);
        }
        return last;
    }

    void place() {
        std::vector<std::uint64_t> behind(clusters_.size(), 0), end(clusters_.size(), 0), free(lanes_, 0);
        for (std::size_t c = clusters_.size(); c-- > 0;) {
            for (const auto& [t, n] : clusters_[c].to) behind[c] = std::max(behind[c], behind[at(t)] + costs_.transfer * static_cast<std::uint64_t>(n));
            behind[c] += clusters_[c].cost;
        }
        rank_.resize(clusters_.size());
        std::iota(rank_.begin(), rank_.end(), 0);
        std::stable_sort(rank_.begin(), rank_.end(), [&](int a, int b) { return behind[at(a)] > behind[at(b)]; });
        home_.assign(clusters_.size(), 0);
        for (int c : rank_) {
            std::uint64_t least = ~std::uint64_t{0};
            for (std::size_t lane = 0; lane < lanes_; ++lane) {
                std::uint64_t start = free[lane], fetched = 0;
                for (const auto& [f, n] : clusters_[at(c)].from) {
                    const bool other = home_[at(f)] != static_cast<int>(lane);
                    start = std::max(start, end[at(f)] + (other ? costs_.handover : 0));
                    if (other) fetched += costs_.transfer * static_cast<std::uint64_t>(n);
                }
                if (start + fetched < least) {
                    least = start + fetched;
                    home_[at(c)] = static_cast<int>(lane);
                }
            }
            end[at(c)] = free[at(home_[at(c)])] = least + clusters_[at(c)].cost;
        }
    }

    // Moves clusters to other lanes while that shortens the whole, or passes less at the same length.
    double improve() {
        const auto score = [&] {
            std::size_t crossing = 0;
            const std::uint64_t now = length(&crossing);
            return static_cast<double>(now) + static_cast<double>(crossing * costs_.transfer) / static_cast<double>(lanes_);
        };
        double best = score();
        std::uint64_t work = 400'000'000 / (clusters_.size() * 12 + 1);
        for (bool better = true; better && work;) {
            better = false;
            for (std::size_t c = 0; c < clusters_.size() && work; ++c) {
                const int old = home_[c];
                int chosen = old;
                for (int lane = 0; lane < static_cast<int>(lanes_); ++lane) {
                    if (lane == old || !work) continue;
                    --work;
                    home_[c] = lane;
                    if (const double now = score(); now < best * 0.99999) {
                        best = now;
                        chosen = lane;
                        better = true;
                    }
                }
                home_[c] = chosen;
            }
        }
        return best;
    }

    // Cuts each lane where it waits for another one, or another one for it.
    void tasks(GraphDivision& result) {
        result.length = length(&result.crossing);
        std::vector<std::vector<int>> lists(lanes_);
        std::vector<std::size_t> place(clusters_.size(), 0);
        for (int c : rank_) {
            place[at(c)] = lists[at(home_[at(c)])].size();
            lists[at(home_[at(c)])].push_back(c);
        }
        std::vector<char> starts(clusters_.size(), 0);
        for (std::size_t lane = 0; lane < lanes_; ++lane) {
            std::vector<std::size_t> known(lanes_, 0);
            for (int c : lists[lane])
                for (const auto& [f, n] : clusters_[at(c)].from) {
                    const std::size_t other = at(home_[at(f)]);
                    if (other == lane || known[other] > place[at(f)]) continue;
                    known[other] = place[at(f)] + 1;
                    starts[at(c)] = 1;
                    if (place[at(f)] + 1 < lists[other].size()) starts[at(lists[other][place[at(f)] + 1])] = 1;
                }
        }
        // `rank_` is an order in which one thread could run the clusters, so numbering tasks by their first cluster is not
        // enough: a task ends before anyone uses it, and starts after all it needs. Sort them properly.
        std::vector<int> of(clusters_.size(), 0), last(lanes_, -1), lane_of;
        for (int c : rank_) {
            int& now = last[at(home_[at(c)])];
            if (now < 0 || starts[at(c)]) {
                now = static_cast<int>(lane_of.size());
                lane_of.push_back(home_[at(c)]);
            }
            of[at(c)] = now;
        }
        std::vector<std::set<int>> next(lane_of.size());
        std::vector<int> before(lanes_, -1), waiting(lane_of.size(), 0);
        for (std::size_t t = 0; t < lane_of.size(); ++t) {
            int& b = before[at(lane_of[t])];
            if (b >= 0) next[at(b)].insert(static_cast<int>(t));
            b = static_cast<int>(t);
        }
        for (std::size_t c = 0; c < clusters_.size(); ++c)
            for (const auto& [f, n] : clusters_[c].from)
                if (of[at(f)] != of[c]) next[at(of[at(f)])].insert(of[c]);
        for (const auto& list : next)
            for (int t : list) ++waiting[at(t)];
        std::set<int> ready;
        for (std::size_t t = 0; t < lane_of.size(); ++t)
            if (!waiting[t]) ready.insert(static_cast<int>(t));
        std::vector<int> number(lane_of.size(), -1);
        while (!ready.empty()) {
            const int t = *ready.begin();
            ready.erase(ready.begin());
            number[at(t)] = static_cast<int>(result.lane.size());
            result.lane.push_back(lane_of[at(t)]);
            for (int o : next[at(t)])
                if (!--waiting[at(o)]) ready.insert(o);
        }
        if (result.lane.size() != lane_of.size()) std::abort();
        result.needs.resize(lane_of.size());
        for (std::size_t c = 0; c < clusters_.size(); ++c)
            for (const auto& [f, n] : clusters_[c].from)
                if (of[at(f)] != of[c]) result.needs[at(number[at(of[c])])].insert(number[at(of[at(f)])]);
        for (int c : cluster_) result.task.push_back(number[at(of[at(c)])]);
    }

    const std::vector<GraphPiece>& pieces_;
    const std::size_t lanes_;
    const GraphCosts costs_;
    std::vector<int> cluster_;       // Of each piece
    std::vector<Cluster> clusters_;
    std::vector<int> level_, rank_, home_;
};

} // namespace velosim::compiler
