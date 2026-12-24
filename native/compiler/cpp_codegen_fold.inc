// Puts the expression of a wire that is read once into the place that reads it.
// Part of class Gen; see fold_wires().

    std::unordered_set<int> folded_;      // wires that no longer exist in the model
    const std::unordered_set<std::string>* fold_keep_ = nullptr; // wires that a previous attempt could not remove

    static bool ident_start(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
    static bool ident_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

    // Calls use(name, position) for every identifier in C++ text.
    template<class Use> static void each_name(std::string_view text, Use&& use) {
        for (size_t i = 0; i < text.size();) {
            const char c = text[i];
            if (!ident_char(c)) { ++i; continue; }
            size_t end = i + 1;
            while (end < text.size() && ident_char(text[end])) ++end;
            if (ident_start(c)) use(text.substr(i, end - i), i);
            i = end; // A number and its suffix are skipped together.
        }
    }

    // True if the expression only reads variables: moving it or skipping it changes nothing else.
    // `depth` receives its deepest bracket nesting.
    static bool pure_value(std::string_view e, int& depth) {
        static const std::unordered_set<std::string_view> calls = {
            "vsim_ard", "vsim_bit", "vsim_par", "vsim_rep", "vsim_sar", "vsim_sdiv", "vsim_sext", "vsim_shl",
            "vsim_shr", "vsim_slice_shr", "vsim_smod", "vsim_udiv", "vsim_umod"};
        int level = 0;
        depth = 0;
        for (size_t i = 0; i < e.size(); ++i) {
            const char c = e[i];
            const char next = i + 1 < e.size() ? e[i + 1] : '\0';
            if (ident_char(c)) {
                size_t end = i + 1;
                while (end < e.size() && ident_char(e[end])) ++end;
                const std::string_view name = e.substr(i, end - i);
                if (name == "static_cast") {
                    end = e.find('>', end);
                    if (end == std::string_view::npos) return false;
                    ++end;
                } else if (end < e.size() && (e[end] == '<' || e[end] == ':')) {
                    return false; // template or qualified name
                } else if (end < e.size() && e[end] == '(' && !calls.contains(name)) {
                    return false;
                }
                i = end - 1;
                continue;
            }
            switch (c) {
                case '(': case '[':
                    if (c == '[' && (i == 0 || !(ident_char(e[i - 1]) || e[i - 1] == ']'))) return false; // lambda
                    depth = std::max(depth, ++level);
                    break;
                case ')': case ']':
                    if (--level < 0) return false;
                    break;
                case ';': case '{': case '}': case '"': case '\'': case '#': case '\n': return false;
                case '+': case '-':
                    if (next == c || next == '=') return false;
                    break;
                case '*': case '/': case '%': case '^':
                    if (next == '=') return false;
                    break;
                case '&': case '|':
                    if (next == '=') return false;
                    if (next == c) ++i;
                    break;
                case '<': case '>':
                    if (next == c) {
                        ++i;
                        if (i + 1 < e.size() && e[i + 1] == '=') return false;
                    } else if (next == '=') ++i;
                    break;
                case '=': case '!':
                    if (next == '=') ++i;
                    else if (c == '=') return false;
                    break;
                default: break;
            }
        }
        return level == 0;
    }

    // The value in `    name = value;`, or nothing if the code does anything else.
    static std::string_view only_assignment(std::string_view code, std::string_view name) {
        const auto blank = [](char c) { return c == ' ' || c == '\n'; };
        while (!code.empty() && blank(code.front())) code.remove_prefix(1);
        while (!code.empty() && blank(code.back())) code.remove_suffix(1);
        if (!code.starts_with(name)) return {};
        code.remove_prefix(name.size());
        if (!code.starts_with(" = ") || !code.ends_with(';')) return {};
        code.remove_prefix(3);
        code.remove_suffix(1);
        return code;
    }

    // A wire that only one statement of the combinational logic reads needs no storage: its value is
    // computed where it is read. This runs on the final text of the items. The evaluation order is
    // known by then, and the reader runs after everything that the wire is computed from, so the
    // moved expression sees the same values. A loop would run it more often, so loops are left alone.
    void fold_wires() {
        folded_.clear();
        if (!opts_.fold_wires || vpi() || opts_.root_access || opts_.savable || cov_active_ || any_force_ ||
            opts_.x_initial_mode || opts_.x_assign_mode)
            return;
        constexpr size_t max_value = 4096; // Larger values gain nothing and make long lines.
        constexpr int max_depth = 120;     // Compilers limit bracket nesting (Clang: 256).

        std::unordered_map<std::string_view, Sig*> wires;
        std::unordered_map<int, Sig*> by_id;
        for (const auto& s : sigs_) {
            if (s->local || s->top_port || s->nba || s->forced || s->vkind || s->mixed_record || s->parr || s->alias_of ||
                s->static_prop || s->is_static_formal || s->is_scalar_ref || s->w > 64 || s->cpp.empty() ||
                !std::all_of(s->cpp.begin(), s->cpp.end(), ident_char) || (fold_keep_ && fold_keep_->contains(s->cpp)))
                continue;
            wires.emplace(s->cpp, s.get());
            by_id.emplace(s->id, s.get());
        }

        // Who mentions each wire. Anything outside the ordered combinational logic rules it out.
        struct Use { int writer = -1, reader = -1; bool other = false; };
        std::unordered_map<int, Use> uses;
        std::unordered_set<int> ordered;
        for (const auto& part : parts_) ordered.insert(part.comb.begin(), part.comb.end());
        const auto rule_out = [&](std::string_view text) {
            each_name(text, [&](std::string_view name, size_t) {
                if (const auto w = wires.find(name); w != wires.end()) uses[w->second->id].other = true;
            });
        };
        for (const auto& part : parts_) {
            for (const auto& code : part.edge_code) rule_out(code);
            for (const auto& code : part.chg_code) rule_out(code);
        }
        for (size_t i = 0; i < items_.size(); ++i) {
            const Item& it = *items_[i];
            const int n = static_cast<int>(i);
            if (!ordered.contains(n) || loop_of_.contains(n)) {
                rule_out(it.code);
                continue;
            }
            for (int w : it.rw.writes)
                if (by_id.contains(w)) {
                    Use& u = uses[w];
                    if (u.writer >= 0) u.other = true;
                    u.writer = n;
                }
            each_name(it.code, [&](std::string_view name, size_t) {
                const auto w = wires.find(name);
                if (w == wires.end() || it.rw.writes.contains(w->second->id)) return;
                Use& u = uses[w->second->id];
                if (u.reader >= 0) u.other = true;
                u.reader = n;
            });
        }

        for (const auto& part : parts_) {
            std::unordered_map<int, size_t> place;
            for (size_t j = 0; j < part.comb.size(); ++j) place.emplace(part.comb[j], j);
            for (int n : part.comb) {
                Item& it = *items_[static_cast<size_t>(n)];
                if (it.rw.writes.size() != 1) continue;
                const auto found = by_id.find(*it.rw.writes.begin());
                if (found == by_id.end()) continue;
                Sig* wire = found->second;
                const Use& u = uses[wire->id];
                if (u.other || u.writer != n || u.reader < 0 || it.rw.reads.contains(wire->id)) continue;
                if (const auto p = place.find(u.reader); p == place.end() || p->second <= place.at(n)) continue;
                Item& reader = *items_[static_cast<size_t>(u.reader)];
                if (intersects(reader.rw.writes, it.rw.reads)) continue;
                const std::string_view value = only_assignment(it.code, wire->cpp);
                int depth = 0;
                if (value.empty() || value.size() > max_value || !pure_value(value, depth) || depth > max_depth) continue;
                // Read as a value, once, and not inside a loop.
                const std::string read = "static_cast<uint64_t>(" + wire->cpp + ")";
                const size_t at = reader.code.find(read);
                if (at == std::string::npos) continue;
                const std::string_view before = std::string_view(reader.code).substr(0, at);
                if (before.find("for (") != std::string_view::npos || before.find("while (") != std::string_view::npos ||
                    before.find("do {") != std::string_view::npos)
                    continue;
                std::string moved = "static_cast<uint64_t>(static_cast<" + stype(wire->w) + ">(" + std::string(value) + "))";
                reader.code.replace(at, read.size(), moved);
                reader.rw.reads.erase(wire->id);
                reader.rw.reads.insert(it.rw.reads.begin(), it.rw.reads.end());
                it.code.clear();
                it.rw = RW{};
                folded_.insert(wire->id);
            }
        }
    }

    // Names of folded wires that generated text still mentions.
    void find_folded(std::string_view text, std::unordered_set<std::string>& out) const {
        if (folded_.empty()) return;
        std::unordered_set<std::string_view> gone;
        for (const auto& s : sigs_)
            if (folded_.contains(s->id)) gone.insert(s->cpp);
        each_name(text, [&](std::string_view name, size_t) {
            if (gone.contains(name)) out.emplace(name);
        });
    }
