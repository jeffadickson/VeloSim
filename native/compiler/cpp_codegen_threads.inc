// Included inside class Gen.
//
// Divides the work of a clock cycle over threads (EmitOptions::plan_threads). The cells of settled logic and the paths between
// them are the graph: it is laid out on lanes once, and what a lane runs without waiting for another becomes a task. The
// model has one function per lane that runs its tasks and waits for those of other lanes. Clocked processes that only compute
// go to the lane that uses most of the same variables, and what a lane writes lies together, because handing a cache line to
// another processor costs as much as hundreds of instructions. Everything that prints or waits, and the commit, stays on the
// calling thread.
//
// A task marks the cells of a later one in words of its own (`_out`), which that task collects when it starts. So no two
// threads write the same data, and the results are the same as on one thread.

std::vector<int> task_lane_;
std::unordered_map<int, int> clocked_lane_;      // Of each edge-triggered item
std::unordered_map<int, int> lane_of_;           // Lane that writes a signal or array
std::vector<int> cell_task_;                     // Of each cell. Cells of a task are neighbors, and tasks are in order.
std::vector<std::set<int>> task_after_;          // Tasks that each task needs
std::vector<std::vector<int>> task_words_;       // Words of `_run` of each task
std::vector<int> word_task_;
std::vector<size_t> word_cost_;                  // Average cost of a cell in each word
struct ClockedTask { std::string code; size_t cost; int trigger; int lane; };
std::vector<ClockedTask> clocked_tasks_;         // What the plan for clocked processes runs
std::vector<size_t> task_cost_;
std::vector<std::pair<int, int>> cell_pieces_;     // Each cell with the pieces of the graph that it was made of
std::vector<std::pair<int, int>> clocked_triggers_; // Each trigger with the items that it starts

// How often things ran in an earlier simulation of the same design (EmitOptions::plan_profile). A wrong or outdated profile
// makes a plan slower, never a result different.
std::unordered_map<int, uint64_t> piece_runs_, clocked_runs_;
uint64_t profiled_steps_ = 0;
void read_profile() {
    piece_runs_.clear();
    clocked_runs_.clear();
    profiled_steps_ = 0;
    if (opts_.plan_profile.empty()) return;
    std::ifstream in(opts_.plan_profile);
    std::string kind;
    uint64_t steps = 0, count = 0;
    if (!(in >> kind >> steps) || kind != "steps" || steps == 0) throw std::runtime_error("VSIM_PLAN_PROFILE " + opts_.plan_profile + " is not a profile of a simulation");
    for (int item = 0; in >> kind >> item >> count;) (kind == "piece" ? piece_runs_ : clocked_runs_)[item] = count;
    profiled_steps_ = steps;
}

// Instructions that a piece takes in an average step
size_t piece_cost(int first, size_t size) const {
    const auto runs = piece_runs_.find(first);
    if (profiled_steps_ && runs != piece_runs_.end()) size = static_cast<size_t>(static_cast<double>(size) * static_cast<double>(runs->second) / static_cast<double>(profiled_steps_));
    return std::max<size_t>(1, size);
}

// Where a task marks the cells of later tasks: a place in `_out` for each word.
struct Outside {
    int task = 0;
    size_t first = 0;
    std::map<int, size_t> places;
    int lane = -1; // When a lane marks cells outside of any task
    std::string array = "_out";
};
int lane_of_word(int word) const { return task_lane_[static_cast<size_t>(word_task_[static_cast<size_t>(word)])]; }
std::vector<std::vector<size_t>> incoming_;
std::vector<Outside> outside_;

bool divides() const { return opts_.plan_threads > 1 && !opts_.savable && !cov_active_; } // Saved models and coverage counters know nothing of threads

// Whether an item may run on any thread: no output, time or anything else outside of the design's own variables.
bool stays_in_order(int item) const {
    // More than the one-thread code counts on when it decides what it may skip.
    static const std::unordered_set<std::string_view> also{"vsim_par", "vsim_udiv", "vsim_sdiv", "vsim_umod", "vsim_smod", "vsim_pow", "vsim_ard_w", "vsim_bits_back",
                                                           "bit", "low64", "shl", "shr", "sar", "all", "sv_tri_resolve_u64"};
    return !only_computes(reached_code(items_[static_cast<size_t>(item)]->code), &also);
}

// Gives each piece of the graph a task and each task a lane.
std::vector<int> divide_pieces(const std::vector<GraphPiece>& pieces, size_t lanes) {
    GraphDivision plan = GraphDivider(pieces, lanes, {1000, 50}).divide();
    task_after_ = std::move(plan.needs);
    task_lane_ = std::move(plan.lane);
    if (std::getenv("VELOSIM_PLAN_NOTES"))
        std::fprintf(stderr, "plan: %zu pieces in %zu clusters, cost %llu, longest path %llu; on %zu lanes %zu tasks, %zu results cross, length %llu\n", pieces.size(), plan.clusters,
                     static_cast<unsigned long long>(plan.total), static_cast<unsigned long long>(plan.longest_path), lanes, task_lane_.size(), plan.crossing, static_cast<unsigned long long>(plan.length));
    return std::move(plan.task);
}

// Code of a cell for a model with threads: the flag that writes to an array set is the cell's own.
static std::string own_flags(std::string code) {
    return code.find("_chg0") == std::string::npos ? code : "    bool _chg0 = false;\n" + code;
}

// A rough guess from the length of the generated code.
static size_t instructions(const std::string& text) { return text.size() / 40; }

// For each word, the places where earlier tasks mark its cells, and for each task its own places.
void collect_marks(const std::vector<std::string>& parts, std::vector<Outside> outside, const std::vector<size_t>& overhead) {
    task_words_.assign(task_after_.size(), {});
    for (size_t w = 0; w < parts.size(); ++w)
        if (word_task_[w] >= 0) task_words_[static_cast<size_t>(word_task_[w])].push_back(static_cast<int>(w));
    incoming_.assign(parts.size(), {});
    outside_.assign(task_after_.size(), {});
    for (Outside& o : outside) {
        for (const auto& [to, at] : o.places) incoming_[static_cast<size_t>(to)].push_back(at);
        outside_[static_cast<size_t>(o.task)] = std::move(o);
    }
    std::vector<size_t> cells(parts.size(), 0);
    word_cost_.assign(parts.size(), 0);
    task_cost_.assign(task_after_.size(), 1);
    for (size_t c = 0; c < cells_.size(); ++c) {
        // From the items, because the code of a cell may only call a function that instances share.
        size_t cost = overhead[c];
        for (int u : cells_[c])
            for (int i : settle_units_[static_cast<size_t>(u)]) cost += instructions(items_[static_cast<size_t>(i)]->code);
        const size_t word = static_cast<size_t>(cell_bit_[c].first);
        ++cells[word];
        word_cost_[word] += cost;
        task_cost_[static_cast<size_t>(word_task_[word])] += cost;
    }
    for (size_t w = 0; w < parts.size(); ++w) word_cost_[w] /= std::max<size_t>(1, cells[w]);
}

// Members that run the settled logic and the clocked processes on several threads.
std::string plan_members(const std::string& cls) const {
    const size_t lanes = opts_.plan_threads;
    const std::string count = std::to_string(lanes);
    std::string o = "  uint64_t _marked_cost() const {\n    static constexpr uint32_t _costs[] = {";
    for (size_t cost : word_cost_) o += std::to_string(cost) + ", ";
    o += "};\n    uint64_t _cost = 0;\n    for (size_t _i = 0; _i < _run.size(); ++_i) _cost += static_cast<uint64_t>(std::popcount(_run[_i])) * _costs[_i];\n    return _cost;\n  }\n";
    std::vector<size_t> place(task_lane_.size(), 0), filled(lanes, 0);
    for (size_t t = 0; t < task_lane_.size(); ++t) place[t] = ++filled[static_cast<size_t>(task_lane_[t])];
    // What each task has to wait for, and which ones others wait for
    std::vector<std::vector<std::pair<size_t, size_t>>> waits(task_lane_.size());
    std::set<std::pair<size_t, size_t>> awaited;
    std::vector<std::vector<size_t>> known(lanes, std::vector<size_t>(lanes, 0));
    for (size_t t = 0; t < task_lane_.size(); ++t) {
        const size_t lane = static_cast<size_t>(task_lane_[t]);
        std::vector<size_t> need(lanes, 0);
        for (int d : task_after_[t]) {
            auto& n = need[static_cast<size_t>(task_lane_[static_cast<size_t>(d)])];
            n = std::max(n, place[static_cast<size_t>(d)]);
        }
        for (size_t other = 0; other < lanes; ++other) {
            if (other == lane || need[other] <= known[lane][other]) continue;
            known[lane][other] = need[other];
            awaited.emplace(other, need[other]);
            waits[t].emplace_back(other, need[other]);
        }
    }
    const std::string stride = std::to_string(*std::max_element(filled.begin(), filled.end()) + 1);
    o += "  struct alignas(128) Progress { std::atomic<uint64_t> tasks{0}; };\n  std::array<Progress, " + count + "> _progress{};\n";
    std::string cases;
    for (size_t lane = 0; lane < lanes; ++lane) {
        const std::string L = std::to_string(lane);
        o += "  void _settle_lane" + L + "([[maybe_unused]] const uint64_t _base) {\n";
        for (size_t t = 0; t < task_lane_.size(); ++t) {
            if (task_lane_[t] != static_cast<int>(lane)) continue;
            for (const auto& [other, steps] : waits[t])
                o += "    _pool->wait_until(_progress[" + std::to_string(other) + "].tasks, _base + " + std::to_string(steps) + ", " + L + ");\n";
            // Marks of the last divided step go first: nobody reads them any more.
            for (const auto& [to, at] : outside_[t].places) o += "    if (_out[" + std::to_string(at) + "]) _out[" + std::to_string(at) + "] = 0;\n";
            for (int w : task_words_[t]) {
                const std::string W = std::to_string(w);
                std::string marks;
                for (size_t at : incoming_[static_cast<size_t>(w)]) marks += (marks.empty() ? "" : " | ") + ("_out[" + std::to_string(at) + "]");
                if (!marks.empty()) o += "    if (const uint64_t _marks = " + marks + ") _run[" + W + "] |= _marks;\n";
                o += "    if (_run[" + W + "]) _settle_part" + W + "();\n";
            }
            if (awaited.count({lane, place[t]})) o += "    _progress[" + L + "].tasks.store(_base + " + std::to_string(place[t]) + ", std::memory_order_release);\n";
        }
        o += "  }\n";
        cases += "        case " + L + ": _m._settle_lane" + L + "(_base); break;\n";
    }
    // The same on one thread: each task hands its marks on when it has run.
    o += "  void _settle_alone() {\n    static constexpr uint32_t _to[] = {";
    std::vector<size_t> target;
    for (const auto& out : outside_)
        for (const auto& [to, at] : out.places) {
            if (target.size() <= at) target.resize(at + 1, 0);
            target[at] = static_cast<size_t>(to);
        }
    for (size_t t : target) o += std::to_string(t) + ", ";
    o += "0};\n    const auto _hand_on = [this](size_t _at, const size_t _end) {\n      for (; _at < _end; ++_at)\n        if (_out[_at]) {\n          _run[_to[_at]] |= _out[_at];\n          _out[_at] = 0;\n        }\n    };\n"
         "    if (_out_used) {\n      _out.fill(0);\n      _out_used = false;\n    }\n";
    for (size_t t = 0; t < task_lane_.size(); ++t) {
        const auto& out = outside_[t];
        std::string any;
        for (int w : task_words_[t]) any += (any.empty() ? "" : " | ") + ("_run[" + std::to_string(w) + "]");
        if (any.empty()) continue;
        o += "    if (" + any + ") {\n";
        for (int w : task_words_[t]) o += "      if (_run[" + std::to_string(w) + "]) _settle_part" + std::to_string(w) + "();\n";
        if (!out.places.empty()) o += "      _hand_on(" + std::to_string(out.first) + ", " + std::to_string(out.first + out.places.size()) + ");\n";
        o += "    }\n";
    }
    o += "  }\n  bool _out_used = false; // Marks of a divided step are left\n";
    uint64_t total = 0;
    for (size_t cost : task_cost_) total += cost;
    o += "  void _start_threads() { _pool = std::make_unique<vsim_rt::WorkerPool>(vsim_rt::WorkerPool::usable_lanes(" + count + "u)); }\n"
         "  // Whether to divide a step. VELOSIM_THREADS=1 turns threads off, and a machine with fewer processors has none to spare.\n"
         "  bool _divide(const uint64_t _cost) {\n    if (_cost < VELOSIM_WORTH_DIVIDING || !_threads_wanted) return false;\n"
         "    if (!_pool) _start_threads();\n    return _pool->lanes() == " + count + "u && !(VELOSIM_WORTH_DIVIDING && _pool->held_up());\n  }\n"
         "  void _settle_divided() {\n    _out_used = true;\n    _pool->run(" + count + "u, [](void* _model, unsigned _lane, uint64_t _number) {\n"
         "      " + cls + "& _m = *static_cast<" + cls + "*>(_model);\n      const uint64_t _base = _number * " + stride + "u;\n      try {\n        switch (_lane) {\n" + cases + "        default: break;\n        }\n"
         "      } catch (...) {\n        _m._progress[_lane].tasks.store(_base + " + stride + "u - 1, std::memory_order_release); // Nobody may wait for it forever\n        throw;\n      }\n"
         "    }, this);\n    _pool->check_waits(std::chrono::nanoseconds(" + std::to_string(total) + "));\n  }\n"
         "  bool _threads_wanted = [] { const char* _n = std::getenv(\"VELOSIM_THREADS\"); return !_n || std::atoi(_n) != 1; }();\n"
         "  std::unique_ptr<vsim_rt::WorkerPool> _pool; // Last, so that its threads end before anything else does\n";
    return o;
}

// Which thread writes what. Clocked items go where the settled logic around them runs, as far as the lanes stay even.
void divide_clocked() {
    clocked_lane_.clear();
    lane_of_.clear();
    if (!divides() || !skips_settle_) return;
    std::vector<int> cell_lane;
    for (int task : cell_task_) cell_lane.push_back(task_lane_[static_cast<size_t>(task)]);
    for (int i : parts_[0].comb)
        for (int w : items_[static_cast<size_t>(i)]->rw.writes) lane_of_[w] = cell_lane[static_cast<size_t>(cell_of_.at(i))];
    std::vector<int> order = parts_[0].seq;
    const auto cost = [&](int i) {
        const size_t size = items_[static_cast<size_t>(i)]->code.size() + 1;
        const auto runs = clocked_runs_.find(i);
        return runs == clocked_runs_.end() ? size : static_cast<size_t>(static_cast<double>(size) * static_cast<double>(runs->second) / static_cast<double>(profiled_steps_)) + 1;
    };
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return cost(a) > cost(b); });
    size_t total = 0;
    for (int i : order) total += cost(i);
    const size_t lanes = opts_.plan_threads, room = total / lanes + total / (lanes * 12) + 1;
    std::vector<size_t> load(lanes, 0);
    for (int i : order) {
        const RW& rw = items_[static_cast<size_t>(i)]->rw;
        std::vector<size_t> shared(lanes, 0);
        int fixed = -1;
        for (int r : rw.reads)
            if (const auto l = lane_of_.find(r); l != lane_of_.end()) ++shared[static_cast<size_t>(l->second)];
        for (int w : rw.writes) {
            if (const auto l = lane_of_.find(w); l != lane_of_.end()) fixed = l->second; // Its writers must not run at once
            if (const auto r = readers_.find(w); r != readers_.end()) {
                std::set<int> at;
                for (int c : r->second) at.insert(cell_lane[static_cast<size_t>(c)]);
                for (int l : at) ++shared[static_cast<size_t>(l)];
            }
        }
        size_t best = lanes;
        if (fixed >= 0) best = static_cast<size_t>(fixed);
        else
            for (size_t l = 0; l < lanes; ++l) {
                if (load[l] + cost(i) > room && load[l] > *std::min_element(load.begin(), load.end())) continue;
                if (best == lanes || shared[l] > shared[best] || (shared[l] == shared[best] && load[l] < load[best])) best = l;
            }
        load[best] += cost(i);
        clocked_lane_[i] = static_cast<int>(best);
        for (int w : rw.writes) lane_of_[w] = static_cast<int>(best);
    }
}

int lane_of(int id) const {
    const auto l = lane_of_.find(id);
    return l == lane_of_.end() ? -1 : l->second;
}

// Whether the lanes commit the registers that they scheduled. A small design is faster with one comparison of everything.
bool shares_commit_ = false;
void plan_commit() {
    const PartInfo& P = parts_[0];
    shares_commit_ = divides() && !clocked_lane_.empty() && parts_.size() == 1 && P.nba_sigs.size() > 8192 && keeps_shadows() &&
                     std::all_of(P.nba_sigs.begin(), P.nba_sigs.end(), [&](const Sig* s) { return s->vkind == 0 && !s->mixed && !s->forced && !host_forced(s); });
}

// Main takes the few registers that no lane schedules, and lane 0 runs on that thread.
int commit_lane(int id) const { return std::max(0, lane_of(id)); }

bool commits_on_lane(const Arr* a) const { return shares_commit_ && lane_of(a->id) >= 0 && !(a->forced && a->akind == 0) && !host_forced(a); }

// The first shadowed register of each lane, in the order in which they are stored.
std::vector<std::pair<int, const Sig*>> lane_registers() const {
    std::vector<const Sig*> sorted(parts_[0].nba_sigs.begin(), parts_[0].nba_sigs.end());
    sort_registers(sorted);
    std::vector<std::pair<int, const Sig*>> first;
    for (const Sig* s : sorted)
        if (!s->top_port && !direct_regs_.count(s->id) && (first.empty() || first.back().first != lane_of(s->id))) first.emplace_back(lane_of(s->id), s);
    return first;
}

// The part of a commit that each lane does: it compares its registers, marks what reads them, and stores them.
std::string commit_lanes() const {
    const PartInfo& P = parts_[0];
    const size_t lanes = opts_.plan_threads;
    std::vector<std::map<uint64_t, std::map<std::set<int>, std::string>>> compares(lanes); // By cause, then by readers
    std::map<uint64_t, size_t> costs;
    size_t copied = 0;
    for (const Sig* s : P.nba_sigs) {
        if (s->top_port || direct_regs_.count(s->id)) continue;
        copied += s->w / 8 + 1;
        const auto r = readers_.find(s->id);
        if (r == readers_.end()) continue;
        const uint64_t cause = scheduled_by(s->id);
        auto& condition = compares[static_cast<size_t>(commit_lane(s->id))][cause][r->second];
        condition += (condition.empty() ? "" : " | ") + ("!(" + s->cpp + " == " + s->shadow + ")");
        costs[cause] += 4;
    }
    const auto first = lane_registers();
    std::string o, calls, cases;
    size_t most = 1;
    for (size_t lane = 0; lane < lanes; ++lane) {
        const std::string L = std::to_string(lane);
        Outside out{-1, 0, {}, static_cast<int>(lane), "_woke"};
        std::string body;
        for (const auto& [cause, list] : compares[lane]) {
            if (cause != ~uint64_t{0}) body += "      if (_fired & " + lit(cause) + ") {\n";
            for (const auto& [cells, condition] : list) body += wake_cells(cells, "        ", condition, &out);
            if (cause != ~uint64_t{0}) body += "      }\n";
        }
        std::string stores;
        for (size_t n = 0; n < first.size(); ++n) {
            if (std::max(0, first[n].first) != static_cast<int>(lane)) continue;
            const auto at = [](const Sig* s) { return "offsetof(NbaRegs0, " + s->cpp.substr(s->cpp.find('.') + 1) + ")"; };
            const std::string from = n ? at(first[n].second) : "0", end = n + 1 < first.size() ? at(first[n + 1].second) : "sizeof(NbaRegs0)";
            stores += "    std::memcpy(reinterpret_cast<char*>(static_cast<NbaRegs0*>(&R0)) + " + from + ", reinterpret_cast<const char*>(&N0) + " + from + ", " + end + " - " + from + ");\n";
        }
        for (const Arr* a : P.nba_arrs) {
            if (!commits_on_lane(a) || lane_of(a->id) != static_cast<int>(lane)) continue;
            if (const auto r = readers_.find(a->id); r != readers_.end()) body += wake_cells(r->second, "      ", a->nba_copy && a->nba_whole ? "q_" + a->cpp + ".differs(" + a->cpp + ")" : "!q_" + a->cpp + ".empty()", &out);
            if (a->nba_copy) stores += "    q_" + a->cpp + ".commit(" + a->cpp + ");\n";
            else if (a->ew > 64) stores += "    for (const auto& w : q_" + a->cpp + ") " + a->cpp + "[w.idx] = w.val;\n";
            else stores += "    for (const Nba& w : q_" + a->cpp + ") " + a->cpp + "[w.idx] = static_cast<" + stype(a->ew) + ">((static_cast<uint64_t>(" + a->cpp + "[w.idx]) & ~w.mask) | w.val);\n";
            stores += "    q_" + a->cpp + ".clear();\n";
        }
        // Few of the marks for other lanes are set, and only those travel to the thread that hands them on.
        const std::string places = std::to_string(out.places.size());
        if (!out.places.empty()) {
            std::vector<int> to(out.places.size(), 0);
            for (const auto& [word, at] : out.places) to[at] = word;
            std::string list;
            for (int word : to) list += (list.empty() ? "" : ", ") + std::to_string(word);
            body = "      uint64_t _woke[" + places + "] = {};\n" + body + "      static constexpr uint32_t _to[] = {" + list + "};\n      auto& _list = _handed[" + L +
                   "];\n      size_t _n = 0;\n      for (size_t _at = 0; _at < " + places + "u; ++_at)\n        if (_woke[_at]) _list.marks[_n++] = {_to[_at], _woke[_at]};\n      _list.count = _n;\n";
            most = std::max(most, to.size());
        }
        o += "  void _commit_lane" + L + "([[maybe_unused]] const uint64_t _fired) {\n    if constexpr (_checks) {\n" + body + "    }\n" + stores + "  }\n";
        calls += "      _commit_lane" + L + "(_fired);\n";
        cases += "        case " + L + ": _m._commit_lane" + L + "(_m._committed); break;\n";
    }
    std::string due = std::to_string(copied / 32) + "u";
    for (const auto& [cause, cost] : costs) due += " + (_fired & " + lit(cause) + " ? " + std::to_string(cost) + "u : 0u)";
    const std::string cls = sanitize(opts_.class_name), count = std::to_string(lanes);
    return "  struct Mark { uint64_t word, bits; };\n  struct alignas(128) Handed { size_t count = 0; std::array<Mark, " + std::to_string(most) + "> marks; };\n  std::array<Handed, " + count +
           "> _handed{}; // Marks for the cells of other lanes\n  uint64_t _committed = 0;\n" + o +
           "  void _commit_lanes(const uint64_t _fired) {\n    if (_divide(" + due + ")) {\n      _committed = _fired;\n      _pool->run(" + count +
           "u, [](void* _model, unsigned _lane, uint64_t) {\n        " + cls + "& _m = *static_cast<" + cls + "*>(_model);\n        switch (_lane) {\n" + cases +
           "        default: break;\n        }\n      }, this);\n      _pool->check_waits(std::chrono::milliseconds(1));\n    } else {\n" + calls +
           "    }\n    for (auto& _list : _handed) {\n      for (size_t _n = 0; _n < _list.count; ++_n) _run[_list.marks[_n].word] |= _list.marks[_n].bits;\n      _list.count = 0;\n    }\n  }\n";
}

// Puts what one lane writes together. `starts` gets the first signal of each lane, which begins a cache line.
template<class S> std::vector<S> by_lane(std::vector<S> list, std::unordered_set<int>& starts) const {
    std::stable_sort(list.begin(), list.end(), [&](const auto& a, const auto& b) { return lane_of(a->id) < lane_of(b->id); });
    for (size_t n = 0; n < list.size(); ++n)
        if (n == 0 || lane_of(list[n]->id) != lane_of(list[n - 1]->id)) starts.insert(list[n]->id);
    return list;
}

// All processes of one clock may note at once that updates wait for a commit.
static std::string shared_flag(std::string body) {
    if (body.find("_coro_nba_pending = true") == std::string::npos) return body;
    return "    bool _coro_nba_pending = false;\n" + body +
           "    if (std::atomic_ref<bool> _all(this->_coro_nba_pending); _coro_nba_pending && !_all.load(std::memory_order_relaxed)) _all.store(true, std::memory_order_relaxed);\n";
}

// Runs the clocked tasks as planned when enough of them are due. `serial` does the same on this thread, and always when their
// registers have to wait for another round.
std::string share_clocked(const std::string& serial) const {
    if (!divides() || clocked_tasks_.empty()) return serial;
    std::map<int, size_t> costs;
    for (const auto& task : clocked_tasks_) costs[task.trigger] += task.cost;
    std::string due = "0u", fires;
    for (const auto& [t, cost] : costs) due += " + (t" + std::to_string(t) + " ? " + std::to_string(cost) + "u : 0u)";
    for (const auto& [t, cost] : costs) fires += "          _fires[" + std::to_string(t) + "] = t" + std::to_string(t) + ";\n";
    std::string count;
    for (const auto& [t, cost] : costs) count += "        _counts.fired[" + std::to_string(t) + "] += t" + std::to_string(t) + ";\n";
    return "#ifdef VELOSIM_COUNT_RUNS\n" + count + "#endif\n        if (" + std::string(may_wait_ && !direct_regs_.empty() ? "!_wait && " : "") + "_divide(" + due + ")) {\n" + fires +
           (may_wait_ && !direct_regs_.empty() ? "          _clocked_was = &_was;\n" : "") + "          _run_clocked();\n        } else {\n" + serial + "        }\n";
}

// Counters of a model that is compiled with VELOSIM_COUNT_RUNS.
std::string count_members() const {
    int last = 0;
    std::string pieces, triggers;
    for (const auto& [cell, item] : cell_pieces_) pieces += "{" + std::to_string(cell) + "," + std::to_string(item) + "},";
    for (const auto& [trigger, item] : clocked_triggers_) {
        triggers += "{" + std::to_string(trigger) + "," + std::to_string(item) + "},";
        last = std::max(last, trigger);
    }
    return "#ifdef VELOSIM_COUNT_RUNS\n  struct PlanCounts {\n    std::array<uint64_t, " + std::to_string(cells_.size() + 1) + "> cells;\n    std::array<uint64_t, " + std::to_string(last + 1) +
           "> fired;\n    uint64_t steps;\n    bool counts;\n"
           "    void step(const uint64_t _cost) {\n      counts = _cost >= VELOSIM_WORTH_DIVIDING;\n      steps += counts;\n    }\n"
           "    void cell_ran(const size_t _cell) { cells[_cell] += counts; }\n"
           "    ~PlanCounts() {\n      const char* const _name = std::getenv(\"VELOSIM_PLAN_PROFILE\");\n      std::FILE* const _file = _name ? std::fopen(_name, \"w\") : nullptr;\n      if (!_file) return;\n"
           "      static constexpr int _pieces[][2] = {" + pieces + "{-1,0}};\n      static constexpr int _clocked[][2] = {" + triggers + "{-1,0}};\n"
           "      std::fprintf(_file, \"steps %llu\\n\", static_cast<unsigned long long>(steps));\n"
           "      for (const auto& _p : _pieces)\n        if (_p[0] >= 0) std::fprintf(_file, \"piece %d %llu\\n\", _p[1], static_cast<unsigned long long>(cells[static_cast<size_t>(_p[0])]));\n"
           "      for (const auto& _p : _clocked)\n        if (_p[0] >= 0) std::fprintf(_file, \"clocked %d %llu\\n\", _p[1], static_cast<unsigned long long>(fired[static_cast<size_t>(_p[0])]));\n"
           "      std::fclose(_file);\n    }\n  };\n  inline static PlanCounts _counts; // Static, so all of it starts out zero\n#endif\n";
}

std::string clocked_plan(const std::string& cls) const {
    if (clocked_tasks_.empty()) return {};
    std::string o, cases;
    int last = 0;
    for (const auto& task : clocked_tasks_) last = std::max(last, task.trigger);
    for (size_t lane = 0; lane < opts_.plan_threads; ++lane) {
        const std::string L = std::to_string(lane);
        o += "  void _clocked_lane" + L + "() {\n";
        for (const auto& task : clocked_tasks_)
            if (task.lane == static_cast<int>(lane)) o += "    if (_fires[" + std::to_string(task.trigger) + "]) " + task.code + "\n";
        o += "  }\n";
        cases += "        case " + L + ": _m._clocked_lane" + L + "(); break;\n";
    }
    return "  std::array<bool, " + std::to_string(last + 1) + "> _fires{};\n" + (may_wait_ && !direct_regs_.empty() ? "  const DirectRegs0* _clocked_was = nullptr;\n" : "") + o +
           "  void _run_clocked() {\n    _pool->run(" + std::to_string(opts_.plan_threads) + "u, [](void* _model, unsigned _lane, uint64_t) {\n      " + cls + "& _m = *static_cast<" + cls + "*>(_model);\n      switch (_lane) {\n" + cases +
           "        default: break;\n      }\n    }, this);\n    _pool->check_waits(std::chrono::milliseconds(1));\n  }\n";
}
