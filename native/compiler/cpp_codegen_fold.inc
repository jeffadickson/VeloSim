// Combinational wires that need no storage in the model. Part of class Gen.
// fold_wires() puts the driver of a wire that is read once into the place that reads it.
// keep_wires_local() keeps a wire that only one block of settled logic uses in a local variable there.

    struct Fold { Item* driver = nullptr; Item* reader = nullptr; };
    std::unordered_map<int, Fold> folds_;             // wires that have no storage, by signal id
    std::unordered_set<const Item*> folded_items_;    // their drivers, which emit no code of their own
    const Item* folding_ = nullptr;                   // the driver that gen_item() may generate next
    const std::unordered_set<std::string>* fold_keep_ = nullptr; // wires that a previous attempt could not remove

    // Generated text is ASCII, and asking the C library about each character took 5% of the generator's time.
    static constexpr bool ident_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
    static constexpr bool ident_char(char c) { return ident_start(c) || (c >= '0' && c <= '9'); }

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
            "vsim_ard", "vsim_bit", "vsim_par", "vsim_pick", "vsim_pick_from", "vsim_rep", "vsim_sar", "vsim_sdiv", "vsim_sext", "vsim_shl",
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

    // Whether wires may lose their storage: nothing outside the model can look at them.
    bool may_drop_wires() const {
        return opts_.fold_wires && opts_.inline_processes && !opts_.four_state && !registry() && !opts_.root_access && !opts_.savable &&
               !cov_active_ && !opts_.x_initial_mode && !opts_.x_assign_mode;
    }

    // An internal variable that holds a plain number.
    bool plain_wire(const Sig& s) const {
        return !s.local && !s.copy_of && !s.top_port && !s.nba && !s.forced && !s.vkind && !s.mixed_record && !s.string_record &&
               !s.parr && !s.alias_of && !host_writes(&s) && !s.static_prop && !s.is_static_formal && !s.is_scalar_ref && !s.init &&
               !s.cpp.empty() && std::all_of(s.cpp.begin(), s.cpp.end(), ident_char) && !(fold_keep_ && fold_keep_->contains(s.cpp));
    }

    // A wire that only one statement of the combinational logic reads needs no storage: its value is
    // computed where it is read. The first pass has found every access, and its text shows how a wire
    // is read. This only decides. The final pass then generates the driver in place of the reference,
    // see rd(), and misplaced_wires() checks that nothing else mentions the wire.
    void fold_wires() {
        if (!may_drop_wires()) return;
        constexpr size_t max_value = 4096; // Larger values gain nothing and make long lines.
        constexpr int max_depth = 100;     // Compilers limit bracket nesting (Clang: 256).

        struct Use { Sig* wire = nullptr; int writer = -1, reader = -1; bool other = false; };
        std::unordered_map<int, Use> uses;
        std::unordered_map<std::string_view, int> ids; // also of the copies that share the wire's storage
        for (const auto& s : sigs_) {
            if (!plain_wire(*s) || s->w > 64) continue;
            uses[s->id].wire = s.get();
            ids.emplace(s->cpp, s->id);
        }
        for (const auto& [id, copy] : copies_)
            if (uses.contains(storage(copy)->id)) ids.emplace(copy->cpp, storage(copy)->id);
        const auto rule_out = [&](const std::set<int>& signals) {
            for (int id : signals)
                if (const auto u = uses.find(id); u != uses.end()) u->second.other = true;
        };
        const auto rule_out_code = [&](std::string_view code) {
            each_name(code, [&](std::string_view name, size_t) {
                if (const auto id = ids.find(name); id != ids.end()) uses[id->second].other = true;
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
        for (size_t i = 0; i < items_.size(); ++i) {
            const Item& it = *items_[i];
            const int n = static_cast<int>(i);
            if (it.k != IK::Cont && it.k != IK::Bind && it.k != IK::Comb) {
                rule_out(it.rw.reads);
                rule_out(it.rw.writes);
                rule_out_code(it.code);
                continue;
            }
            for (int w : it.rw.writes)
                if (const auto u = uses.find(w); u != uses.end()) {
                    if (u->second.writer >= 0) u->second.other = true;
                    u->second.writer = n;
                }
            each_name(it.code, [&](std::string_view name, size_t) {
                const auto id = ids.find(name);
                if (id == ids.end() || it.rw.writes.contains(id->second)) return;
                Use& u = uses[id->second];
                if (u.reader >= 0) u.other = true; // Read twice
                u.reader = n;
            });
        }
        for (size_t i = 0; i < items_.size(); ++i)
            for (int r : items_[i]->rw.reads)
                if (const auto u = uses.find(r); u != uses.end() && u->second.reader != static_cast<int>(i))
                    u->second.other = true; // Read by a function that the item calls

        // Every driver goes into at most one reader. Work from the innermost drivers outward, so that
        // sizes and accesses are complete when a driver is folded itself. Rings never get their turn.
        struct Driver { int wire = 0, reader = -1; };
        std::map<int, Driver> drivers;
        std::unordered_map<int, int> waiting, depth;
        std::unordered_map<int, size_t> size;
        for (const auto& [id, u] : uses) {
            if (u.other || u.writer < 0 || u.reader < 0) continue;
            const Item& it = *items_[static_cast<size_t>(u.writer)];
            const Item& reader = *items_[static_cast<size_t>(u.reader)];
            // `always @*` runs when something it reads changes, so it needs a signal to wait for.
            if (it.rw.writes.size() != 1 || it.implicit_list || (reader.implicit_list && it.rw.reads.empty())) continue;
            if (it.grp >= 0 && it.grp == reader.grp) continue; // Order within one block matters.
            const std::string_view value = only_assignment(it.code, u.wire->cpp);
            // An assignment to a part keeps the other bits, which then have to be stored.
            if (names(std::string(value), u.wire->cpp)) continue;
            int nesting = 0;
            if (value.empty() || !pure_value(value, nesting) || !read_once_as_value(reader.code, id, ids)) continue;
            drivers[u.writer] = {id, u.reader};
            depth[u.writer] = nesting;
            size[u.writer] = value.size();
            ++waiting[u.reader];
        }
        // A block may write a variable several times. A wire behind it shows only the last value, so the
        // block must not read the variable itself in place of the wire.
        std::unordered_map<int, std::set<int>> block_writes;
        for (const auto& it : items_)
            if (it->grp >= 0) block_writes[it->grp].insert(it->rw.writes.begin(), it->rw.writes.end());
        std::vector<int> ready;
        for (const auto& [n, driver] : drivers)
            if (!waiting.contains(n)) ready.push_back(n);
        std::unordered_map<int, int> inner; // deepest nesting of what has been folded into an item
        for (size_t next = 0; next < ready.size(); ++next) {
            const int n = ready[next];
            const Driver& driver = drivers.at(n);
            Item& it = *items_[static_cast<size_t>(n)];
            Item& reader = *items_[static_cast<size_t>(driver.reader)];
            const int nesting = depth[n] + inner[n] + 2;
            if (size[n] <= max_value && nesting <= max_depth && !intersects(reader.grp >= 0 ? block_writes[reader.grp] : reader.rw.writes, it.rw.reads)) {
                reader.rw.reads.erase(driver.wire);
                for (int id : it.rw.reads) reader.rw.reads.join(it.rw.reads, id, id);
                inner[driver.reader] = std::max(inner[driver.reader], nesting);
                size[driver.reader] += size[n];
                // Later steps weigh items by their text, so put the value there now as well.
                const auto [at, length] = place_of_read(reader.code, driver.wire, ids);
                reader.code.replace(at, length, only_assignment(it.code, uses.at(driver.wire).wire->cpp));
                it.code.clear();
                it.rw = RW{};
                folds_.emplace(driver.wire, Fold{&it, &reader});
                folded_items_.insert(&it);
            }
            if (--waiting[driver.reader] == 0 && drivers.contains(driver.reader)) ready.push_back(driver.reader);
        }
    }

    // Whether the only mention of a wire reads its value outside any loop.
    bool read_once_as_value(std::string_view code, int wire, const std::unordered_map<std::string_view, int>& ids) const {
        constexpr std::string_view cast = "static_cast<uint64_t>(";
        bool value = false;
        each_name(code, [&](std::string_view name, size_t at) {
            const auto id = ids.find(name);
            if (id == ids.end() || id->second != wire) return;
            const std::string_view before = code.substr(0, at);
            const size_t end = at + name.size();
            value = before.ends_with(cast) && end < code.size() && code[end] == ')';
            for (const std::string_view loop : {"for (", "while (", "do {"})
                if (before.find(loop) != std::string_view::npos) value = false;
        });
        return value;
    }

    // Where the text of an item names a wire: position and length.
    static std::pair<size_t, size_t> place_of_read(std::string_view code, int wire, const std::unordered_map<std::string_view, int>& ids) {
        std::pair<size_t, size_t> place{0, 0};
        each_name(code, [&](std::string_view name, size_t at) {
            if (const auto id = ids.find(name); id != ids.end() && id->second == wire) place = {at, name.size()};
        });
        return place;
    }

    // The driver of a folded wire, or nothing if `s` is not read in the place it was folded into.
    // Item::rhs in scope Item::rscope is its expression if it is a continuous assignment.
    Item* folded_driver(Sig* s) const {
        if (folds_.empty() || !cur_item_) return nullptr;
        const auto fold = folds_.find(storage(s)->id);
        return fold != folds_.end() && (fold->second.reader == cur_item_ || fold->second.reader == cur_item_->origin) ? fold->second.driver : nullptr;
    }

    // The value of a folded wire, generated in the driver's own scope.
    std::string folded_value(Sig* s, Item& driver) {
        s = storage(s);
        auto saved = std::tie(settle_item_, cur_item_, cur_rw_, cur_scope_, cur_fn_, cur_part_, cur_root_stmt_, track_);
        const auto state = std::make_tuple(settle_item_, cur_item_, cur_rw_, cur_scope_, cur_fn_, cur_part_, cur_root_stmt_, track_);
        auto labels = std::move(loop_labels_);
        std::string flag = std::move(chg_);
        const auto wanted = std::exchange(part_of_, std::nullopt);
        folding_ = &driver;
        track_ = false;
        gen_item(driver);
        saved = state;
        loop_labels_ = std::move(labels);
        chg_ = std::move(flag);
        part_of_ = wanted;
        std::string code = std::move(driver.code);
        put_constants(code); // The reader may be an item that keeps its names
        const RW rw = std::move(driver.rw);
        driver.code.clear();
        driver.rw = RW{};
        const std::string_view value = only_assignment(code, s->cpp);
        int nesting = 0;
        // misplaced_wires() finds the name and has the model generated again with the wire in place.
        if (value.empty() || !pure_value(value, nesting)) return "static_cast<uint64_t>(" + s->cpp + ")";
        if (cur_rw_)
            for (int id : rw.reads) cur_rw_->reads.join(rw.reads, id, id);
        return "static_cast<uint64_t>(static_cast<" + stype(s->w) + ">(" + std::string(value) + "))";
    }

    // Items that run together, in order, and their code.
    struct Block {
        std::vector<int> items;
        std::string code;
    };
    int block_plans_ = 0; // calls of keep_wires_local()
    struct LocalWire { int plans = 0; size_t mentions = 0; };
    std::unordered_map<int, LocalWire> local_wires_; // by signal id

    // Follows C++ text and tells whether a statement that starts at a place always runs.
    struct Reach {
        std::string_view text;
        size_t at = 0;
        char last = ';';             // the last character that is not blank
        std::vector<bool> outer;     // for each open brace, whether the code around it always runs
        bool always = true;          // the innermost block does
        bool left = false;           // an earlier jump may skip what follows

        bool statement(size_t place) {
            while (at < place) {
                const char c = text[at];
                if (c == '"' || c == '\'') {
                    for (++at; at < text.size() && text[at] != c; ++at)
                        if (text[at] == '\\') ++at;
                    ++at;
                    last = c;
                    continue;
                }
                if (ident_start(c)) {
                    const size_t start = at;
                    while (at < text.size() && ident_char(text[at])) ++at;
                    const std::string_view word = text.substr(start, at - start);
                    left |= word == "goto" || word == "return" || word == "co_await" || word == "co_return";
                    last = c;
                    continue;
                }
                if (c == '{') {
                    outer.push_back(always);
                    always = always && starts();
                } else if (c == '}' && !outer.empty()) {
                    always = outer.back();
                    outer.pop_back();
                }
                if (c != ' ' && c != '\n') last = c;
                ++at;
            }
            return always && !left && starts();
        }
        bool starts() const { return last == ';' || last == '{' || last == '}'; }
    };

    // A wire that one block writes in full before it reads it, and that nothing else uses, keeps no
    // value between two runs of the block. As a local variable it can stay in a register. This
    // declares such wires at the top of each block. A model may hold several versions of its logic,
    // each with its own blocks: a wire that is local in every version has no storage at all, and one
    // that is local in some is out of date in the model after those have run.
    // Wires over 64 bits stay in the model: clang reads a part at a variable position of a local one
    // through far more code.
    // Functions that several blocks call (`shared`) use wires by name, so those stay in the model too.
    void keep_wires_local(std::vector<Block>& blocks, std::string_view shared) {
        ++block_plans_;
        if (!may_drop_wires()) return;
        std::unordered_map<std::string_view, const Sig*> wires;
        for (const auto& s : sigs_)
            if (s->w <= 64 && !folds_.contains(s->id) && !buses_.contains(s->id) && !turns_back_.contains(s->id) && !pick_row_of_.contains(s->id) && plain_wire(*s)) wires.emplace(s->cpp, s.get());
        each_name(shared, [&](std::string_view name, size_t) { wires.erase(name); });
        std::unordered_map<int, int> user; // the only block that uses a wire, or -1
        const auto use = [&](const RW& rw, int block) {
            for (const auto* list : {&rw.reads, &rw.writes})
                for (int id : *list)
                    if (const auto [u, fresh] = user.emplace(id, block); !fresh && u->second != block) u->second = -1;
        };
        // Assignments of constant parts run every time and always write the same bits. Bits that no
        // assignment writes stay zero, so these wires can start at zero as well.
        std::unordered_set<int> in_parts, not_in_parts;
        for (const auto& it : items_) {
            const bool assignment = (it->k == IK::Cont || it->k == IK::Bind) && !it->prim && it->net < 0 && !it->is_inout_bind &&
                                    !(it->continuous && ref1(it->continuous, "Delay"));
            for (int w : it->rw.writes) (assignment && !it->rw.reads.contains(w) ? in_parts : not_in_parts).insert(w);
        }
        std::vector<int> block_of(items_.size(), -1);
        for (size_t b = 0; b < blocks.size(); ++b)
            for (int i : blocks[b].items) block_of[static_cast<size_t>(i)] = static_cast<int>(b);
        for (size_t i = 0; i < items_.size(); ++i) use(items_[i]->rw, block_of[i]);
        for (const auto& f : fns_) use(f->rwset, -1);
        for (const auto& c : classes_)
            for (const Fn* m : c->methods) use(m->rwset, -1);
        for (size_t b = 0; b < blocks.size(); ++b) {
            const std::string_view text = blocks[b].code;
            struct Seen { size_t count = 0; bool local = false; };
            std::unordered_map<const Sig*, Seen> seen;
            std::vector<const Sig*> locals;
            Reach reach{text};
            each_name(text, [&](std::string_view name, size_t at) {
                const auto wire = wires.find(name);
                if (wire == wires.end()) return;
                Seen& s = seen[wire->second];
                if (s.count++) return;
                const auto u = user.find(wire->second->id);
                if (u == user.end() || u->second != static_cast<int>(b)) return;
                if (!in_parts.contains(wire->second->id) || not_in_parts.contains(wire->second->id)) {
                    const std::string_view after = text.substr(at + name.size());
                    if (!after.starts_with(" = ") || !reach.statement(at)) return;
                    bool reads_itself = false;
                    each_name(after.substr(0, after.find(";\n")), [&](std::string_view other, size_t) { reads_itself |= other == name; });
                    if (reads_itself) return;
                }
                s.local = true;
                locals.push_back(wire->second);
            });
            std::string declarations;
            for (const Sig* s : locals) {
                declarations += "    " + wire_declaration(*s);
                LocalWire& wire = local_wires_[s->id];
                ++wire.plans;
                wire.mentions += seen[s].count + 1;
            }
            blocks[b].code.insert(0, declarations);
        }
    }

    static std::string wire_declaration(const Sig& s) { return stype(s.w) + " " + s.cpp + (s.w > 64 ? "{};\n" : " = 0;\n"); }

    // Final once every version of the settled logic has been through keep_wires_local().
    bool has_storage(const Sig* s) const {
        if (folds_.contains(s->id) || buses_.contains(s->id) || sunk_wires_.contains(s->id) || shared_wires_.contains(s->id)) return false;
        const auto wire = local_wires_.find(s->id);
        return wire == local_wires_.end() || wire->second.plans < block_plans_;
    }

    // Whether some version of the settled logic keeps a wire local that another one stores.
    bool outdated_wires() const {
        return std::any_of(local_wires_.begin(), local_wires_.end(), [&](const auto& wire) { return wire.second.plans < block_plans_; });
    }

    // After settle_members(): only its text may refer to a wire whose storage can be out of date.
    void count_outdated_wires(std::string_view settled) {
        std::unordered_map<std::string_view, LocalWire*> wires;
        for (const auto& s : sigs_)
            if (const auto wire = local_wires_.find(s->id); wire != local_wires_.end() && wire->second.plans < block_plans_) {
                wire->second.mentions = 1; // The declaration of its storage
                wires.emplace(s->cpp, &wire->second);
            }
        each_name(settled, [&](std::string_view name, size_t) {
            if (const auto wire = wires.find(name); wire != wires.end()) ++wire->second->mentions;
        });
    }

    // Wires without storage, or with storage that can be out of date, that the generated text
    // mentions in a place that doesn't know it.
    std::unordered_set<std::string> misplaced_wires(const std::vector<std::string_view>& texts) const {
        std::unordered_set<std::string> names;
        if (folds_.empty() && buses_.empty() && local_wires_.empty() && sunk_wires_.empty() && shared_wires_.empty()) return names;
        std::unordered_map<std::string_view, size_t> expected, found;
        for (const auto& s : sigs_) {
            if (folds_.contains(s->id) || buses_.contains(s->id) || sunk_wires_.contains(s->id) || shared_wires_.contains(s->id)) expected.emplace(s->cpp, 0);
            else if (local_wires_.contains(s->id)) expected.emplace(s->cpp, local_wires_.at(s->id).mentions);
        }
        for (const std::string_view text : texts)
            each_name(text, [&](std::string_view name, size_t) {
                if (const auto wire = expected.find(name); wire != expected.end()) ++found[wire->first];
            });
        for (const auto& [name, count] : found)
            if (count != expected.at(name)) names.emplace(name);
        return names;
    }
