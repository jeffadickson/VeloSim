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

    std::unordered_set<int> shared_wires_; // Variables of shared functions, by signal id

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
    std::string share_items(std::vector<std::string>& bodies, const std::vector<int>& firsts) {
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
                // Code elsewhere can still read such a signal, as the sampling of a clocking block does. Without a place in the
                // model misplaced_wires() finds that, and the model is generated again with the signal kept.
                for (const auto& slot : items[j].slots)
                    if (slot.internal) shared_wires_.insert(all.sigs.at(slot.name)->id);
            }
        }
        return functions;
    }
