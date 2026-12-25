// Gives every piece of a bus a variable of its own if the bus is only used in fixed pieces.
// Part of class Gen; see split_buses().

    struct BusPiece { int64_t lo = 0; Sig* sig = nullptr; };
    std::unordered_map<int, std::vector<BusPiece>> buses_; // pieces of each split bus by position, by signal id

    // The piece of a split bus that contains W bits from bit LO.
    const BusPiece* bus_piece(const Sig* s, int64_t lo, uint32_t w) const {
        if (buses_.empty()) return nullptr;
        const auto bus = buses_.find(s->id);
        if (bus == buses_.end()) return nullptr;
        const auto next = std::upper_bound(bus->second.begin(), bus->second.end(), lo, [](int64_t at, const BusPiece& p) { return at < p.lo; });
        if (next == bus->second.begin()) return nullptr;
        const BusPiece& p = *std::prev(next);
        return lo + w <= p.lo + p.sig->w ? &p : nullptr;
    }

    // A read of a split bus of which only bits inside a piece are wanted. The select around it finds
    // them in the text with read_of_piece(). The name of the bus stays in text that no select takes
    // apart, so that misplaced_wires() reports it and the bus is kept whole.
    static std::string piece_text(const std::string& value, int64_t lo, uint32_t w, std::string_view bus) {
        return "(" + value + ")._piece(" + std::to_string(lo) + ", " + std::to_string(w) + ", " + std::string(bus) + ")";
    }

    // WIDTH bits from bit LO of a base made by piece_text(), or nothing if BASE is anything else.
    static std::optional<std::string> read_of_piece(std::string_view base, const std::string& lo, uint32_t width) {
        constexpr std::string_view call = ")._piece(";
        const size_t end = base.rfind(call);
        if (end == std::string_view::npos || !base.starts_with('(') || !base.ends_with(')')) return std::nullopt;
        const auto at = constant_index(lo);
        if (!at) return std::nullopt;
        const std::string_view numbers = base.substr(end + call.size(), base.size() - end - call.size() - 1);
        const size_t first = numbers.find(", "), second = numbers.find(", ", first + 2);
        const int64_t from = *constant_index(std::string(numbers.substr(0, first)));
        const auto w = static_cast<uint32_t>(*constant_index(std::string(numbers.substr(first + 2, second - first - 2))));
        const std::string value(base.substr(1, end - 1));
        if (*at >= from && *at + width <= from + w) return slice_read(value, w, std::to_string(*at - from), width);
        return piece_text(value, from - *at, w, numbers.substr(second + 2)); // a row that holds the wanted bits
    }

    // Uses the accesses found by the first pass. A bus qualifies if every access is at a constant position and every
    // read lies within bits that are written together. True if logic must be generated again.
    bool split_buses() {
        if (!may_drop_wires()) return false;
        std::unordered_map<int, Sig*> open;
        std::unordered_map<std::string_view, int> ids;
        for (const auto& s : sigs_) {
            if (s->w < 2 || !plain_wire(*s)) continue;
            open[s->id] = s.get();
            ids.emplace(s->cpp, s->id);
        }
        const auto rule_out = [&](const std::set<int>& signals) {
            for (int id : signals) open.erase(id);
        };
        const auto rule_out_code = [&](std::string_view code) {
            each_name(code, [&](std::string_view name, size_t) {
                if (const auto id = ids.find(name); id != ids.end()) open.erase(id->second);
            });
        };
        for (const auto& part : parts_) {
            for (const auto& code : part.edge_code) rule_out_code(code);
            for (const auto& code : part.chg_code) rule_out_code(code);
        }
        const auto rule_out_function = [&](const Fn& f) {
            rule_out(f.rwset.reads);
            rule_out(f.rwset.writes);
        };
        for (const auto& f : fns_) rule_out_function(*f);
        for (const auto& c : classes_)
            for (const Fn* m : c->methods) rule_out_function(*m);

        using Range = std::pair<int64_t, int64_t>;
        std::unordered_map<int, std::vector<Range>> written, read;
        for (const auto& item : items_) {
            const Item& it = *item;
            const bool wires = (it.k == IK::Cont || it.k == IK::Bind || it.k == IK::Comb) && !it.prim && it.net < 0 && !it.is_inout_bind &&
                               !(it.continuous && ref1(it.continuous, "Delay"));
            if (!wires) rule_out(it.rw.writes);
            for (const auto& [access, ranges] : {std::pair(&it.rw.writes, &written), std::pair(&it.rw.reads, &read)})
                for (int id : *access) {
                    const auto s = open.find(id);
                    if (s == open.end()) continue;
                    const auto* bits = access->ranges(id);
                    if (!bits || std::any_of(bits->begin(), bits->end(), [&](const Range& r) { return r.first < 0 || r.second > s->second->w; })) open.erase(s);
                    else (*ranges)[id].insert((*ranges)[id].end(), bits->begin(), bits->end());
                }
        }
        std::map<int, std::vector<Range>> split;
        for (const auto& [id, s] : open) {
            auto pieces = written[id];
            std::sort(pieces.begin(), pieces.end());
            size_t last = 0; // Writes that overlap go to one piece.
            for (size_t i = 1; i < pieces.size(); ++i) {
                if (pieces[i].first < pieces[last].second) pieces[last].second = std::max(pieces[last].second, pieces[i].second);
                else pieces[++last] = pieces[i];
            }
            if (last == 0) continue;
            pieces.resize(last + 1);
            const auto inside = [&](const Range& r) {
                const auto next = std::upper_bound(pieces.begin(), pieces.end(), r.first, [](int64_t at, const Range& p) { return at < p.first; });
                return next != pieces.begin() && r.second <= std::prev(next)->second;
            };
            const auto& reads = read[id];
            if (std::all_of(reads.begin(), reads.end(), inside)) split[id] = std::move(pieces);
        }
        for (const auto& [id, pieces] : split) {
            const Sig* bus = open.at(id);
            for (const auto& [lo, hi] : pieces) {
                Sig* s = new_sig(nullptr, bus->cpp + "_" + std::to_string(lo), static_cast<uint32_t>(hi - lo), false, false);
                s->is_net = bus->is_net;
                s->blk_process = bus->blk_process;
                s->blk_initial = bus->blk_initial;
                s->is_2state = bus->is_2state;
                s->trace_off = true;
                s->sv_name = bus->sv_name;
                s->scope_idx = bus->scope_idx;
                buses_[id].push_back({lo, s});
            }
        }
        return !split.empty();
    }

    // Whether the code of an item only stores one variable in another of the same width.
    static bool renames(std::string_view code, const Sig& copy, const Sig& source) {
        std::string_view value = only_assignment(code, copy.cpp);
        if (copy.w != source.w) return false;
        while (value.starts_with("static_cast<uint") || value.starts_with('(')) {
            if (!value.ends_with(')')) return false;
            value.remove_prefix(value.find('(') + 1);
            value.remove_suffix(1);
        }
        return value == source.cpp;
    }
