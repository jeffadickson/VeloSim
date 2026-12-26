// Cells of settled logic, planned from what a run of the design has shown. Part of the generator class.
//
// `--learn-groups` makes a model with the smallest cells. It notes in a sample of its steps which of them ran, and writes that
// to a file by module, instance and signal (velosim_groups.hpp has the format). `--groups FILE` then joins the cells that mostly
// run together. The file decides only which logic shares a test. Without a usable one the model is the same as ever.

using Activity = std::array<uint64_t, 4>; // One bit for each step of the sample

struct LearnedGroups {
    std::unordered_map<std::string, Activity> signals; // By instance and signal, separated by a tab
    std::unordered_map<std::string, Activity> modules; // By module and signal, from the first instance: for new instances
    std::string problem;                               // Why the file can't be used
    bool off = false;                                  // They were not faster
};

static bool runs_in(const Activity& a, size_t step) { return a[step / 64] >> (step % 64) & 1; }

static LearnedGroups read_groups(const std::string& text) {
    LearnedGroups found;
    const auto fail = [](const char* why) {
        LearnedGroups none;
        none.problem = why;
        return none;
    };
    if (!text.starts_with("velosim-groups 1\n")) return fail("it isn't a groups file of this version");
    const size_t last = text.rfind("\nend ");
    if (last == text.npos) return fail("it is incomplete");
    uint64_t sum = 14695981039346656037ULL;
    for (const char c : std::string_view(text).substr(0, last + 1)) sum = (sum ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
    std::array<char, 17> digits{};
    std::snprintf(digits.data(), digits.size(), "%016llx", static_cast<unsigned long long>(sum));
    if (std::string_view(text).substr(last + 5) != std::string(digits.data()) + "\n") return fail("it is damaged");
    std::string module, instance;
    for (size_t at = text.find('\n') + 1; at <= last;) {
        const size_t end = text.find('\n', at);
        const std::string_view line = std::string_view(text).substr(at, end - at);
        at = end + 1;
        if (line == "off") {
            found.off = true;
            continue;
        }
        if (line.starts_with("module ")) {
            const size_t tab = line.find('\t');
            if (tab == line.npos) return fail("it is damaged");
            module = line.substr(7, tab - 7);
            instance = line.substr(tab + 1);
            continue;
        }
        if (line.size() < 66 || line[64] != ' ') return fail("it is damaged");
        Activity bits{};
        for (size_t n = 0; n < 64; ++n) {
            const char c = line[n];
            const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (digit < 0) return fail("it is damaged");
            bits[n / 16] = bits[n / 16] << 4 | static_cast<uint64_t>(digit);
        }
        const std::string signal(line.substr(65));
        // Several signals can share a name, for example the fields of a record.
        const auto [known, fresh] = found.signals.emplace(instance + "\t" + signal, bits);
        if (!fresh)
            for (size_t n = 0; n < bits.size(); ++n) known->second[n] |= bits[n];
        found.modules.emplace(module + "\t" + signal, bits);
    }
    if (found.signals.empty()) return fail("it has no signals");
    return found;
}

// Where a signal or an array is declared: module, instance and name. The last is empty for what has no name in the source.
struct Declared { std::string module, instance, name; };
template<class V> Declared declared(const V& v) const {
    Declared at;
    at.name = v.sv_name;
    if (v.scope_idx >= 0 && static_cast<size_t>(v.scope_idx) < scope_meta_.size()) at.module = scope_meta_[static_cast<size_t>(v.scope_idx)].def;
    for (int s = v.scope_idx; s >= 0 && static_cast<size_t>(s) < scope_meta_.size(); s = scope_meta_[static_cast<size_t>(s)].parent)
        at.instance = scope_meta_[static_cast<size_t>(s)].name + (at.instance.empty() ? "" : ".") + at.instance;
    for (std::string* text : {&at.module, &at.instance, &at.name})
        if (text->find_first_of("\t\n") != text->npos) at.name.clear();
    return at;
}

// What each unit writes.
std::vector<std::vector<Declared>> unit_names() const {
    std::unordered_map<int, Declared> names;
    for (const auto& s : sigs_)
        if (!s->sv_name.empty()) names.emplace(s->id, declared(*s));
    for (const auto& a : arrs_)
        if (!a->sv_name.empty()) names.emplace(a->id, declared(*a));
    std::vector<std::vector<Declared>> units(settle_units_.size());
    for (size_t u = 0; u < units.size(); ++u) {
        std::set<int> writes;
        for (int i : settle_units_[u]) {
            const auto& w = items_[static_cast<size_t>(i)]->rw.writes;
            writes.insert(w.begin(), w.end());
        }
        for (int w : writes)
            if (const auto n = names.find(w); n != names.end() && !n->second.name.empty()) units[u].push_back(n->second);
    }
    return units;
}

// What one of the smallest cells is for the plan.
struct Piece {
    std::vector<int> members; // Smallest cells
    std::set<int> to, from;   // Pieces that run after and before this one
    std::vector<std::vector<int>> read_by; // For each variable that it writes: the smallest cells elsewhere that read it
    size_t size = 0;
    double work = 0;
    Activity ran{};
    double cost = 0;
};

// Joins the pieces while that saves time. The result lists the smallest cells of each new cell, in the order to run them.
class GroupPlan {
public:
    explicit GroupPlan(std::vector<Piece> pieces) : pieces_(std::move(pieces)), home_(pieces_.size()) {
        std::iota(home_.begin(), home_.end(), 0);
        for (Piece& p : pieces_) p.cost = cost(p, open_ends(p, nullptr), nullptr);
    }

    std::vector<std::vector<int>> cells() {
        // A piece can always join the first one after it, or the last one before it: any other way between the two would lead
        // through a piece that is nearer. Pairs of one kind can't close a circle either, so a round joins many at once.
        for (int round = 0, idle = 0; round < kRounds && idle < 2; ++round) idle = join_round(round % 2 == 0) ? 0 : idle + 1;
        return divide(order());
    }

private:
    // In characters of generated code, which work() counts, too.
    static constexpr double kCompare = 600; // To compare a value with its old one and mark its readers
    static constexpr double kTest = 100;    // To test whether a cell has to run
    static constexpr double kGuess = 600;   // Added for a cell that runs every other time, whose test the processor guesses wrong
    static constexpr size_t kMost = 60000;  // Code of a cell
    static constexpr int kRounds = 40;
    static constexpr size_t kChoices = 256; // Pieces to choose the next one from
    static constexpr size_t kNeighbors = 60;

    std::vector<Piece> pieces_;
    std::vector<int> home_; // Piece of each smallest cell

    static int steps(const Activity& a) {
        int n = 0;
        for (uint64_t word : a) n += std::popcount(word);
        return n;
    }
    static Activity either(Activity a, const Activity& b) {
        for (size_t n = 0; n < a.size(); ++n) a[n] |= b[n];
        return a;
    }
    static double cost(double work, const Activity& ran, size_t compares) {
        const double share = steps(ran) / 256.0;
        return kTest + kGuess * std::min(share, 1 - share) + share * (work + kCompare * static_cast<double>(compares));
    }
    static double cost(const Piece& a, size_t compares, const Piece* b) {
        return cost(a.work + (b ? b->work : 0), b ? either(a.ran, b->ran) : a.ran, compares);
    }

    // The variables that A and B write and that others read.
    size_t open_ends(const Piece& a, const Piece* b) const {
        const Piece* const base = pieces_.data();
        size_t n = 0;
        for (const Piece* p : {&a, b}) {
            if (!p) continue;
            for (const auto& readers : p->read_by)
                n += std::ranges::any_of(readers, [&](int r) {
                    const Piece* const at = base + home_[static_cast<size_t>(r)];
                    return at != &a && at != b;
                });
        }
        return n;
    }

    // Pieces that ran in the same steps follow each other.
    std::vector<int> order() const {
        std::vector<int> waiting(pieces_.size(), 0), sorted;
        std::vector<int> ready;
        for (size_t n = 0; n < pieces_.size(); ++n) {
            waiting[n] = static_cast<int>(pieces_[n].from.size());
            if (!pieces_[n].members.empty() && !waiting[n]) ready.push_back(static_cast<int>(n));
        }
        Activity last{};
        while (!ready.empty()) {
            size_t best = ready.size() - 1;
            int least = std::numeric_limits<int>::max();
            for (size_t n = ready.size() - std::min(ready.size(), kChoices); n < ready.size(); ++n) {
                Activity apart = pieces_[static_cast<size_t>(ready[n])].ran;
                for (size_t k = 0; k < apart.size(); ++k) apart[k] ^= last[k];
                if (const int d = steps(apart); d < least) {
                    least = d;
                    best = n;
                }
            }
            const int next = std::exchange(ready[best], ready.back());
            ready.pop_back();
            sorted.push_back(next);
            last = pieces_[static_cast<size_t>(next)].ran;
            for (int v : pieces_[static_cast<size_t>(next)].to)
                if (--waiting[static_cast<size_t>(v)] == 0) ready.push_back(v);
        }
        return sorted;
    }

    bool join_round(bool forward) {
        const auto sorted = order();
        std::vector<int> at(pieces_.size(), 0);
        for (size_t n = 0; n < sorted.size(); ++n) at[static_cast<size_t>(sorted[n])] = static_cast<int>(n);
        const auto earlier = [&](int x, int y) { return at[static_cast<size_t>(x)] < at[static_cast<size_t>(y)]; };
        std::vector<bool> taken(pieces_.size(), false);
        bool joined = false;
        for (int n : sorted) {
            const Piece& a = pieces_[static_cast<size_t>(n)];
            const auto& near = forward ? a.to : a.from;
            if (taken[static_cast<size_t>(n)] || near.empty()) continue;
            const int m = forward ? *std::ranges::min_element(near, earlier) : *std::ranges::max_element(near, earlier);
            const Piece& b = pieces_[static_cast<size_t>(m)];
            if (taken[static_cast<size_t>(m)] || a.size + b.size > kMost) continue;
            const double together = cost(a, open_ends(a, &b), &b);
            if (together >= a.cost + b.cost) continue;
            join(n, m, together);
            taken[static_cast<size_t>(n)] = taken[static_cast<size_t>(m)] = joined = true;
        }
        return joined;
    }

    void join(int from, int into, double together) {
        Piece a = std::exchange(pieces_[static_cast<size_t>(from)], Piece{});
        Piece& b = pieces_[static_cast<size_t>(into)];
        for (int m : a.members) home_[static_cast<size_t>(m)] = into;
        b.members.insert(b.members.end(), a.members.begin(), a.members.end());
        b.read_by.insert(b.read_by.end(), std::make_move_iterator(a.read_by.begin()), std::make_move_iterator(a.read_by.end()));
        b.size += a.size;
        b.work += a.work;
        b.ran = either(b.ran, a.ran);
        b.cost = together;
        for (int v : a.to) {
            Piece& other = pieces_[static_cast<size_t>(v)];
            other.from.erase(from);
            if (v != into) {
                other.from.insert(into);
                b.to.insert(v);
            }
        }
        for (int v : a.from) {
            Piece& other = pieces_[static_cast<size_t>(v)];
            other.to.erase(from);
            if (v != into) {
                other.to.insert(into);
                b.from.insert(v);
            }
        }
    }

    // Neighbors in order may share a cell, too. Finds the cheapest way to divide the order.
    std::vector<std::vector<int>> divide(const std::vector<int>& sorted) const {
        std::vector<double> best(sorted.size() + 1, std::numeric_limits<double>::max());
        std::vector<size_t> start(sorted.size() + 1, 0);
        best[0] = 0;
        std::vector<int> place(pieces_.size(), 0);
        for (size_t n = 0; n < sorted.size(); ++n) place[static_cast<size_t>(sorted[n])] = static_cast<int>(n);
        // Where the last reader of each variable is. The order runs readers later, except in loops.
        std::vector<std::vector<std::pair<int, int>>> span(sorted.size());
        for (size_t n = 0; n < sorted.size(); ++n)
            for (const auto& readers : pieces_[static_cast<size_t>(sorted[n])].read_by) {
                int first = std::numeric_limits<int>::max(), last = -1;
                for (int r : readers) {
                    const int p = place[static_cast<size_t>(home_[static_cast<size_t>(r)])];
                    first = std::min(first, p);
                    last = std::max(last, p);
                }
                span[n].emplace_back(first, last);
            }
        for (size_t i = 0; i < sorted.size(); ++i) {
            Activity ran{};
            double work = 0;
            size_t size = 0;
            for (size_t j = i; j < std::min(sorted.size(), i + kNeighbors); ++j) {
                const Piece& p = pieces_[static_cast<size_t>(sorted[j])];
                size += p.size;
                if (j > i && size > kMost) break;
                ran = either(ran, p.ran);
                work += p.work;
                size_t compares = 0;
                for (size_t k = i; k <= j; ++k)
                    for (const auto& [first, last] : span[k]) compares += first < static_cast<int>(i) || last > static_cast<int>(j);
                if (const double sum = best[i] + cost(work, ran, compares); sum < best[j + 1]) {
                    best[j + 1] = sum;
                    start[j + 1] = i;
                }
            }
        }
        std::vector<std::vector<int>> found;
        for (size_t end = sorted.size(); end; end = start[end]) {
            auto& members = found.emplace_back();
            for (size_t n = start[end]; n < end; ++n) {
                const auto& m = pieces_[static_cast<size_t>(sorted[n])].members;
                members.insert(members.end(), m.begin(), m.end());
            }
        }
        std::ranges::reverse(found);
        return found;
    }
};

// Gives each piece the steps in which it ran. A new one is taken to change now and then on its own, and in half of the steps in
// which something before it does, so that it isn't joined with logic that rests. Returns whether enough of the logic is known.
bool find_activity(std::vector<Piece>& pieces, const std::vector<std::vector<int>>& units) {
    const LearnedGroups groups = opts_.random_groups ? LearnedGroups{} : read_groups(opts_.groups);
    if (!groups.problem.empty()) {
        res_.stats.groups_unused = groups.problem;
        return false;
    }
    const auto names = unit_names();
    std::vector<bool> known(pieces.size(), false);
    double all = 0, found = 0;
    for (size_t p = 0; p < pieces.size(); ++p) {
        for (int u : units[p])
            for (const Declared& d : names[static_cast<size_t>(u)]) {
                auto at = groups.signals.find(d.instance + "\t" + d.name);
                if (at == groups.signals.end()) {
                    at = groups.modules.find(d.module + "\t" + d.name);
                    if (at == groups.modules.end()) continue;
                }
                for (size_t n = 0; n < at->second.size(); ++n) pieces[p].ran[n] |= at->second[n];
                known[p] = true;
            }
        all += pieces[p].work;
        found += known[p] ? pieces[p].work : 0;
        res_.stats.groups_known += known[p];
    }
    res_.stats.groups_pieces = pieces.size();
    if (groups.off) {
        res_.stats.groups_unused = "learned ones were not faster";
        return false;
    }
    if (!opts_.random_groups && found * 2 < all) {
        res_.stats.groups_unused = "it knows less than half of this design's logic";
        return false;
    }
    uint64_t state = opts_.random_groups + 1; // Splitmix64, so that the model is the same each time
    const auto random = [&] {
        uint64_t z = state += 0x9e3779b97f4a7c15ULL;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    };
    std::vector<int> waiting(pieces.size()), ready;
    for (size_t p = 0; p < pieces.size(); ++p)
        if (!(waiting[p] = static_cast<int>(pieces[p].from.size()))) ready.push_back(static_cast<int>(p));
    while (!ready.empty()) {
        const size_t p = static_cast<size_t>(ready.back());
        ready.pop_back();
        if (!known[p])
            for (uint64_t& word : pieces[p].ran) {
                const uint64_t moved = random() & random() & random();
                if (opts_.random_groups % 2 || !opts_.random_groups) word |= moved;
            }
        for (int v : pieces[p].to) {
            const size_t next = static_cast<size_t>(v);
            if (!known[next])
                for (size_t n = 0; n < pieces[p].ran.size(); ++n) pieces[next].ran[n] |= pieces[p].ran[n] & random();
            if (--waiting[next] == 0) ready.push_back(v);
        }
    }
    return true;
}

// The table that a learning model needs to write its file: for each cell a line for each signal, with module, instance and name.
std::string learning_members() const {
    const auto names = unit_names();
    std::string o = "  static constexpr const char* _group_names[] = {\n";
    for (const auto& units : cells_) {
        std::set<std::string> lines;
        for (int u : units)
            for (const Declared& d : names[static_cast<size_t>(u)]) lines.insert(d.module + "\t" + d.instance + "\t" + d.name + "\n");
        const std::string text = std::accumulate(lines.begin(), lines.end(), std::string());
        o += "    \"";
        for (const char c : cstr(text)) o += c == '\t' ? std::string("\\t") : c == '\n' ? std::string("\\n") : std::string(1, c);
        o += "\",\n";
    }
    return o + "  };\n  vsim_rt::GroupSample _sample{_group_names, " + std::to_string(cells_.size()) + "};\n";
}
