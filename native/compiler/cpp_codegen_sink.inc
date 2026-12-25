// ---- Logic that only one clocked process reads ----
// The settled logic keeps every wire up to date, although a register's input matters only when its clock ticks. Logic
// whose results a single clocked process reads moves into that process: it runs once for each tick instead of after
// each change, not at all while the clock is gated, and its results need no storage and no test for a change.

std::unordered_set<int> sunk_wires_; // Wires that are now local variables of a process, by signal id

// Indents text that goes into a branch, so that only_branches() still sees the shape of the process.
static std::string indented(const std::string& code, size_t by) {
    std::string out;
    for (size_t at = 0; at < code.size();) {
        const size_t end = std::min(code.find('\n', at), code.size() - 1) + 1;
        out += std::string(by, ' ') + code.substr(at, end - at);
        at = end;
    }
    return out;
}

// Replaces whole names in C++ text.
static std::string renamed(std::string_view code, const std::unordered_map<std::string_view, std::string>& names) {
    std::string out;
    size_t done = 0;
    each_name(code, [&](std::string_view name, size_t at) {
        const auto to = names.find(name);
        if (to == names.end()) return;
        out += code.substr(done, at - done);
        out += to->second;
        done = at + name.size();
    });
    out += code.substr(done);
    return out;
}

void sink_into_clocked() {
    sunk_wires_.clear();
    if (!may_skip_clocked() || !may_drop_wires() || parts_.size() != 1) return;
    auto& comb = parts_[0].comb;
    std::unordered_map<std::string_view, int> ids; // Also of the copies, which have the names of their sources
    std::unordered_map<int, const Sig*> sigs;
    std::unordered_map<int, const Arr*> arrs;
    for (const auto& s : sigs_) {
        sigs[s->id] = s.get();
        if (!s->copy_of) ids.emplace(s->cpp, s->id);
    }
    for (const auto& a : arrs_) arrs[a->id] = a.get();
    // The only item that names a signal without driving it, or -1. Clocks, functions and other processes count as several.
    std::unordered_map<int, int> reader;
    const auto reads = [&](int id, int item) {
        if (const auto [r, fresh] = reader.emplace(id, item); !fresh && r->second != item) r->second = -1;
    };
    const auto mentions = [&](std::string_view code, int item) {
        each_name(code, [&](std::string_view name, size_t) {
            if (const auto id = ids.find(name); id != ids.end()) reads(id->second, item);
        });
    };
    std::vector<int> role(items_.size(), 0); // 1: settled logic, 2: clocked
    for (int i : comb) role[static_cast<size_t>(i)] = 1;
    for (int i : parts_[0].seq) role[static_cast<size_t>(i)] = 2;
    std::unordered_map<int, int> drivers;
    std::set<int> at_once; // What processes change before a commit
    for (size_t i = 0; i < items_.size(); ++i) {
        const Item& it = *items_[i];
        const int n = role[i] ? static_cast<int>(i) : -1;
        if (role[i] == 1) {
            for (int w : it.rw.writes) ++drivers[w];
            std::set<int> named = it.rw.reads;
            named_storage(it.code, ids, named);
            for (int r : named)
                if (!it.rw.writes.count(r)) reads(r, n);
            continue;
        }
        mentions(it.code, n);
        for (const auto* list : {&it.rw.reads, &it.rw.writes})
            for (int id : *list) reads(id, n);
        if (it.k == IK::Initial && !it.code.empty() && role[i] == 0 && it.wait_process < 0 && !use_coro_) continue;
        for (int w : it.rw.writes) {
            const auto s = sigs.find(w);
            const auto a = arrs.find(w);
            if (s != sigs.end() ? !s->second->nba || s->second->blk_process : a == arrs.end() || !a->second->nba || stores_array(it.code, a->second->cpp)) at_once.insert(w);
        }
    }
    for (const auto& [it, text] : coro_launch_items_) {
        mentions(text, -1);
        for (const auto* list : {&it->rw.reads, &it->rw.writes})
            for (int id : *list) reads(id, -1);
        for (int w : it->rw.writes)
            if (const auto s = sigs.find(w); s == sigs.end() || !s->second->nba || s->second->blk_process) at_once.insert(w);
    }
    for (int w : late_writes_) at_once.insert(w);
    for (const auto* list : {&parts_[0].edge_code, &parts_[0].chg_code})
        for (const auto& code : *list) mentions(code, -1);
    const auto function = [&](const Fn& f) {
        for (const auto* list : {&f.rwset.reads, &f.rwset.writes})
            for (int id : *list) reads(id, -1);
    };
    for (const auto& f : fns_) function(*f);
    for (const auto& c : classes_)
        for (const Fn* m : c->methods) function(*m);
    // The statements of one block run in order. One that moves out sees the last value of each variable.
    std::map<int, std::unordered_map<int, std::pair<int, int>>> written; // By block and variable: last writer and how many
    for (int i : comb)
        if (const Item& it = *items_[static_cast<size_t>(i)]; it.grp >= 0)
            for (int w : it.rw.writes) {
                auto& last = written[it.grp][w];
                last.first = std::max(last.first, it.gidx);
                ++last.second;
            }
    std::set<int> loops;
    for (const auto& unit : settle_units_)
        if (unit.size() > 1) loops.insert(unit.begin(), unit.end());

    std::unordered_map<int, bool> computing; // Processes that only compute. They still do with more logic of that kind.
    const auto computes = [&](int process) {
        const auto [at, fresh] = computing.emplace(process, false);
        if (fresh) at->second = only_computes(items_[static_cast<size_t>(process)]->code);
        return at->second;
    };
    // The text of a process while logic moves into it. All of it is put together once, at the end, on one level: large
    // processes take in thousands of items, and compilers limit how deep blocks may nest.
    struct Text {
        decltype(only_branches({})) split; // As long as all of the logic belongs to one of two branches
        std::vector<std::string> before;
    };
    std::map<int, Text> texts;
    std::unordered_map<std::string_view, std::string> renames; // Of all wires that moved
    const auto joined = [](const auto& split) {
        return "    if (" + split.condition + ") {\n" + split.yes + (split.no.empty() ? "" : "    } else {\n" + split.no) + "    }\n";
    };
    std::set<int> moved;
    for (auto at = comb.rbegin(); at != comb.rend(); ++at) {
        Item& it = *items_[static_cast<size_t>(*at)];
        if (it.rw.writes.empty() || loops.count(*at) || (it.implicit_list && it.rw.reads.empty()) || (it.continuous && ref1(it.continuous, "Delay")) || it.is_inout_bind) continue;
        int to = -2;
        bool fits = true;
        for (int w : it.rw.writes) {
            const auto s = sigs.find(w);
            const auto r = reader.find(w);
            fits = fits && s != sigs.end() && r != reader.end() && r->second >= 0 && role[static_cast<size_t>(r->second)] == 2 && (to == -2 || to == r->second) &&
                   plain_wire(*s->second) && !folds_.contains(w) && !buses_.contains(w) && !pick_row_of_.contains(w) && drivers.at(w) == 1 && !it.rw.reads.count(w);
            if (!fits) break;
            to = r->second;
        }
        if (!fits) continue;
        Item& process = *items_[static_cast<size_t>(to)];
        if (process.wait_process >= 0 || process.iff || !computes(to) || !only_computes(it.code) || names(it.code, "return")) continue;
        fits = std::all_of(it.rw.reads.begin(), it.rw.reads.end(), [&](int r) {
            if (at_once.count(r)) return false;
            if (it.grp < 0) return true;
            const auto& block = written[it.grp];
            const auto last = block.find(r);
            return last == block.end() || (last->second.second == 1 && last->second.first < it.gidx);
        });
        if (!fits) continue;
        // Each wire has to get its whole value every time, or it keeps the one from before.
        std::unordered_map<std::string_view, std::string> locals;
        std::string declarations;
        const bool parts = (it.k == IK::Cont || it.k == IK::Bind) && !it.prim && it.net < 0; // The same bits each time, and the others stay zero
        for (int w : it.rw.writes) {
            const Sig& s = *sigs.at(w);
            const std::string local = "_now" + std::to_string(w) + "_";
            bool first = true, whole = parts;
            Reach reach{it.code};
            each_name(it.code, [&](std::string_view name, size_t p) {
                if (!std::exchange(first, first && name != s.cpp) || name != s.cpp || whole) return;
                const std::string_view after = std::string_view(it.code).substr(p + name.size());
                whole = after.starts_with(" = ") && reach.statement(p) && !names(std::string(after.substr(0, after.find(";\n"))), s.cpp);
            });
            fits = fits && whole && !first;
            locals.emplace(s.cpp, local);
            declarations += "    " + stype(s.w) + " " + local + (s.w > 64 ? "{};\n" : " = 0;\n");
        }
        if (!fits) continue;
        const std::string code = declarations + "    {\n" + it.code + "    }\n";
        const auto uses = [&](const std::string& text) { return std::any_of(locals.begin(), locals.end(), [&](const auto& l) { return names(text, std::string(l.first)); }); };
        const auto [text, fresh] = texts.try_emplace(to);
        if (fresh) text->second.split = only_branches(process.code);
        if (auto& split = text->second.split; split && (uses(split->condition) || uses(split->yes) == uses(split->no))) {
            process.code = joined(*split);
            split.reset();
        }
        if (auto& split = text->second.split) {
            std::string& branch = uses(split->yes) ? split->yes : split->no;
            branch.insert(0, indented(code, 4));
        } else text->second.before.push_back(code);
        renames.merge(locals);
        for (int w : it.rw.writes) {
            process.rw.reads.erase(w);
            sunk_wires_.insert(w);
        }
        for (int r : it.rw.reads) {
            process.rw.reads.join(it.rw.reads, r, r);
            const auto from = reader.find(r); // The process reads it now. Another reader of the same signal stays.
            if (from == reader.end() || from->second == *at) reader[r] = to;
            else if (from->second != to) from->second = -1;
        }
        it.code.clear();
        it.rw = RW{};
        moved.insert(*at);
    }
    if (moved.empty()) return;
    for (auto& [i, text] : texts) {
        std::string& code = items_[static_cast<size_t>(i)]->code;
        std::string all;
        for (auto before = text.before.rbegin(); before != text.before.rend(); ++before) all += *before; // The last one to move comes first
        code = renamed(all + (text.split ? joined(*text.split) : code), renames);
    }
    std::erase_if(comb, [&](int i) { return moved.count(i) != 0; });
    std::vector<int> place(settle_units_.size(), -1); // Of the units that stay
    std::vector<std::vector<int>> units;
    for (size_t u = 0; u < place.size(); ++u)
        if (settle_units_[u].size() != 1 || !moved.count(settle_units_[u].front())) {
            place[u] = static_cast<int>(units.size());
            units.push_back(std::move(settle_units_[u]));
        }
    std::remove_reference_t<decltype(settle_after_)> after(units.size());
    for (size_t u = 0; u < place.size(); ++u)
        if (place[u] >= 0)
            for (int v : settle_after_[u])
                if (place[static_cast<size_t>(v)] >= 0) after[static_cast<size_t>(place[u])].insert(place[static_cast<size_t>(v)]);
    settle_units_ = std::move(units);
    settle_after_ = std::move(after);
}
