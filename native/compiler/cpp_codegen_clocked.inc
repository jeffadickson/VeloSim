// ---- Clocked processes that run only when something they read has changed ----
// At a clock edge, most registers of a large design keep their values, because nothing that their processes read has
// changed since the edge before. A process that only schedules updates gives the same ones again in that case, and the
// registers hold them already. Such processes form groups. Each group has a bit in `_run`, after those of the settled
// logic, the watches and the clock edges, and is marked in the same way: by cells and commits whose results differ and by what comes from outside.

std::unordered_map<int, int> clocked_cell_;            // Of each process that can be left out: its number, after the cells, watches and edges
int clocked_cells_ = 0;
std::set<int> preset_cells_;                           // Those with registers that initial blocks store to as well
std::unordered_map<int, int> clocked_owner_;           // Of each register that a group commits: the number of the group

size_t clocked_word() const { return edge_run_word(edge_run_words()); } // Where their bits begin in `_run`
int first_clocked() const { return static_cast<int>(cells_.size() + watches_.size() + edge_reads_.size()); }

// Whether a commit goes through the groups that ran. A group that was left out hasn't changed its registers, so the
// others needn't be compared or copied.
bool commits_groups() const { return !clocked_owner_.empty(); }

bool may_skip_clocked() const {
    if (!compat() || !opts_.inline_processes || cov_active_ || host_forces() || timed_masks_ || opts_.savable || object_nba_ || opts_.emit_vpi ||
        delayed_edges_ || startup_edges_ || (has_delay_ && !oscillators_.empty())) return false;
    size_t code = 0, largest = 0; // One large process runs nearly every time
    for (int i : parts_[0].seq) {
        const size_t size = items_[static_cast<size_t>(i)]->code.size();
        code += size;
        largest = std::max(largest, size);
    }
    return code - largest >= opts_.skip_clocked_from;
}

// The names in a piece of code: `N0.s1_a` gives `N0` and `N0.s1_a`.
static std::unordered_set<std::string_view> names_in(std::string_view code) {
    std::unordered_set<std::string_view> found;
    const auto word = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.'; };
    for (size_t at = 0; at < code.size();) {
        size_t end = at;
        while (end < code.size() && word(code[end])) ++end;
        const auto name = code.substr(at, end - at);
        for (size_t dot = name.find('.'); dot != name.npos; dot = name.find('.', dot + 1)) found.insert(name.substr(0, dot));
        if (!name.empty()) found.insert(name);
        at = end + 1;
    }
    return found;
}

// Whether `code` always assigns the whole variable before it reads it.
static bool assigns_first(const std::string& code, const std::string& name) {
    const auto word = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.'; };
    std::vector<bool> assigned{false}; // In each open block
    bool conditional = false;          // Whether the statement before ends with a condition
    for (size_t at = 0; at < code.size();) {
        const size_t end = std::min(code.find('\n', at), code.size());
        std::string_view line = std::string_view(code).substr(at, end - at);
        at = end + 1;
        while (!line.empty() && line.front() == ' ') line.remove_prefix(1);
        const bool sets = !conditional && line.starts_with(name) && line.substr(name.size()).starts_with(" = ");
        size_t p = sets ? name.size() + 3 : 0;
        for (size_t q = p; q < line.size(); ++q) {
            if (line[q] == '{') assigned.push_back(assigned.back());
            else if (line[q] == '}') {
                if (assigned.size() > 1) assigned.pop_back();
            } else if (line.substr(q).starts_with(name) && (q == 0 || !word(line[q - 1])) && (q + name.size() >= line.size() || !word(line[q + name.size()])) &&
                       !assigned.back()) return false;
        }
        if (sets) assigned.back() = true;
        conditional = !line.empty() && (line.back() == ')' || line.ends_with("else"));
    }
    return true;
}

// ---- Processes that only report ----
// Checkers test their conditions at every clock edge and nearly always find nothing to say. When nothing that such a
// process reads has changed since it was silent, it would be silent again. One that said something is due again at the
// next edge, because it repeats its text for as long as the condition holds.
std::set<int> reports_;

static bool is_report(std::string_view line) {
    while (!line.empty() && line.front() == ' ') line.remove_prefix(1);
    if (!line.ends_with(");")) return false;
    for (const std::string_view start : {"vsim_rt::sv_print(", "vsim_rt::sv_fwrite(", "std::fflush(", "_record_task("})
        if (line.starts_with(start)) return true;
    return false;
}

// Calls `take` for each line of the code. `first`: a report after something else.
template<class Take> static void each_report(const std::string& code, const Take& take) {
    bool before = false;
    for (size_t at = 0; at < code.size();) {
        const size_t end = std::min(code.find('\n', at), code.size() - 1) + 1;
        const std::string_view line = std::string_view(code).substr(at, end - at);
        const bool report = is_report(line.substr(0, line.find_last_not_of('\n') + 1));
        take(line, report, report && !before);
        before = report;
        at = end;
    }
}

static std::string without_reports(const std::string& code) {
    std::string out;
    bool whole = true; // Whether each report is a statement of a block
    char last = '{';
    each_report(code, [&](std::string_view line, bool report, bool) {
        if (report && last != '{' && last != '}' && last != ';') whole = false;
        if (const size_t at = line.find_last_not_of(" \n"); at != std::string_view::npos) last = line[at];
        if (!report) out += line;
    });
    return whole ? out : code;
}

std::string report_bit(int item, const char* change) const {
    const auto [word, bit] = cell_bit_[static_cast<size_t>(clocked_cell_.at(item))];
    return "_run[" + std::to_string(word) + "] " + change + lit(uint64_t{1} << bit);
}

std::string marks_reports(int item) const {
    std::string out;
    each_report(items_[static_cast<size_t>(item)]->code, [&](std::string_view line, bool, bool first) {
        if (first) out += "      _due_again" + std::to_string(item) + "();\n";
        out += line;
    });
    return out;
}

std::string due_again(int item) const { return "  void _due_again" + std::to_string(item) + "() { " + report_bit(item, "|= ") + "; }\n"; }

std::string report_call(int item, const std::string& call) const {
    const std::string due = report_bit(item, "& ");
    return "if (" + std::string(two_versions_ ? "!_checks || " : "") + "(" + due + ")) { " + report_bit(item, "&= ~") + "; " + call + " }"
           "\n#ifdef VELOSIM_CHECK_SETTLE\n          else { " + call + " if (" + due + ") { vsim_log::message(vsim_log::Level::error, \"VELOSIM_CHECK_SETTLE report\\n\"); std::abort(); } }\n#endif\n         ";
}

// What the process reads when it runs. Its clock, which moves at each edge, only starts it.
std::set<int> clocked_reads(const Item& it, const std::unordered_map<int, const Sig*>& sigs) const {
    std::set<int> reads = it.rw.reads;
    for (const auto& [edge, rises] : it.edge_use)
        std::erase_if(reads, [&](int r) {
            const auto s = sigs.find(r);
            return s != sigs.end() && names(parts_[0].edge_code[static_cast<size_t>(edge)], s->second->cpp) && !names(it.code, s->second->cpp);
        });
    return reads;
}

// Inputs of the model that only clocked processes read have to be compared, too.
void pin_clocked_inputs() {
    if (parts_.size() != 1 || !may_skip_clocked()) return;
    std::set<int> known;
    for (const Sig* s : parts_[0].pins) known.insert(s->id);
    std::unordered_map<int, const Sig*> sigs;
    std::unordered_map<int, Sig*> inputs;
    for (const auto& s : sigs_) {
        sigs[s->id] = s.get();
        if (s->top_port) inputs[s->id] = s.get();
    }
    for (const auto& it : items_)
        for (int w : it->rw.writes) inputs.erase(w);
    for (int i : parts_[0].seq)
        for (int r : clocked_reads(*items_[static_cast<size_t>(i)], sigs))
            if (const auto s = inputs.find(r); s != inputs.end() && known.insert(r).second) parts_[0].pins.push_back(s->second);
}

// Forms the groups. `unseen`: what a clock generator writes without a mark.
void plan_clocked_cells(const std::unordered_map<int, const Sig*>& sigs, const std::unordered_map<int, const Arr*>& arrs, const std::set<int>& unseen) {
    clocked_cell_.clear();
    clocked_owner_.clear();
    preset_cells_.clear();
    reports_.clear();
    clocked_cells_ = 0;
    if (!may_skip_clocked() || !keeps_shadows()) return;
    std::unordered_map<int, int> writers;
    for (const auto& it : items_)
        if (it->k != IK::Initial)
            for (int w : it->rw.writes) ++writers[w];
    std::set<int> preset; // What an initial block stores at once. A group with it is due after such a block ran.
    for (const auto& [it, text] : coro_launch_items_)
        for (int w : it->rw.writes) {
            const auto s = sigs.find(w);
            if (it->k == IK::Initial && s != sigs.end() && s->second->blk_initial && !s->second->nba_initial && !s->second->blk_process && !s->second->blk_called) preset.insert(w);
            else writers[w] += 2;
        }
    for (const auto& f : fns_)
        if (f->generated)
            for (int w : f->rwset.writes) writers[w] += 2;
    for (int w : late_writes_) writers[w] += 2;
    if (!sva_actions_.empty()) { // The action of an assertion may store into what a process that is left out would overwrite.
        const auto named = names_in(sva_actions_);
        for (const auto& [id, s] : sigs)
            if (named.contains(s->shadow) || named.contains(s->cpp)) writers[id] += 2;
        for (const auto& [id, a] : arrs)
            if (named.contains(a->cpp) || named.contains("q_" + a->cpp)) writers[id] += 2;
    }
    std::unordered_map<int, int> readers; // Processes that read each variable
    for (const auto& it : items_)
        for (int x : it->rw.reads) ++readers[x];
    for (const auto& [it, text] : coro_launch_items_)
        for (int x : it->rw.reads) readers[x] += 2;
    for (const auto& f : fns_)
        if (f->generated)
            for (int x : f->rwset.reads) readers[x] += 2;
    // Register files keep their fields in one variable, and each field has a process. Such processes are independent.
    std::unordered_map<int, std::vector<int>> clocked_writers;
    for (int i : parts_[0].seq)
        for (int w : items_[static_cast<size_t>(i)]->rw.writes) clocked_writers[w].push_back(i);
    const auto apart_from_others = [&](int item, int w) {
        const auto& all = clocked_writers[w];
        if (!sigs.contains(w) || writers[w] != static_cast<int>(all.size())) return false; // Others write it too
        const Access& own = items_[static_cast<size_t>(item)]->rw.writes;
        return std::none_of(all.begin(), all.end(), [&](int i) { return i != item && own.overlaps(items_[static_cast<size_t>(i)]->rw.writes, w); });
    };
    struct Open { int cell = -1; size_t size = 0; std::set<int> near; };
    std::map<std::vector<std::pair<int, bool>>, Open> open; // By clock
    for (int i : parts_[0].seq) {
        const Item& it = *items_[static_cast<size_t>(i)];
        if (!quiet_seqs_.count(i) || !it.chg_use.empty() || it.wait_process >= 0 || names(it.code, "return") || without_counts(it.code) != it.code) continue;
        const std::string silent = without_reports(it.code);
        const bool reports = silent != it.code;
        if (reached_code(it.code) != it.code || !only_computes(silent)) continue;
        const bool stays = std::all_of(it.rw.writes.begin(), it.rw.writes.end(), [&](int w) {
            if (writers[w] > 1 && !apart_from_others(i, w)) return false;
            if (const auto s = sigs.find(w); s != sigs.end()) {
                if (s->second->vkind != 0 || s->second->mixed || s->second->top_port) return false;
                if (!stored_at_once_.count(w)) return !reports && !s->second->shadow.empty();
                // A temporary. Another process that reads it may depend on which of the two runs first.
                return readers[w] == (it.rw.reads.count(w) ? 1 : 0) && assigns_first(it.code, s->second->cpp);
            }
            const auto a = arrs.find(w);
            return !reports && a != arrs.end() && a->second->nba && a->second->akind == 0 && !stored_at_once_.count(w);
        });
        const auto reads = clocked_reads(it, sigs);
        const bool marked = std::all_of(reads.begin(), reads.end(), [&](int r) {
            if (unseen.count(r) || (stored_at_once_.count(r) && !it.rw.writes.count(r))) return false;
            const auto s = sigs.find(r);
            return s == sigs.end() ? arrs.count(r) != 0 : s->second->vkind == 0 && !s->second->mixed;
        });
        if (!stays || !marked) continue;
        if (reports) { // Alone and in its place, so that texts keep their order
            clocked_cell_[i] = first_clocked() + clocked_cells_++;
            reports_.insert(i);
            continue;
        }
        // Processes that share variables tend to run together, and unrelated ones only keep each other running. So a
        // group of some size ends where the next process shares none with it. Those that many read, such as a reset, don't count.
        constexpr int few = 16;
        std::set<int> near;
        for (const auto* ids : {&it.rw.reads, &it.rw.writes})
            for (int x : *ids)
                if (const auto r = readers.find(x); r == readers.end() || r->second <= few) near.insert(x);
        Open& group = open[it.edge_use];
        const bool full = group.size + it.code.size() > opts_.clocked_group;
        const bool apart = group.size >= opts_.clocked_group * 2 / 5 && !intersects(near, group.near);
        if (group.cell < 0 || full || apart) group = {first_clocked() + clocked_cells_++, 0, {}};
        group.near.insert(near.begin(), near.end());
        group.size += it.code.size();
        clocked_cell_[i] = group.cell;
        if (intersects(it.rw.writes, preset)) preset_cells_.insert(group.cell);
    }
}

// Gives each register of the groups its place, once it is known which registers a commit compares in blocks.
void plan_group_commits() {
    if (!clocked_cells_ || block_registers(parts_[0]).empty()) return;
    std::unordered_set<int> shadowed;
    for (const Sig* s : parts_[0].nba_sigs)
        if (!s->shadow.empty() && !direct_regs_.count(s->id)) shadowed.insert(s->id);
    constexpr int outside = -1; // Not in a group
    std::unordered_map<int, std::set<int>> cells; // That write each register
    for (int i : parts_[0].seq) {
        const auto cell = clocked_cell_.find(i);
        for (int w : items_[static_cast<size_t>(i)]->rw.writes) cells[w].insert(cell == clocked_cell_.end() ? outside : cell->second);
    }
    for (const auto& [w, by] : cells)
        if (by.size() == 1 && *by.begin() != outside && shadowed.count(w) && !stored_at_once_.count(w)) clocked_owner_[w] = *by.begin() - first_clocked();
}

std::string all_groups() const { return "vsim_rt::all_groups<" + std::to_string(clocked_cells_) + ">()"; }

int clocked_owner(int id) const {
    const auto owner = clocked_owner_.find(id);
    return owner == clocked_owner_.end() ? -1 : owner->second;
}

// The first and the last register of each group, in the order of the struct.
std::map<int, std::pair<const Sig*, const Sig*>> group_registers() const {
    // All of them, because the order inside a group depends on what comes before it.
    std::vector<const Sig*> sorted(parts_[0].nba_sigs.begin(), parts_[0].nba_sigs.end());
    sort_registers(sorted);
    std::map<int, std::pair<const Sig*, const Sig*>> groups;
    for (const Sig* s : sorted)
        if (clocked_owner_.count(s->id)) groups.try_emplace(clocked_owner(s->id), s, s).first->second.second = s;
    return groups;
}

static std::string register_member(const Sig& s) { return s.cpp.substr(s.cpp.find('.') + 1); }

// In a commit: the registers of the groups that ran.
std::string commit_clocked(bool large) const {
    std::string ranges;
    const auto groups = group_registers();
    for (int g = 0; g < clocked_cells_; ++g) {
        const auto at = groups.find(g);
        if (at == groups.end()) {
            ranges += "      {0, 0},\n"; // Only memories
            continue;
        }
        const std::string first = register_member(*at->second.first), last = register_member(*at->second.second);
        ranges += "      {offsetof(NbaRegs0, " + first + ") / 64, (offsetof(NbaRegs0, " + last + ") + sizeof(NbaRegs0::" + last + ") + 63) / 64},\n";
    }
    return "    static constexpr vsim_rt::RegisterRange _groups[] = {\n" + ranges + "    };\n"
           "    vsim_rt::commit_groups<" + (large ? "true" : "false") + ">(static_cast<NbaRegs0&>(R0), N0, offsetof(NbaRegs0, " + register_member(*groups.begin()->second.first) + ") / 64, _groups, _ran, _owner, _bytes, _firsts, _marks, _run.data());\n";
}

// Copies the registers in front of those of the groups, unless comparing has done it, or all of them after a step in
// which nothing was marked.
std::string commit_rest(bool copied) const {
    const std::string first = register_member(*group_registers().begin()->second.first);
    return std::string("    if (!_checks) vsim_rt::copy_registers<NbaRegs0>(R0, N0);\n") +
           (copied ? "" : "    else std::memcpy(static_cast<void*>(&static_cast<NbaRegs0&>(R0)), &N0, offsetof(NbaRegs0, " + first + "));\n");
}

// The calls of the groups, a text for each clock. `start` gives the name of what tells whether a clock ticked.
template<class Start> std::vector<std::pair<int, std::string>> clocked_calls(const std::map<int, std::pair<int, std::string>>& groups, const Start& start) const {
    std::map<std::pair<int, int>, std::string> calls; // By clock and word of `_run`
    std::map<std::pair<int, int>, uint64_t> masks;
    for (const auto& [cell, group] : groups) {
        const auto [word, bit] = cell_bit_[static_cast<size_t>(cell)];
        const std::pair at{group.first, word};
        masks[at] |= uint64_t{1} << bit;
        calls[at] += "            if (" + std::string(two_versions_ ? "!_checks || " : "") + "(_now & " + lit(uint64_t{1} << bit) + ")) " + group.second + clocked_proof(cell, group.second) + "\n";
    }
    std::vector<std::pair<int, std::string>> texts;
    for (auto at = calls.begin(); at != calls.end(); ++at) {
        const auto& [trigger, word] = at->first;
        if (at == calls.begin() || std::prev(at)->first.first != trigger) texts.emplace_back(trigger, "        if (" + start(trigger) + ") {\n");
        std::string& o = texts.back().second;
        const std::string run = "_run[" + std::to_string(word) + "]";
        o += "          if (const uint64_t _now = " + run + " & " + lit(masks.at(at->first)) + ";" + (two_versions_ ? " true" : " _now") + ") {\n            " + run + " &= ~_now;\n" +
             (commits_groups() ? "            _ran[" + std::to_string(static_cast<size_t>(word) - clocked_word()) + "] |= _now;\n" : "") + at->second + "          }\n";
        if (std::next(at) == calls.end() || std::next(at)->first.first != trigger) o += "        }\n";
    }
    return texts;
}

// Proves in a test build that a call which is left out would have changed nothing.
std::string clocked_proof(int group, const std::string& call) const {
    std::string save, compare;
    std::set<int> written; // Several of its processes may write to parts of one register
    for (const auto& [i, cell] : clocked_cell_)
        if (cell == group) written.insert(items_[static_cast<size_t>(i)]->rw.writes.begin(), items_[static_cast<size_t>(i)]->rw.writes.end());
    for (int w : written)
        if (const auto s = proof_sigs_.find(w); s != proof_sigs_.end() && !stored_at_once_.count(w)) {
            const std::string old = "_old" + std::to_string(w);
            save += "const auto " + old + " = " + s->second->shadow + "; ";
            compare += " if (!(" + old + " == " + s->second->shadow + ")) { vsim_log::message(vsim_log::Level::error, \"VELOSIM_CHECK_SETTLE " + cstr(s->second->cpp) + "\\n\"); std::abort(); }";
        }
    if (compare.empty()) return {}; // It stores to memories only
    // In a function of its own, because the time to compile the copies of all groups in one grows with their square.
    return "\n#ifdef VELOSIM_CHECK_SETTLE\n            else [&]() __attribute__((noinline)) { " + save + call + compare + " }();\n#endif";
}
std::unordered_map<int, const Sig*> proof_sigs_;
