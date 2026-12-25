// Included inside class Gen.
//
// Divides the work of a clock cycle over threads (EmitOptions::plan_threads). The cells of settled logic and the paths between
// them are the graph: it is laid out on lanes once, and what a lane runs without waiting for another becomes a task. The
// model hands these tasks to vsim_rt::TaskPlan, which divides them over as many threads as there are at run time.
//
// A task marks the cells of a later one in words of its own (`_out`), which that task collects when it starts. So no two
// threads write the same data, and the results are the same at any number of threads. Clocked processes that only compute
// run in a second plan. Everything that prints or waits, and the commit, stays on one thread.

std::vector<int> cell_task_;                     // Of each cell. Cells of a task are neighbors, and tasks are in order.
std::vector<std::set<int>> task_after_;          // Tasks that each task needs
std::vector<std::vector<int>> task_words_;       // Words of `_run` of each task
std::vector<int> word_task_;
std::vector<size_t> word_cost_;                  // Average cost of a cell in each word
struct ClockedTask { std::string code; size_t cost; int trigger; std::set<int> writes; };
std::vector<ClockedTask> clocked_tasks_;         // What the plan for clocked processes runs
std::vector<size_t> task_cost_;

// Where a task marks the cells of later tasks: a place in `_out` for each word.
struct Outside { int task = 0; size_t first = 0; std::map<int, size_t> places; };
static constexpr unsigned kWorthDividing = 3000; // Instructions behind the first marks of a step that threads are used for

bool divides() const { return opts_.plan_threads > 1; }

// Whether an item may run on any thread: no output, time or anything else outside of the design's own variables.
bool stays_in_order(int item) const { return !only_computes(reached_code(items_[static_cast<size_t>(item)]->code)); }

struct Piece { size_t cost = 1; std::vector<int> from; }; // From earlier pieces only

// Lays pieces out on lanes, the most urgent first, and returns the task of each. Tasks are numbered in an order that respects
// what they need from each other.
std::vector<int> divide_pieces(const std::vector<Piece>& pieces, size_t lanes) const {
    constexpr uint64_t handover = 600, small = 1500;
    const size_t count = pieces.size();
    std::vector<uint64_t> behind(count, 0), end(count, 0), free(lanes, 0);
    for (size_t p = count; p-- > 0;) {
        behind[p] += pieces[p].cost;
        for (int f : pieces[p].from) behind[static_cast<size_t>(f)] = std::max(behind[static_cast<size_t>(f)], behind[p]);
    }
    std::vector<int> order(count);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return behind[static_cast<size_t>(a)] > behind[static_cast<size_t>(b)]; });
    std::vector<size_t> home(count, 0), at(count, 0);
    std::vector<std::vector<int>> lists(lanes);
    for (int p : order) {
        const Piece& piece = pieces[static_cast<size_t>(p)];
        size_t best = 0;
        uint64_t start = ~uint64_t{0};
        for (size_t lane = 0; lane < lanes; ++lane) {
            uint64_t t = free[lane];
            for (int f : piece.from) t = std::max(t, end[static_cast<size_t>(f)] + (home[static_cast<size_t>(f)] == lane ? 0 : handover));
            if (t < start) { start = t; best = lane; }
        }
        home[static_cast<size_t>(p)] = best;
        at[static_cast<size_t>(p)] = lists[best].size();
        lists[best].push_back(p);
        end[static_cast<size_t>(p)] = free[best] = start + piece.cost;
    }
    // Cut each lane where it waits for another one, or another one for it.
    std::vector<std::vector<char>> cut(lanes);
    for (size_t lane = 0; lane < lanes; ++lane) cut[lane].assign(lists[lane].size() + 1, 0);
    for (size_t lane = 0; lane < lanes; ++lane) {
        std::vector<size_t> known(lanes, 0);
        for (size_t n = 0; n < lists[lane].size(); ++n)
            for (int f : pieces[static_cast<size_t>(lists[lane][n])].from) {
                const size_t other = home[static_cast<size_t>(f)], place = at[static_cast<size_t>(f)] + 1;
                if (other == lane || known[other] >= place) continue;
                known[other] = place;
                cut[lane][n] = cut[other][place] = 1;
            }
    }
    struct Task { uint64_t cost = 0; std::vector<int> pieces; };
    std::vector<std::vector<Task>> tasks(lanes);
    for (size_t lane = 0; lane < lanes; ++lane)
        for (size_t n = 0; n < lists[lane].size(); ++n) {
            if (n == 0 || cut[lane][n]) tasks[lane].emplace_back();
            tasks[lane].back().cost += pieces[static_cast<size_t>(lists[lane][n])].cost;
            tasks[lane].back().pieces.push_back(lists[lane][n]);
        }
    // Runs the lanes on paper. Zero if they wait for each other in a circle; `sorted` gets the tasks in the order they start.
    std::vector<int> task_of(count, 0);
    const auto length = [&](std::vector<std::pair<size_t, size_t>>* sorted) -> uint64_t {
        std::vector<uint64_t> first(lanes + 1, 0);
        for (size_t lane = 0; lane < lanes; ++lane) {
            first[lane + 1] = first[lane] + tasks[lane].size();
            for (size_t n = 0; n < tasks[lane].size(); ++n)
                for (int p : tasks[lane][n].pieces) task_of[static_cast<size_t>(p)] = static_cast<int>(first[lane] + n);
        }
        std::vector<uint64_t> done(first[lanes], 0), now(lanes, 0);
        std::vector<size_t> next(lanes, 0);
        for (bool moved = true; moved;) {
            moved = false;
            for (size_t lane = 0; lane < lanes; ++lane)
                for (; next[lane] < tasks[lane].size(); ++next[lane], moved = true) {
                    const Task& task = tasks[lane][next[lane]];
                    const int self = static_cast<int>(first[lane] + next[lane]);
                    uint64_t start = now[lane];
                    bool ready = true;
                    for (int p : task.pieces)
                        for (int f : pieces[static_cast<size_t>(p)].from)
                            if (const int needed = task_of[static_cast<size_t>(f)]; needed != self && home[static_cast<size_t>(f)] != lane) {
                                ready = ready && done[static_cast<size_t>(needed)];
                                start = std::max(start, done[static_cast<size_t>(needed)] + handover);
                            }
                    if (!ready) break;
                    done[static_cast<size_t>(self)] = now[lane] = start + task.cost;
                    if (sorted) sorted->emplace_back(lane, next[lane]);
                }
        }
        for (size_t lane = 0; lane < lanes; ++lane)
            if (next[lane] != tasks[lane].size()) return 0;
        return std::max<uint64_t>(1, *std::max_element(now.begin(), now.end()));
    };
    // Small tasks join a neighbor on their lane if that makes nobody wait much longer.
    uint64_t best = length(nullptr);
    const uint64_t limit = best + best / 20;
    size_t tries = 4000;
    for (size_t lane = 0; lane < lanes; ++lane)
        for (size_t n = 0; n + 1 < tasks[lane].size() && tries;) {
            if (tasks[lane][n].cost >= small && tasks[lane][n + 1].cost >= small) { ++n; continue; }
            --tries;
            const Task a = tasks[lane][n], b = tasks[lane][n + 1];
            tasks[lane][n].cost += b.cost;
            tasks[lane][n].pieces.insert(tasks[lane][n].pieces.end(), b.pieces.begin(), b.pieces.end());
            tasks[lane].erase(tasks[lane].begin() + static_cast<std::ptrdiff_t>(n) + 1);
            if (const uint64_t now = length(nullptr); now && now <= limit) continue;
            tasks[lane][n] = a;
            tasks[lane].insert(tasks[lane].begin() + static_cast<std::ptrdiff_t>(n) + 1, b);
            ++n;
        }
    std::vector<std::pair<size_t, size_t>> sorted;
    length(&sorted);
    if (std::getenv("VELOSIM_PLAN_NOTES")) {
        size_t total = 0, edges = 0;
        for (const Piece& p : pieces) { total += p.cost; edges += p.from.size(); }
        std::fprintf(stderr, "plan: %zu pieces, %zu edges, cost %zu, longest path %llu, length on %zu lanes %llu, %zu tasks\n", count, edges, total,
                     static_cast<unsigned long long>(count ? *std::max_element(behind.begin(), behind.end()) : 0), lanes, static_cast<unsigned long long>(best), sorted.size());
    }
    std::vector<int> result(count, 0);
    for (size_t t = 0; t < sorted.size(); ++t)
        for (int p : tasks[sorted[t].first][sorted[t].second].pieces) result[static_cast<size_t>(p)] = static_cast<int>(t);
    return result;
}

// Code of a cell for a model with threads: the flag that writes to an array set is the cell's own.
static std::string own_flags(std::string code) {
    return code.find("_chg0") == std::string::npos ? code : "    bool _chg0 = false;\n" + code;
}

// Lets the first word of each task clear the marks it is about to set, and each word collect those of earlier tasks. Both
// also happen in steps on one thread, so that no mark is left over.
void collect_marks(std::vector<std::string>& parts, std::vector<Outside>& outside, std::vector<std::vector<size_t>>& incoming,
                   const std::vector<std::string>& code, const std::vector<size_t>& overhead) {
    task_words_.assign(task_after_.size(), {});
    for (size_t w = 0; w < parts.size(); ++w) task_words_[static_cast<size_t>(word_task_[w])].push_back(static_cast<int>(w));
    for (size_t w = 0; w < parts.size(); ++w) {
        std::string head;
        const Outside& own = *std::find_if(outside.begin(), outside.end(), [&](const Outside& o) { return o.task == word_task_[w]; });
        if (task_words_[static_cast<size_t>(own.task)].front() == static_cast<int>(w))
            for (const auto& [to, at] : own.places) {
                const std::string place = "_out[" + std::to_string(at) + "]";
                head += "    if (" + place + ") " + place + " = 0;\n";
            }
        if (!incoming[w].empty()) {
            head += "    _run[" + std::to_string(w) + "] |= ";
            for (size_t n = 0; n < incoming[w].size(); ++n) head += (n ? " | _out[" : "_out[") + std::to_string(incoming[w][n]) + "]";
            head += ";\n";
        }
        parts[w] = head + "    if (!_run[" + std::to_string(w) + "]) return;\n" + parts[w];
    }
    std::vector<size_t> cells(parts.size(), 0);
    word_cost_.assign(parts.size(), 0);
    task_cost_.assign(task_after_.size(), 1);
    for (size_t c = 0; c < code.size(); ++c) {
        const size_t word = static_cast<size_t>(cell_bit_[c].first), cost = instructions(code[c]) + overhead[c];
        ++cells[word];
        word_cost_[word] += cost;
        task_cost_[static_cast<size_t>(word_task_[word])] += cost;
    }
    for (size_t w = 0; w < parts.size(); ++w) word_cost_[w] /= std::max<size_t>(1, cells[w]);
}

// Tables and members that run the settled logic and the clocked processes on several threads.
std::string plan_members(const std::string& cls) const {
    std::string o = "  uint64_t _marked_cost() const {\n    static constexpr uint32_t _costs[] = {";
    for (size_t cost : word_cost_) o += std::to_string(cost) + ", ";
    o += "};\n    uint64_t _cost = 0;\n    for (size_t _i = 0; _i < _run.size(); ++_i) _cost += static_cast<uint64_t>(std::popcount(_run[_i])) * _costs[_i];\n    return _cost;\n  }\n";
    std::string table, deps;
    size_t dep = 0;
    for (size_t t = 0; t < task_words_.size(); ++t) {
        const std::string name = "_settle_task" + std::to_string(t);
        o += "  static void " + name + "(void* _model) {\n    [[maybe_unused]] " + cls + "& _m = *static_cast<" + cls + "*>(_model);\n";
        for (int w : task_words_[t]) o += "    _m._settle_part" + std::to_string(w) + "();\n";
        o += "  }\n";
        table += "      {&" + name + ", " + std::to_string(task_cost_[t]) + ", " + std::to_string(dep) + ", " + std::to_string(task_after_[t].size()) + "},\n";
        for (int d : task_after_[t]) deps += std::to_string(d) + ", ";
        dep += task_after_[t].size();
    }
    o += "  // Threads, made when the first long step comes. VELOSIM_THREADS sets another number.\n"
         "  std::unique_ptr<vsim_rt::WorkerPool> _pool;\n  std::unique_ptr<vsim_rt::TaskPlan> _settle_plan, _clocked_plan;\n"
         "  void _start_threads() {\n"
         "    static constexpr vsim_rt::PlanTask _tasks[] = {\n" + table + "    };\n"
         "    static constexpr uint32_t _deps[] = {" + deps + "0};\n"
         "    const char* const _wanted = std::getenv(\"VELOSIM_THREADS\");\n"
         "    _pool = std::make_unique<vsim_rt::WorkerPool>(vsim_rt::WorkerPool::usable_lanes(_wanted ? static_cast<unsigned>(std::max(1, std::atoi(_wanted))) : " + std::to_string(opts_.plan_threads) + "u));\n"
         "    _settle_plan = std::make_unique<vsim_rt::TaskPlan>(*_pool, _tasks, std::size(_tasks), _deps);\n    _plan_clocked();\n"
         "    if (std::getenv(\"VELOSIM_THREADS_REPORT\")) std::fprintf(stderr, \"VeloSim threads: %u, settled logic on %u, cost %llu of %llu; clocked processes on %u\\n\", _pool->lanes(), _settle_plan->lanes(),\n"
         "      static_cast<unsigned long long>(_settle_plan->planned_cost()), static_cast<unsigned long long>(_settle_plan->serial_cost()), _clocked_plan ? _clocked_plan->lanes() : 1u);\n  }\n";
    return o;
}

// All processes of one clock may note at once that updates wait for a commit.
static std::string shared_flag(std::string body) {
    if (body.find("_coro_nba_pending = true") == std::string::npos) return body;
    return "    bool _coro_nba_pending = false;\n" + body +
           "    if (std::atomic_ref<bool> _all(this->_coro_nba_pending); _coro_nba_pending && !_all.load(std::memory_order_relaxed)) _all.store(true, std::memory_order_relaxed);\n";
}

// Runs the clocked tasks as planned when enough of them are due. `serial` does the same on this thread, and always when their
// registers have to wait for another round.
std::string share_clocked(const std::string& serial, int triggers) const {
    if (!divides() || clocked_tasks_.empty()) return serial;
    std::map<int, size_t> costs;
    for (const auto& task : clocked_tasks_) costs[task.trigger] += task.cost;
    std::string due = "0u", fires;
    for (const auto& [t, cost] : costs) due += " + (t" + std::to_string(t) + " ? " + std::to_string(cost) + "u : 0u)";
    for (const auto& [t, cost] : costs) fires += "          _fires[" + std::to_string(t) + "] = t" + std::to_string(t) + ";\n";
    (void)triggers;
    return "        if (" + std::string(may_wait_ ? "!_wait && " : "") + due + " >= " + std::to_string(kWorthDividing) + "u) {\n          if (!_pool) _start_threads();\n" + fires +
           (may_wait_ ? "          _clocked_was = &_was;\n" : "") + "          _clocked_plan->run(this);\n        } else {\n" + serial + "        }\n";
}

std::string clocked_plan(const std::string& cls) const {
    if (clocked_tasks_.empty()) return "  void _plan_clocked() {}\n";
    std::string o, table, deps;
    size_t dep = 0;
    int last = 0;
    for (size_t t = 0; t < clocked_tasks_.size(); ++t) {
        const auto& task = clocked_tasks_[t];
        last = std::max(last, task.trigger);
        const std::string name = "_clocked_task" + std::to_string(t);
        o += "  static void " + name + "(void* _model) {\n    " + cls + "& _m = *static_cast<" + cls + "*>(_model);\n" + task.code + "  }\n";
        const size_t first = dep;
        for (size_t before = 0; before < t; ++before)
            if (intersects(clocked_tasks_[before].writes, task.writes)) { deps += std::to_string(before) + ", "; ++dep; }
        table += "      {&" + name + ", " + std::to_string(task.cost + 1) + ", " + std::to_string(first) + ", " + std::to_string(dep - first) + "},\n";
    }
    return "  std::array<bool, " + std::to_string(last + 1) + "> _fires{};\n" + (may_wait_ ? "  const DirectRegs0* _clocked_was = nullptr;\n" : "") + o +
           "  void _plan_clocked() {\n    static constexpr vsim_rt::PlanTask _tasks[] = {\n" + table + "    };\n    static constexpr uint32_t _deps[] = {" + deps + "0};\n"
           "    _clocked_plan = std::make_unique<vsim_rt::TaskPlan>(*_pool, _tasks, std::size(_tasks), _deps);\n  }\n";
}
