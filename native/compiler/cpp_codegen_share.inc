    // ---- One copy of the code that repeated instances run ----
    // A design with many equal instances has the same statements over and over, each copy with signals of its own.
    // Together they can be far larger than the instruction cache. Items whose text differs only in the signals call
    // one function, which gets the signals as parameters.

    // What the text of an item depends on, apart from its numbering.
    struct SharedItem {
        struct Slot {
            std::string name; // A signal, or one element of an array
            std::string type;
            bool wide = false, written = false, internal = false;
            std::vector<size_t> places;
        };
        std::string key; // Equal for items that can share their code
        std::vector<Slot> slots;
    };

    // The only item that uses each signal, or -1.
    std::unordered_map<int, int> only_users() const {
        std::unordered_map<int, int> user;
        const auto use = [&](const RW& rw, int item) {
            for (const auto* list : {&rw.reads, &rw.writes})
                for (int id : *list)
                    if (const auto [u, fresh] = user.emplace(id, item); !fresh && u->second != item) u->second = -1;
        };
        for (size_t i = 0; i < items_.size(); ++i) use(items_[i]->rw, static_cast<int>(i));
        for (const auto& f : fns_) use(f->rwset, -1);
        for (const auto& c : classes_)
            for (const Fn* m : c->methods) use(m->rwset, -1);
        return user;
    }

    struct Shareable {
        std::unordered_map<std::string_view, const Sig*> sigs;
        std::unordered_map<std::string_view, const Arr*> arrs;
        std::unordered_set<std::string_view> locals;
        std::unordered_map<int, int> user;
    };

    std::optional<SharedItem> shared_item(const std::string& text, int item, const Shareable& all) const {
        const RW& rw = items_[static_cast<size_t>(item)]->rw;
        SharedItem out;
        std::unordered_map<std::string, size_t> slots;
        std::unordered_map<std::string_view, size_t> locals;
        const std::string_view code = text;
        Reach reach{code};
        for (size_t i = 0; i < code.size();) {
            if (code[i] == '"') return std::nullopt;
            if (!ident_char(code[i])) {
                out.key += code[i++];
                continue;
            }
            size_t end = i + 1;
            while (end < code.size() && ident_char(code[end])) ++end;
            std::string_view name = code.substr(i, end - i);
            if (!ident_start(code[i])) {
                out.key += name;
                i = end;
                continue;
            }
            if (end + 1 < code.size() && code[end] == '.' && ident_start(code[end + 1])) {
                size_t last = end + 1;
                while (last < code.size() && ident_char(code[last])) ++last;
                if (all.sigs.contains(code.substr(i, last - i))) name = code.substr(i, (end = last) - i);
            }
            SharedItem::Slot slot;
            if (const auto s = all.sigs.find(name); s != all.sigs.end()) {
                const Sig& sig = *s->second;
                if (sig.vkind || sig.forced || sig.string_record || sig.mixed_record || sig.parr || sig.is_scalar_ref) return std::nullopt;
                const std::string_view after = code.substr(end);
                // The variables of a block are not among what it writes.
                const bool written = rw.writes.contains(sig.id) || after.starts_with(" = ");
                slot = {std::string(name), stype(sig.w), sig.w > 64, written, false, {}};
                const auto u = all.user.find(sig.id);
                // Written in full before it is read, and used nowhere else: it needs no place in the model.
                if (!slots.contains(slot.name) && !slot.wide && slot.written && may_drop_wires() && plain_wire(sig) && (u == all.user.end() || u->second == item) &&
                    after.starts_with(" = ") && reach.statement(i)) {
                    const std::string_view value = code.substr(end, code.find(";\n", end) - end);
                    slot.internal = true;
                    each_name(value, [&](std::string_view other, size_t) { slot.internal &= other != name; });
                }
            } else if (const auto a = all.arrs.find(name); a != all.arrs.end()) {
                constexpr std::string_view at = "[int64_t{";
                const Arr& arr = *a->second;
                const size_t close = code.find("}]", end);
                if (!code.substr(end).starts_with(at) || close == std::string_view::npos || arr.akind || arr.elem_is_str || arr.elem_is_real || arr.elem_is_event || rw.writes.contains(arr.id)) return std::nullopt;
                const std::string_view index = code.substr(end + at.size(), close - end - at.size());
                if (!std::all_of(index.begin(), index.end(), [](char c) { return c >= '0' && c <= '9'; })) return std::nullopt;
                end = close + 2;
                slot = {std::string(code.substr(i, end - i)), stype(arr.ew), arr.ew > 64, false, false, {}};
            } else if ((name.front() == '_' && name.find_first_of("0123456789") != std::string_view::npos) || all.locals.contains(name)) {
                const size_t n = locals.emplace(name, locals.size()).first->second;
                out.key += '%';
                for (char c : name) if (c < '0' || c > '9') out.key += c;
                out.key += std::to_string(n) + '%';
                i = end;
                continue;
            } else {
                out.key += name;
                i = end;
                continue;
            }
            const auto [found, fresh] = slots.emplace(slot.name, out.slots.size());
            const bool written = slot.written;
            if (fresh) {
                out.key += "$" + slot.type + (slot.written ? "w" : "") + (slot.internal ? "i" : "") + ",";
                out.slots.push_back(std::move(slot));
            }
            SharedItem::Slot& known = out.slots[found->second];
            if (written && !known.written) return std::nullopt; // Read before it is written
            out.key += "$" + std::to_string(found->second) + "$";
            known.places.push_back(i);
            i = end;
        }
        return out;
    }

    // The length of a text once its loops are unrolled.
    static size_t unrolled_length(std::string_view text) {
        constexpr std::string_view mark = "VSIM_UNROLL for (int32_t ";
        size_t length = 0, factor = 1;
        std::vector<size_t> outer; // The factor around each open brace
        size_t next = 1;           // The turns of the loop whose brace comes next
        for (size_t i = 0; i < text.size(); ++i) {
            length += factor;
            if (text[i] == '{') {
                outer.push_back(factor);
                factor *= std::exchange(next, 1);
            } else if (text[i] == '}' && !outer.empty()) {
                factor = outer.back();
                outer.pop_back();
            } else if (text[i] == 'V' && text.substr(i).starts_with(mark)) {
                // `= first; index <= last; index += step) {`
                int64_t numbers[3] = {0, 0, 1};
                size_t at = i + mark.size();
                for (int64_t& number : numbers) {
                    at = text.find("= ", at);
                    if (at == std::string_view::npos) return length;
                    at += 2;
                    std::from_chars(text.data() + at, text.data() + text.size(), number);
                }
                next = static_cast<size_t>(std::llabs(numbers[1] - numbers[0]) / std::max<int64_t>(1, std::llabs(numbers[2]))) + 1;
            }
        }
        return length;
    }

    // Moves the text of items that occur several times into functions, which it returns.
    std::string share_items(std::vector<std::string>& bodies, const std::vector<int>& firsts) const {
        // In characters. A copy runs a little faster than a shared function, which has to fetch its signals by
        // address, as long as the copies fit in the caches.
        const size_t too_much = opts_.share_code, smallest = std::min<size_t>(8 * 1024, too_much);
        Shareable all;
        for (const auto& s : sigs_) {
            if (s->local) all.locals.insert(s->cpp);
            else if (!s->copy_of) all.sigs.emplace(s->cpp, s.get());
        }
        for (const auto& a : arrs_)
            if (!a->copy_of) all.arrs.emplace(a->cpp, a.get());
        all.user = only_users();
        std::vector<SharedItem> items(bodies.size());
        std::unordered_map<std::string_view, std::vector<size_t>> alike;
        std::vector<std::string_view> order;
        for (size_t j = 0; j < bodies.size(); ++j) {
            if (loop_of_.contains(firsts[j]) || !only_computes(bodies[j]) || names(bodies[j], "return") || unrolled_length(bodies[j]) < smallest || reached_code(bodies[j]) != bodies[j]) continue;
            auto item = shared_item(bodies[j], firsts[j], all);
            if (!item) continue;
            items[j] = std::move(*item);
            auto& list = alike[items[j].key];
            if (list.empty()) order.push_back(items[j].key);
            list.push_back(j);
        }
        std::string functions;
        size_t count = 0;
        for (const auto key : order) {
            const auto& list = alike.at(key);
            const SharedItem& first = items[list[0]];
            const std::string text = bodies[list[0]];
            if (list.size() < 2 || unrolled_length(text) * list.size() < too_much) continue;
            std::vector<size_t> passed; // The slots that differ
            std::string parameters, before, after;
            std::map<size_t, std::pair<size_t, std::string>> renamed; // By place: length and new name
            for (size_t k = 0; k < first.slots.size(); ++k) {
                const auto& slot = first.slots[k];
                const std::string N = std::to_string(k);
                std::string name = "v" + N;
                if (slot.internal) before += "    " + slot.type + " v" + N + " = 0;\n";
                else if (std::all_of(list.begin(), list.end(), [&](size_t j) { return items[j].slots[k].name == slot.name; })) continue;
                else {
                    passed.push_back(k);
                    parameters += (parameters.empty() ? "" : ", ") + std::string(slot.written ? "" : "const ") + slot.type + (slot.wide || slot.written ? "& p" : " v") + N;
                    // A local copy can stay in a register, and the compiler knows that nothing else changes it.
                    if (slot.wide) name = "p" + N;
                    else if (slot.written) {
                        before += "    " + slot.type + " v" + N + " = p" + N + ";\n";
                        after += "    p" + N + " = v" + N + ";\n";
                    }
                }
                for (size_t at : slot.places) renamed[at] = {slot.name.size(), name};
            }
            std::string body;
            size_t done = 0;
            for (const auto& [at, change] : renamed) {
                body.append(text, done, at - done);
                body += change.second;
                done = at + change.first;
            }
            body.append(text, done);
            const std::string name = "_shared" + std::to_string(count++);
            functions += "  VSIM_NOINLINE void " + name + "(" + parameters + ") {\n" + before + body + after + "  }\n";
            for (size_t j : list) {
                std::string call = "    " + name + "(";
                for (size_t k : passed) call += (k == passed.front() ? "" : ", ") + items[j].slots[k].name;
                bodies[j] = call + ");\n";
            }
        }
        return functions;
    }

    // ---- One copy of runs of statements that repeat ----
    // Items are small, so what a repeated instance does is often spread over many of them. Here the same is done for
    // neighboring statements, whatever items they come from. The function gets a table with the places of the members
    // and the constants that differ, and references to local variables.

    struct RunPiece {
        uint32_t at = 0, length = 0;
        const Sig* sig = nullptr;
        const Arr* arr = nullptr;
        bool local = false; // A variable of the function around it
        bool index = false; // A constant of type int64_t. Others are uint64_t
    };
    struct RunStatement {
        uint32_t text = 0;
        size_t begin = 0, end = 0;
        int64_t shape = -1; // Equal for statements that can share their code. Negative ones differ from all others
        std::vector<RunPiece> pieces;
    };

    // The end of the statement that starts at a place: the first end of a line outside all braces.
    static size_t statement_end(std::string_view code, size_t at) {
        int depth = 0;
        for (; at < code.size(); ++at) {
            depth += code[at] == '{' ? 1 : code[at] == '}' ? -1 : 0;
            if (code[at] == '\n' && depth <= 0) return at + 1;
        }
        return code.size();
    }

    // Lists what differs between copies of a statement and returns the rest, or nothing if it has to stay where it is.
    std::optional<std::string> run_shape(std::string_view code, const Shareable& all, const std::unordered_set<std::string_view>& around, std::vector<RunPiece>& pieces) const {
        const size_t last = code.find_last_not_of(" \n");
        if (last == std::string_view::npos || (code[last] != ';' && code[last] != '}') || code.find_first_of("\"'#") != std::string_view::npos ||
            code.find("static ") != std::string_view::npos || code.find("constexpr") != std::string_view::npos) return std::nullopt;
        std::string key;
        std::unordered_map<std::string_view, size_t> own; // Variables that the statement declares
        int depth = 0;
        for (size_t i = 0; i < code.size();) {
            const char c = code[i];
            if (!ident_char(c)) {
                depth += c == '{' ? 1 : c == '}' ? -1 : 0;
                key += c;
                ++i;
                continue;
            }
            size_t end = i + 1;
            while (end < code.size() && ident_char(code[end])) ++end;
            std::string_view name = code.substr(i, end - i);
            RunPiece piece{static_cast<uint32_t>(i), 0, nullptr, nullptr, false, false};
            if (!ident_start(c)) {
                constexpr std::string_view index = "int64_t{";
                piece.index = i >= index.size() && code.substr(i - index.size(), index.size()) == index && end < code.size() && code[end] == '}';
                uint64_t value = 0;
                const bool hex = name.starts_with("0x") && name.ends_with("ULL");
                const std::string_view digits = hex ? name.substr(2, name.size() - 5) : name;
                const auto read = std::from_chars(digits.data(), digits.data() + digits.size(), value, hex ? 16 : 10);
                if ((hex || piece.index) && read.ec == std::errc{} && read.ptr == digits.data() + digits.size() && value <= 0x7fffffff && !key.ends_with("case ")) {
                    key += piece.index ? "#i" : "#";
                    piece.length = static_cast<uint32_t>(end - i);
                    pieces.push_back(piece);
                } else key += name;
                i = end;
                continue;
            }
            if (name == "return" || name == "goto") return std::nullopt;
            if (end + 1 < code.size() && code[end] == '.' && ident_start(code[end + 1])) {
                size_t stop = end + 1;
                while (stop < code.size() && ident_char(code[stop])) ++stop;
                if (all.sigs.contains(code.substr(i, stop - i))) name = code.substr(i, (end = stop) - i);
            }
            if (const auto known = own.find(name); known != own.end()) {
                key += "%" + std::to_string(known->second) + "%";
            } else if (all.locals.contains(name) || (name.front() == '_' && name.find_first_of("0123456789") != std::string_view::npos)) {
                // The first use has to be the declaration. A call of share_items() names its function first.
                size_t before = i;
                while (before && code[before - 1] == ' ') --before;
                const char previous = before ? code[before - 1] : '\0';
                size_t word = before;
                while (word && ident_char(code[word - 1])) --word;
                const std::string_view type = code.substr(word, before - word);
                if (name.starts_with("_shared") && code.find_first_not_of(' ') == i) {
                    key += name;
                    i = end;
                    continue;
                }
                if (before == i || !(previous == '>' || type == "auto" || type.ends_with("_t") || type == "bool")) return std::nullopt;
                own.emplace(name, own.size());
                for (char ch : name) if (ch < '0' || ch > '9') key += ch;
                key += "%" + std::to_string(own.size() - 1) + "%";
            } else if (const auto s = all.sigs.find(name); s != all.sigs.end()) {
                const Sig& sig = *s->second;
                if (sig.vkind || sig.forced || sig.string_record || sig.mixed_record || sig.parr || sig.is_scalar_ref) return std::nullopt;
                piece.sig = &sig;
                piece.local = around.contains(name);
                piece.length = static_cast<uint32_t>(end - i);
                pieces.push_back(piece);
                key += (piece.local ? "$l" : name.find('.') != std::string_view::npos ? "$r" : "$") + stype(sig.w) + "$";
            } else if (const auto a = all.arrs.find(name); a != all.arrs.end()) {
                const Arr& arr = *a->second;
                if (arr.akind || arr.elem_is_str || arr.elem_is_real || arr.elem_is_event) return std::nullopt;
                piece.arr = &arr;
                piece.length = static_cast<uint32_t>(end - i);
                pieces.push_back(piece);
                key += "$a" + std::to_string(arr.ew) + "x" + std::to_string(arr.depth) + "$";
            } else key += name;
            i = end;
        }
        if (!code.substr(code.find_first_not_of(' ')).starts_with("_shared") && !only_computes(std::string(code))) return std::nullopt;
        return key;
    }

    // The ends of the statements from a place on. Variables declared between statements keep these together up to the last use.
    static std::vector<size_t> statement_ends(std::string_view text, size_t at) {
        std::vector<size_t> ends;
        std::unordered_map<std::string_view, size_t> open; // Such variables, by the statement that declares them
        std::vector<size_t> until;                         // The last statement that goes with each one
        while (at < text.size()) {
            const size_t end = statement_end(text, at), n = ends.size();
            const std::string_view code = text.substr(at, end - at);
            until.push_back(n);
            const size_t stop = code.find_first_of("={;(");
            const size_t last = stop == std::string_view::npos || !stop ? stop : code.find_last_not_of(' ', stop - 1);
            if (last != std::string_view::npos && ident_char(code[last]) && code[stop] != '(') {
                size_t first = last;
                while (first && ident_char(code[first - 1])) --first;
                const size_t begin = code.find_first_not_of(' ');
                if (begin < first && code[first - 1] == ' ' && ident_start(code[begin])) open[code.substr(first, last + 1 - first)] = n;
            }
            if (!open.empty())
                each_name(code, [&](std::string_view name, size_t) { if (const auto o = open.find(name); o != open.end()) until[o->second] = n; });
            ends.push_back(end);
            at = end;
        }
        std::vector<size_t> joined;
        for (size_t n = 0; n < ends.size(); ++n) {
            size_t last = until[n];
            for (; n < last; ++n) last = std::max(last, until[n + 1]);
            joined.push_back(ends[last]);
        }
        return joined;
    }

    // Moves runs of statements that repeat in these texts into functions, which it returns.
    std::string share_runs(const std::vector<std::string*>& texts) {
        // In characters. Shorter functions cost more in passing the places than they save.
        const size_t too_much = opts_.share_code, smallest = std::min<size_t>(5 * 1024, too_much);
        size_t total = 0;
        for (const auto* t : texts) total += t->size();
        if (total < too_much) return {};
        Shareable all;
        for (const auto& s : sigs_) {
            if (s->local) all.locals.insert(s->cpp);
            else if (!s->copy_of) all.sigs.emplace(s->cpp, s.get());
        }
        for (const auto& a : arrs_)
            if (!a->copy_of) all.arrs.emplace(a->cpp, a.get());
        std::vector<RunStatement> st;
        std::vector<std::unordered_map<std::string_view, size_t>> uses(texts.size()); // Of the local wires of each text
        {
            std::unordered_map<std::string, int64_t> shapes;
            for (size_t t = 0; t < texts.size(); ++t) {
                const std::string_view text = *texts[t];
                std::unordered_set<std::string_view> around;
                size_t at = 0;
                // keep_wires_local() declares its wires first.
                while (at < text.size()) {
                    const size_t end = statement_end(text, at);
                    size_t first = std::min(text.find_first_not_of(' ', at), end), stop = first;
                    while (stop < end && text[stop] != ' ') ++stop;
                    const std::string_view type = text.substr(first, stop - first);
                    first = stop < end ? stop + 1 : end;
                    for (stop = first; stop < end && ident_char(text[stop]);) ++stop;
                    const std::string_view name = text.substr(first, stop - first);
                    if (!type.ends_with("_t") || !all.sigs.contains(name) || text.substr(stop, end - stop) != " = 0;\n") break;
                    around.insert(name);
                    at = end;
                }
                st.push_back({static_cast<uint32_t>(t), at, at, -1, {}});
                for (const size_t end : statement_ends(text, at)) {
                    RunStatement s{static_cast<uint32_t>(t), at, end, -1, {}};
                    if (auto key = run_shape(text.substr(at, s.end - at), all, around, s.pieces)) s.shape = shapes.emplace(std::move(*key), static_cast<int64_t>(shapes.size())).first->second;
                    else s.pieces.clear();
                    at = s.end;
                    st.push_back(std::move(s));
                }
                if (!around.empty())
                    each_name(text, [&](std::string_view name, size_t) { if (around.contains(name)) ++uses[t][name]; });
            }
        }
        const size_t n = st.size();
        std::vector<size_t> sums(n + 1, 0);
        for (size_t p = 0; p < n; ++p) sums[p + 1] = sums[p] + st[p].end - st[p].begin;
        const auto length = [&](size_t p, size_t k) { return sums[p + k] - sums[p]; };
        std::vector<bool> used(n, false);
        const auto same = [&](size_t a, size_t b, size_t k) {
            for (size_t i = 0; i < k; ++i) if (st[a + i].shape != st[b + i].shape) return false;
            return true;
        };
        struct Run { std::vector<size_t> starts; size_t count; };
        std::vector<Run> runs;
        // Places where the same statements start, without those that overlap an earlier one.
        const auto apart = [&](const std::vector<size_t>& places, size_t like, size_t k) {
            std::vector<size_t> found;
            size_t next = 0;
            for (size_t p : places) {
                if (p < next || p + k > n || !same(like, p, k)) continue;
                bool free = true;
                for (size_t i = 0; i < k && free; ++i) free = !used[p + i] && st[p + i].shape >= 0;
                if (!free) continue;
                found.push_back(p);
                next = p + k;
            }
            return found;
        };
        std::unordered_map<int64_t, std::vector<size_t>> by_shape;
        for (size_t p = 0; p < n; ++p) if (st[p].shape >= 0) by_shape[st[p].shape].push_back(p);
        for (size_t k = 64; k; k /= 2) {
            std::unordered_map<uint64_t, std::vector<size_t>> groups;
            constexpr uint64_t factor = 0x9e3779b97f4a7c15ULL;
            uint64_t hash = 0, leaving = 1;
            for (size_t i = 0; i < k; ++i) leaving *= factor;
            size_t whole = 0; // How many statements up to here can be shared
            for (size_t p = 0; p < n; ++p) {
                if (used[p] || st[p].shape < 0) { whole = 0; hash = 0; continue; }
                hash = hash * factor + static_cast<uint64_t>(st[p].shape) + 1;
                if (whole >= k) hash -= leaving * (static_cast<uint64_t>(st[p - k].shape) + 1);
                if (++whole >= k) groups[hash].push_back(p + 1 - k);
            }
            std::vector<std::pair<size_t, const std::vector<size_t>*>> order;
            for (const auto& [_, places] : groups)
                if (places.size() > 1) order.emplace_back(length(places[0], k) * places.size(), &places);
            std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : (*a.second)[0] < (*b.second)[0]; });
            for (const auto& [_, places] : order) {
                std::vector<size_t> starts = apart(*places, (*places)[0], k);
                if (starts.size() < 2) continue;
                size_t count = k;
                const auto grows = [&] {
                    for (size_t i = 0; i < starts.size(); ++i) {
                        const size_t p = starts[i] + count;
                        if (p >= n || used[p] || st[p].shape < 0 || st[p].shape != st[starts[0] + count].shape || (i + 1 < starts.size() && p >= starts[i + 1])) return false;
                    }
                    return true;
                };
                while (grows()) ++count;
                // Several turns of the same statements are more copies of one turn.
                std::vector<size_t> border(count, 0);
                for (size_t i = 1, b = 0; i < count; ++i) {
                    while (b && st[starts[0] + i].shape != st[starts[0] + b].shape) b = border[b - 1];
                    if (st[starts[0] + i].shape == st[starts[0] + b].shape) ++b;
                    border[i] = b;
                }
                const size_t period = count - border[count - 1];
                size_t turns = period;
                while (turns < count && length(starts[0], turns) < smallest) turns += period;
                if (turns * 2 <= count) {
                    count = turns;
                    starts = apart(by_shape[st[starts[0]].shape], starts[0], count);
                }
                const size_t size = length(starts[0], count);
                if (size < smallest || size * starts.size() < too_much) continue;
                for (size_t p : starts) std::fill_n(used.begin() + static_cast<std::ptrdiff_t>(p), count, true);
                runs.push_back({std::move(starts), count});
            }
        }
        if (runs.empty()) return {};
        const auto count_wires = [&](std::string_view text, bool added) {
            if (local_wires_.empty()) return;
            each_name(text, [&](std::string_view name, size_t) {
                const auto s = all.sigs.find(name);
                if (s == all.sigs.end()) return;
                if (const auto wire = local_wires_.find(s->second->id); wire != local_wires_.end()) wire->second.mentions += added ? size_t{1} : ~size_t{0};
            });
        };
        std::string functions;
        std::map<size_t, std::pair<size_t, std::string>> calls; // By first statement: how many, and what replaces them
        for (const Run& run : runs) {
            const size_t copies = run.starts.size();
            const auto name_at = [&](size_t copy, size_t statement, size_t piece) {
                const RunStatement& s = st[run.starts[copy] + statement];
                const RunPiece& p = s.pieces[piece];
                return std::string_view(*texts[s.text]).substr(s.begin + p.at, p.length);
            };
            struct Column { std::vector<std::string_view> names; const RunPiece* piece; size_t uses = 0; bool internal = false; };
            std::vector<Column> columns;
            std::map<std::vector<std::string_view>, size_t> known;
            std::vector<std::vector<size_t>> column_of(run.count);
            for (size_t i = 0; i < run.count; ++i)
                for (size_t k = 0; k < st[run.starts[0] + i].pieces.size(); ++k) {
                    const RunPiece& piece = st[run.starts[0] + i].pieces[k];
                    std::vector<std::string_view> names;
                    for (size_t c = 0; c < copies; ++c) names.push_back(name_at(c, i, k));
                    // A constant is not the same as an index with the same digits.
                    if (piece.index) names.push_back("index");
                    const auto [at, fresh] = known.emplace(names, columns.size());
                    if (fresh) columns.push_back({std::move(names), &piece});
                    ++columns[at->second].uses;
                    column_of[i].push_back(at->second);
                }
            const std::string name = "_sharedrun" + std::to_string(shared_runs_++);
            std::string parameters, before;
            std::vector<size_t> table, passed;
            for (size_t c = 0; c < columns.size(); ++c) {
                Column& column = columns[c];
                const RunPiece& piece = *column.piece;
                const std::string p = "p" + std::to_string(c);
                if (piece.local) {
                    // Used by these statements only, it can be a variable of the function.
                    column.internal = true;
                    for (size_t copy = 0; copy < copies; ++copy) column.internal &= uses[st[run.starts[copy]].text].at(column.names[copy]) == column.uses + 1;
                    if (column.internal) before += "    " + stype(piece.sig->w) + " " + p + " = 0;\n";
                    else {
                        passed.push_back(c);
                        parameters += ", " + stype(piece.sig->w) + "& " + p;
                    }
                    continue;
                }
                if (std::all_of(column.names.begin(), column.names.begin() + static_cast<std::ptrdiff_t>(copies), [&](auto other) { return other == column.names[0]; })) {
                    column.piece = nullptr;
                    continue;
                }
                const std::string place = "_at[" + std::to_string(table.size()) + "]";
                table.push_back(c);
                if (!piece.sig && !piece.arr) before += std::string("    const ") + (piece.index ? "int64_t " : "uint64_t ") + p + " = " + place + ";\n";
                else before += "    auto& " + p + " = *reinterpret_cast<decltype(" + std::string(column.names[0]) + ")*>(reinterpret_cast<char*>(this) + " + place + ");\n";
            }
            std::string body;
            for (size_t i = 0; i < run.count; ++i) {
                const RunStatement& s = st[run.starts[0] + i];
                const std::string_view text = std::string_view(*texts[s.text]).substr(s.begin, s.end - s.begin);
                size_t done = 0;
                for (size_t k = 0; k < s.pieces.size(); ++k) {
                    if (!columns[column_of[i][k]].piece) continue;
                    body += text.substr(done, s.pieces[k].at - done);
                    body += "p" + std::to_string(column_of[i][k]);
                    done = s.pieces[k].at + s.pieces[k].length;
                }
                body += text.substr(done);
            }
            functions += "  VSIM_NOINLINE void " + name + "(const uint32_t* const _at" + parameters + ") {\n" + before + body + "  }\n";
            for (size_t copy = 0; copy < copies; ++copy) {
                std::string call = "    { static constexpr uint32_t _at[] = {";
                for (size_t c : table) {
                    const std::string own(columns[c].names[copy]);
                    call += columns[c].piece->sig || columns[c].piece->arr ? "VSIM_PLACE(" + own + ", " + std::string(columns[c].names[0]) + "), " : own + ", ";
                }
                call += table.empty() ? "0}; " : "}; ";
                call += name + "(_at";
                for (size_t c : passed) call += ", " + std::string(columns[c].names[copy]);
                calls[run.starts[copy]] = {run.count, call + "); }\n"};
            }
        }
        std::vector<std::string> results(texts.size());
        size_t p = 0;
        for (size_t t = 0; t < texts.size(); ++t) {
            count_wires(*texts[t], false);
            results[t] = texts[t]->substr(0, st[p].begin); // The declarations
            while (p < n && st[p].text == t) {
                if (const auto call = calls.find(p); call != calls.end()) {
                    results[t] += call->second.second;
                    p += call->second.first;
                } else {
                    results[t].append(*texts[t], st[p].begin, st[p].end - st[p].begin);
                    ++p;
                }
            }
            count_wires(results[t], true);
        }
        count_wires(functions, true);
        for (size_t t = 0; t < texts.size(); ++t) *texts[t] = std::move(results[t]);
        return functions;
    }
    size_t shared_runs_ = 0;
