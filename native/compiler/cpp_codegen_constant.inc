// Finds what can never change before the model runs. Part of class Gen.
// A tied input, a parameter or an enable that never rises makes the logic behind it constant, also in other modules, and
// a clock that such an enable gates never ticks. find_constants() starts from the assumption that every signal keeps its
// first value, and follows the generated statements until nothing contradicts that any more. Reads of a signal
// that is still constant then become numbers, and drop_unread() removes the logic that nothing reads.

    // What is known about a C++ integer: its bits, extended to 64 as C++ would, and its type.
    struct Known {
        uint64_t mask = 0, bits = 0; // Known bits and their values
        int width = 64;              // Of the C++ type; 1 is bool
        bool sgn = false;
        bool typed = false;          // The type is certain. If not, only bits known as 0 count.
        bool waits = false;          // Depends on a signal without any value so far
        bool whole() const { return mask == ~uint64_t{0}; }
        std::optional<bool> truth() const {
            if (mask & bits) return true;
            if (whole()) return false;
            return std::nullopt;
        }
    };

    static Known known_cast(Known a, int width, bool sgn) {
        Known r;
        r.width = width;
        r.sgn = sgn;
        r.typed = true;
        r.waits = a.waits;
        if (width == 1) {
            const auto t = a.truth();
            r.mask = t ? ~uint64_t{0} : ~uint64_t{1};
            r.bits = t && *t;
            return r;
        }
        const uint64_t low = width == 64 ? ~uint64_t{0} : (uint64_t{1} << width) - 1;
        r.mask = a.mask & low;
        r.bits = a.bits & low;
        if (!sgn || !(low + 1)) r.mask |= ~low;
        else if (a.mask >> (width - 1) & 1) {
            r.mask |= ~low;
            if (a.bits >> (width - 1) & 1) r.bits |= ~low;
        }
        return r;
    }
    static Known known_value(uint64_t v, int width, bool sgn) { return known_cast(Known{~uint64_t{0}, v, 64, false, true, false}, width, sgn); }
    static Known known_meet(const Known& a, const Known& b) {
        Known r = a;
        r.mask = a.mask & b.mask & ~(a.bits ^ b.bits);
        r.bits = a.bits & r.mask;
        r.typed = a.typed && b.typed && a.width == b.width && a.sgn == b.sgn;
        r.waits = a.waits || b.waits;
        if (!r.typed) { r.mask &= ~r.bits; r.bits = 0; }
        return r;
    }

    struct Constants {
        std::unordered_map<std::string_view, int> names;   // Signals by name
        std::unordered_map<std::string_view, int> shadows; // and by the name of their scheduled value
        std::unordered_map<int, int> widths;               // Of the signals that may turn out constant
        std::unordered_map<int, Known> now;                // Their values so far. Those without an entry wait for their writer.
        std::unordered_set<int> once;                      // Logic writes them in one place: their first value is not zero but that one
    };

    // Runs the statements of an item on what is known. Text that it doesn't understand makes it fail.
    struct Follow {
        const Constants& all;
        std::string_view text;
        size_t at = 0;
        bool failed = false, waits = false;
        int depth = 0;
        std::unordered_map<std::string_view, Known> locals;
        std::map<int, Known> stored;                                 // Signals that the item writes at once, as they are now
        std::unordered_set<int> targets;                             // Signals that some statement of it assigns
        std::vector<std::pair<int, Known>> out;                      // Every value that it schedules
        std::vector<std::pair<int, Known>> passed;                   // Values that a process stores at once on its way

        void skip() {
            while (at < text.size() && (text[at] == ' ' || text[at] == '\n')) ++at;
        }
        bool eat(std::string_view s) {
            skip();
            if (text.substr(at, s.size()) != s) return false;
            at += s.size();
            return true;
        }
        std::string_view word() {
            skip();
            if (at >= text.size() || !ident_start(text[at])) return {};
            const size_t from = at;
            while (at < text.size() && ident_char(text[at])) ++at;
            return text.substr(from, at - from);
        }
        Known fail() { failed = true; return {}; }
        static bool type(std::string_view t, int& width, bool& sgn) {
            static const std::unordered_map<std::string_view, std::pair<int, bool>> types{
                {"bool", {1, false}}, {"uint8_t", {8, false}}, {"uint16_t", {16, false}}, {"uint32_t", {32, false}}, {"uint64_t", {64, false}},
                {"int8_t", {8, true}}, {"int16_t", {16, true}}, {"int32_t", {32, true}}, {"int64_t", {64, true}}, {"int", {32, true}}, {"unsigned", {32, false}}};
            const auto f = types.find(t);
            if (f == types.end()) return false;
            width = f->second.first;
            sgn = f->second.second;
            return true;
        }
        Known signal(int id) {
            const auto w = all.widths.find(id);
            if (w == all.widths.end()) return {};
            if (const auto s = stored.find(id); s != stored.end()) return s->second;
            if (const auto n = all.now.find(id); n != all.now.end()) return n->second;
            Known r = known_cast({}, storage(w->second), false);
            r.waits = true;
            return r;
        }
        static int storage(int w) { return w <= 8 ? 8 : w <= 16 ? 16 : w <= 32 ? 32 : 64; }

        // The arguments of a call or an index: only looked through.
        bool arguments(char close) {
            if (eat(std::string_view(&close, 1))) return true;
            do {
                expression();
                if (failed) return false;
            } while (eat(","));
            return eat(std::string_view(&close, 1));
        }
        Known primary() {
            skip();
            if (at >= text.size()) return fail();
            Known r;
            if (text[at] == '(') {
                ++at;
                r = expression();
                if (failed || !eat(")")) return fail();
            } else if (std::isdigit(static_cast<unsigned char>(text[at]))) {
                const size_t from = at;
                while (at < text.size() && ident_char(text[at])) ++at;
                if (at < text.size() && text[at] == '.') return fail();
                std::string digits(text.substr(from, at - from));
                bool u = false;
                int longs = 0;
                while (!digits.empty() && (std::strchr("uUlL", digits.back()))) {
                    if (digits.back() == 'u' || digits.back() == 'U') u = true;
                    else ++longs;
                    digits.pop_back();
                }
                char* end = nullptr;
                const uint64_t v = std::strtoull(digits.c_str(), &end, 0);
                if (!end || *end) return fail();
                const bool large = longs || v > (u ? 0xffffffffULL : 0x7fffffffULL);
                r = known_value(v, large ? 64 : 32, !u);
            } else {
                const std::string_view name = word();
                if (name.empty()) return fail();
                if (name == "static_cast") {
                    if (!eat("<")) return fail();
                    const size_t from = at;
                    int level = 1;
                    while (at < text.size() && level) {
                        level += text[at] == '<' ? 1 : text[at] == '>' ? -1 : 0;
                        ++at;
                    }
                    int width = 0;
                    bool sgn = false;
                    const bool plain = !level && type(text.substr(from, at - 1 - from), width, sgn);
                    if (!eat("(")) return fail();
                    r = expression();
                    if (failed || !eat(")")) return fail();
                    if (plain) r = known_cast(r, width, sgn);
                    else r = Known{0, 0, 64, false, false, r.waits};
                } else if (name == "true" || name == "false") {
                    r = known_value(name == "true", 1, false);
                } else if (const auto l = locals.find(name); l != locals.end()) {
                    r = l->second;
                } else if (const auto s = all.names.find(name); s != all.names.end()) {
                    r = signal(s->second);
                } else if (all.shadows.contains(name)) {
                    return fail(); // Reads what it scheduled
                } else if (name == "new" || name == "delete" || name == "return" || name == "throw") {
                    return fail();
                } else {
                    // Another name, such as a function of the runtime: std::x, x<4>
                    while (at < text.size() && text.substr(at, 2) == "::") {
                        at += 2;
                        if (word().empty()) return fail();
                    }
                    if (at < text.size() && text[at] == '<') {
                        size_t end = at + 1;
                        while (end < text.size() && (ident_char(text[end]) || text[end] == ',' || text[end] == ' ')) ++end;
                        if (end + 1 < text.size() && text[end] == '>' && (text[end + 1] == '(' || text[end + 1] == ':')) at = end + 1;
                        while (at < text.size() && text.substr(at, 2) == "::") {
                            at += 2;
                            if (word().empty()) return fail();
                        }
                    }
                    if (at < text.size() && text[at] == '(') {
                        ++at;
                        if (!arguments(')')) return fail();
                    }
                }
            }
            for (;;) {
                if (at < text.size() && text[at] == '[') {
                    ++at;
                    if (!arguments(']')) return fail();
                    r = Known{};
                } else if (at + 1 < text.size() && text[at] == '.' && ident_start(text[at + 1])) {
                    ++at;
                    word();
                    if (at < text.size() && text[at] == '<') return fail();
                    if (at < text.size() && text[at] == '(') {
                        ++at;
                        if (!arguments(')')) return fail();
                    }
                    r = Known{};
                } else return r;
            }
        }
        static Known promoted(Known a) { return a.typed && a.width < 32 ? Known{a.mask, a.bits, 32, true, true, a.waits} : a; }
        Known unary() {
            if (++depth > 2000) return fail();
            struct Up { int& d; ~Up() { --d; } } up{depth};
            skip();
            if (at >= text.size()) return fail();
            const char c = text[at];
            if (c == '~' || c == '-' || c == '!' || c == '+') {
                if (at + 1 < text.size() && text[at + 1] == c && c != '~' && c != '!') return fail();
                ++at;
                Known a = unary();
                if (failed) return a;
                if (c == '!') {
                    const auto t = a.truth();
                    Known r = known_value(t && !*t, 1, false);
                    if (!t) r.mask &= ~uint64_t{1};
                    r.waits = a.waits;
                    return r;
                }
                a = promoted(a);
                if (!a.typed) return Known{0, 0, 64, false, false, a.waits};
                if (c == '+') return a;
                if (c == '-' && !a.whole()) return known_cast(Known{0, 0, 64, false, false, a.waits}, a.width, a.sgn);
                const bool waits_now = a.waits;
                a.bits = c == '~' ? ~a.bits & a.mask : uint64_t{0} - a.bits;
                a = known_cast(a, a.width, a.sgn);
                a.waits = waits_now;
                return a;
            }
            if (c == '*' || c == '&' || c == '{' || c == '"' || c == '\'') return fail();
            return primary();
        }
        static int level_of(std::string_view op) {
            if (op.empty() || op.size() > 2) return 0;
            const bool one = op.size() == 1, twice = !one && op[1] == op[0], equal = !one && op[1] == '=';
            switch (op[0]) {
                case '*': case '/': case '%': return one ? 10 : 0;
                case '+': case '-': return one ? 9 : 0;
                case '<': case '>': return twice ? 8 : one || equal ? 7 : 0;
                case '=': case '!': return equal ? 6 : 0;
                case '&': return one ? 5 : twice ? 2 : 0;
                case '^': return one ? 4 : 0;
                case '|': return one ? 3 : twice ? 1 : 0;
                default: return 0;
            }
        }
        std::string_view operation() {
            skip();
            for (size_t n : {size_t{2}, size_t{1}}) {
                const std::string_view op = text.substr(at, n);
                if (op.size() == n && level_of(op)) {
                    const size_t next = at + n;
                    if (next < text.size() && text[next] == '=' && op != "<" && op != ">") return {}; // a |= b
                    if ((op == "<<" || op == ">>") && next < text.size() && text[next] == '=') return {};
                    return op;
                }
            }
            return {};
        }
        static Known combine(std::string_view op, Known a, Known b) {
            const bool waits = a.waits || b.waits;
            const auto done = [&](Known r) { r.waits = waits; return r; };
            const auto flag = [&](std::optional<bool> t) {
                Known r = known_value(t && *t, 1, false);
                if (!t) r.mask &= ~uint64_t{1};
                return done(r);
            };
            if (op == "&&" || op == "||") {
                const bool stops = op == "||"; // The value that decides alone
                const auto x = a.truth(), y = b.truth();
                if ((x && *x == stops) || (y && *y == stops)) return flag(stops);
                return x && y ? flag(!stops) : flag(std::nullopt);
            }
            a = promoted(a);
            b = promoted(b);
            const bool shift = op == "<<" || op == ">>", compare = level_of(op) == 7 || level_of(op) == 6;
            if (!a.typed || !b.typed) {
                if (compare) return flag(std::nullopt);
                Known r{0, 0, 64, false, false, waits};
                if (op == "&") r.mask = (a.mask & ~a.bits) | (b.mask & ~b.bits);
                return r;
            }
            if (shift) {
                Known r{0, 0, 64, false, true, waits};
                if (a.whole() && !a.bits) r = a;
                else if (b.whole() && b.bits < static_cast<uint64_t>(a.width)) {
                    const int n = static_cast<int>(b.bits);
                    if (op == "<<") {
                        r.mask = a.mask << n | ((uint64_t{1} << n) - 1);
                        r.bits = a.bits << n;
                    } else if (a.sgn) {
                        r.mask = static_cast<uint64_t>(static_cast<int64_t>(a.mask) >> n);
                        r.bits = static_cast<uint64_t>(static_cast<int64_t>(a.bits) >> n);
                    } else {
                        r.mask = a.mask >> n | (n ? ~(~uint64_t{0} >> n) : 0);
                        r.bits = a.bits >> n;
                    }
                }
                return done(known_cast(r, a.width, a.sgn));
            }
            const int width = std::max(a.width, b.width);
            const bool sgn = !((!a.sgn && a.width == width) || (!b.sgn && b.width == width));
            a = known_cast(a, width, sgn);
            b = known_cast(b, width, sgn);
            const bool whole = a.whole() && b.whole();
            const uint64_t x = a.bits, y = b.bits;
            if (compare) {
                if (op == "==" || op == "!=") {
                    if (a.mask & b.mask & (x ^ y)) return flag(op == "!=");
                    return whole ? flag((x == y) == (op == "==")) : flag(std::nullopt);
                }
                if (!whole) return flag(std::nullopt);
                const bool less = sgn ? static_cast<int64_t>(x) < static_cast<int64_t>(y) : x < y;
                return flag(op == "<" ? less : op == ">=" ? !less : op == ">" ? !less && x != y : less || x == y);
            }
            Known r{0, 0, 64, false, true, waits};
            if (op == "&") {
                r.mask = (a.mask & b.mask) | (a.mask & ~x) | (b.mask & ~y);
                r.bits = x & y & a.mask & b.mask;
            } else if (op == "|") {
                r.mask = (a.mask & b.mask) | (a.mask & x) | (b.mask & y);
                r.bits = (x & a.mask) | (y & b.mask);
            } else if (op == "^") {
                r.mask = a.mask & b.mask;
                r.bits = (x ^ y) & r.mask;
            } else if (whole && (op == "+" || op == "-" || op == "*")) {
                r.mask = ~uint64_t{0};
                r.bits = op == "+" ? x + y : op == "-" ? x - y : x * y;
            }
            return done(known_cast(r, width, sgn));
        }
        Known binary(int level) {
            Known a = unary();
            for (;;) {
                if (failed) return a;
                const std::string_view op = operation();
                const int found = level_of(op);
                if (op.empty() || found < level) return a;
                at += op.size();
                a = combine(op, a, binary(found + 1));
            }
        }
        Known expression() {
            const Known test = binary(1);
            if (failed || !eat("?")) return test;
            Known yes = expression();
            if (failed || !eat(":")) return fail();
            Known no = expression();
            if (failed) return no;
            yes = promoted(yes);
            no = promoted(no);
            if (yes.typed && no.typed) {
                const int width = std::max(yes.width, no.width);
                const bool sgn = !((!yes.sgn && yes.width == width) || (!no.sgn && no.width == width));
                yes = known_cast(yes, width, sgn);
                no = known_cast(no, width, sgn);
            }
            const auto t = test.truth();
            Known r = t && yes.typed && no.typed ? *t ? yes : no : known_meet(yes, no);
            r.waits = test.waits || r.waits;
            return r;
        }

        void store(int id, Known value, bool scheduled, bool process) {
            const auto w = all.widths.find(id);
            if (w == all.widths.end()) return;
            targets.insert(id);
            value = known_cast(value, storage(w->second), false);
            waits |= value.waits;
            if (scheduled) out.emplace_back(id, value);
            else {
                stored[id] = value;
                if (process) passed.emplace_back(id, value);
            }
        }
        void block(bool process) {
            while (!failed && !eat("}")) {
                skip();
                if (at >= text.size()) { fail(); return; }
                statement(process);
            }
        }
        void statement(bool process) {
            if (++depth > 2000) { fail(); return; }
            struct Up { int& d; ~Up() { --d; } } up{depth};
            if (eat("{")) return block(process);
            if (eat(";")) return;
            const size_t start = at;
            std::string_view name = word();
            if (name == "_coro_nba_pending" && eat("= true;")) return; // Tells the scheduler that there is something to commit
            if (name == "if") {
                if (!eat("(")) { fail(); return; }
                const Known test = expression();
                if (failed || !eat(")")) { fail(); return; }
                if (test.waits) { waits = true; }
                const auto t = test.waits ? std::optional<bool>{} : test.truth();
                // Statements of a branch that never runs are read, but change nothing.
                const auto branch = [&](bool runs) {
                    auto kept = stored;
                    const size_t outs = out.size(), passes = passed.size();
                    const bool waited = waits;
                    statement(process);
                    if (!runs) {
                        out.resize(outs);
                        passed.resize(passes);
                        stored = std::move(kept);
                        waits = waited;
                    }
                };
                const auto before = stored;
                branch(!t || *t);
                if (failed) return;
                const auto after = stored;
                if (!t) stored = before;
                skip();
                const size_t here = at;
                if (word() == "else") branch(!t || !*t);
                else at = here;
                if (failed || t) return;
                for (const auto& [id, value] : after) {
                    const auto other = stored.find(id);
                    const Known second = other != stored.end() ? other->second : first_value(id);
                    stored[id] = known_meet(value, second);
                }
                for (auto& [id, value] : stored)
                    if (!after.contains(id)) value = known_meet(value, first_value(id));
                return;
            }
            if (name.empty()) { fail(); return; }
            const bool fixed = name == "const";
            if (fixed) name = word();
            int width = 0;
            bool sgn = false;
            if (type(name, width, sgn)) {
                const std::string_view local = word();
                if (local.empty() || !eat("=")) { fail(); return; }
                Known value = expression();
                if (failed || !eat(";")) { fail(); return; }
                value = known_cast(value, width, sgn);
                if (!fixed) value = known_cast(Known{0, 0, 64, false, false, value.waits}, width, sgn); // It may change later
                locals[local] = value;
                return;
            }
            const auto s = all.names.find(name);
            const auto n = all.shadows.find(name);
            if (fixed || (s == all.names.end() && n == all.shadows.end())) { at = start; fail(); return; }
            skip();
            if (at + 1 >= text.size() || text[at] != '=' || text[at + 1] == '=') { fail(); return; }
            ++at;
            const Known value = expression();
            if (failed || !eat(";")) { fail(); return; }
            if (s != all.names.end()) store(s->second, value, false, process);
            else store(n->second, value, true, process);
        }
        // Of a signal that a branch leaves as it was
        Known first_value(int id) const {
            const auto w = all.widths.find(id);
            if (w == all.widths.end()) return {};
            Known zero = known_value(0, storage(w->second), false);
            const auto n = all.now.find(id);
            return n == all.now.end() ? zero : known_meet(zero, n->second);
        }
        void run(bool process) {
            for (skip(); !failed && at < text.size(); skip()) statement(process);
        }
    };

    // Whether the text of an item shows everything that it writes and when it runs
    static bool says_all(const Item& it) {
        return (it.k == IK::Cont || it.k == IK::Bind || it.k == IK::Comb || it.k == IK::Seq) && !it.prim && it.net < 0 && !it.is_inout_bind &&
               !it.is_event_init && it.delayed_edge < 0 && it.wait_process < 0 && it.seq_hists.empty() && it.extra_drivers.empty() &&
               it.extra_prims.empty() && !it.holds_assertion && !(it.continuous && ref1(it.continuous, "Delay"));
    }

    std::unordered_map<int, uint64_t> constants_; // Signals that never change, and their values

    std::unordered_map<std::string_view, std::pair<int, uint64_t>> constant_names_; // The same by name

    // Puts numbers in the place of the signals that never change. The generator reads a small signal as
    // static_cast<type>(name). Other places, such as a reference, keep the name.
    bool put_constants(std::string& code) {
        if (constants_.empty()) return false;
        if (constant_names_.empty())
            for (const auto& s : sigs_)
                if (const auto c = constants_.find(s->id); c != constants_.end()) {
                    const size_t dot = s->cpp.rfind('.'); // Registers become R0.name
                    constant_names_.emplace(*names_kept_.insert(dot == std::string::npos ? s->cpp : s->cpp.substr(dot + 1)).first, *c);
                }
        std::string o;
        size_t done = 0;
        each_name(code, [&](std::string_view name, size_t p) {
            const size_t end = p + name.size();
            if (end >= code.size() || code[end] != ')') return;
            const auto c = constant_names_.find(name);
            if (c == constant_names_.end()) return;
            if (p >= 3 && std::string_view(code).substr(p - 3, 3) == "R0.") p -= 3;
            if (p < 2 || code[p - 1] != '(' || code[p - 2] != '>') return;
            const size_t type_at = code.rfind('<', p);
            static constexpr std::string_view cast = "static_cast";
            if (type_at == std::string::npos || type_at < cast.size() || std::string_view(code).substr(type_at - cast.size(), cast.size()) != cast) return;
            int width = 0;
            bool sgn = false;
            if (!Follow::type(std::string_view(code).substr(type_at + 1, p - 2 - type_at - 1), width, sgn)) return;
            o.append(code, done, p - done);
            o += lit(c->second.second);
            done = end;
        });
        if (done) code = o + code.substr(done);
        return done != 0;
    }
    std::set<std::string> names_kept_;

    // All code is generated twice, each time from the source.
    void use_constants() {
        if (constants_.empty()) return;
        for (const auto& it : items_) {
            if (!says_all(*it)) continue;
            put_constants(it->code);
            std::set<int> named;
            each_name(it->code, [&](std::string_view name, size_t) {
                if (const auto c = constant_names_.find(name); c != constant_names_.end()) named.insert(c->second.first);
            });
            std::erase_if(it->rw.reads, [&](int r) { return constants_.contains(r) && !named.contains(r); });
        }
        for (auto& code : parts_[0].edge_code) put_constants(code);
        for (auto& code : parts_[0].chg_code) put_constants(code);
    }

    void find_constants() {
        if (!may_drop() || opts_.x_initial_mode || opts_.x_assign_mode || opts_.x_initial_edge || startup_edges_ || has_seq_udp_ || parts_.size() != 1) return;
        const auto* assertions = previewed_assertions();
        if (!assertions) return;
        Constants all;
        for (const auto& s : sigs_) {
            all.names.emplace(s->cpp, s->id);
            if (!s->shadow.empty() && s->shadow != s->cpp) all.shadows.emplace(s->shadow, s->id);
        }
        // Items whose text says all that they write
        const auto plain = [&](const Item& it) { return says_all(it); };
        std::unordered_map<int, int> writers;
        std::unordered_set<int> open, seq_written; // `open`: anything may write them
        for (const auto& it : items_)
            for (int w : it->rw.writes) {
                ++writers[w];
                if (!plain(*it)) open.insert(w);
                if (it->k == IK::Seq) seq_written.insert(w);
            }
        for (const auto& f : fns_) open.insert(f->rwset.writes.begin(), f->rwset.writes.end());
        const auto open_named = [&](const std::string& code) {
            each_name(code, [&](std::string_view name, size_t) {
                if (const auto s = all.names.find(name); s != all.names.end()) open.insert(s->second);
                if (const auto s = all.shadows.find(name); s != all.shadows.end()) open.insert(s->second);
            });
        };
        for (const auto& [it, text] : coro_launch_items_) open_named(reached_code(text));
        open_named(reached_code(*assertions)); // Generated later, so they keep the names of what they read
        for (const auto& s : sigs_) {
            if (s->vkind != 0 || s->w > 64 || s->local || s->top_port || s->alias_of || s->is_scalar_ref || s->mixed_record || (s->init && !s->is_net) || s->forced ||
                (s->net_type != 0 && s->net_type != V::VpiWire && s->net_type != V::VpiTri) || open.contains(s->id) || host_writes(s.get())) continue;
            const auto w = writers.find(s->id);
            if (w == writers.end()) continue; // Without a driver
            all.widths[s->id] = static_cast<int>(s->w);
            if (w->second == 1 && !s->nba && !seq_written.contains(s->id)) all.once.insert(s->id);
            else all.now[s->id] = known_value(0, Follow::storage(static_cast<int>(s->w)), false);
        }
        std::vector<int> work;
        std::vector<char> queued(items_.size(), 0);
        std::unordered_map<int, std::vector<int>> readers;
        const auto queue = [&](int i) {
            if (!queued[static_cast<size_t>(i)]) work.push_back(i);
            queued[static_cast<size_t>(i)] = 1;
        };
        const PartInfo& P = parts_[0];
        const auto value_of = [&](const std::string& code) {
            Follow f{all, code};
            const Known r = f.expression();
            f.skip();
            return f.failed || f.at != code.size() ? Known{} : r;
        };
        for (size_t i = 0; i < items_.size(); ++i) {
            const Item& it = *items_[i];
            if (!plain(it)) continue;
            std::set<int> reads(it.rw.reads.begin(), it.rw.reads.end());
            reads.insert(it.rw.writes.begin(), it.rw.writes.end());
            for (const auto& [edge, rising] : it.edge_use) each_name(P.edge_code[static_cast<size_t>(edge)], [&](std::string_view name, size_t) {
                if (const auto s = all.names.find(name); s != all.names.end()) reads.insert(s->second);
            });
            for (int r : reads)
                if (all.widths.contains(r)) readers[r].push_back(static_cast<int>(i));
            if (std::any_of(it.rw.writes.begin(), it.rw.writes.end(), [&](int w) { return all.widths.contains(w); })) queue(static_cast<int>(i));
        }
        const auto lower = [&](int id, const Known& value) {
            const auto n = all.now.find(id);
            Known next = n == all.now.end() ? value : known_meet(n->second, value);
            next.waits = false;
            if (n != all.now.end() && n->second.mask == next.mask) return;
            all.now[id] = next;
            for (int r : readers[id]) queue(r);
        };
        // A process whose clocks all keep their level never runs. One that waits for changes runs once at the start.
        const auto stands_still = [&](const Item& it, bool& waits) {
            if (it.k != IK::Seq || it.edge_use.empty() || !it.chg_use.empty()) return false;
            bool still = true;
            for (const auto& [edge, rising] : it.edge_use) {
                const Known level = value_of(P.edge_code[static_cast<size_t>(edge)]);
                waits |= level.waits;
                still &= level.whole();
            }
            return still && !waits;
        };
        const auto settle = [&] {
            while (!work.empty()) {
                const int i = work.back();
                work.pop_back();
                queued[static_cast<size_t>(i)] = 0;
                const Item& it = *items_[static_cast<size_t>(i)];
                // Nothing to learn where every value is unknown already
                if (std::none_of(it.rw.writes.begin(), it.rw.writes.end(), [&](int w) {
                        const auto width = all.widths.find(w);
                        const auto n = all.now.find(w);
                        return width != all.widths.end() && (n == all.now.end() || n->second.mask != known_cast({}, Follow::storage(width->second), false).mask);
                    })) continue;
                // An input without a value wakes the item when it gets one.
                if (std::any_of(it.rw.reads.begin(), it.rw.reads.end(), [&](int r) { return all.widths.contains(r) && !all.now.contains(r) && !it.rw.writes.count(r); })) continue;
                bool waits = false;
                if (stands_still(it, waits) || waits) continue;
                Follow f{all, it.code};
                const bool process = it.k == IK::Seq;
                // What the item stores part by part starts from its earlier value.
                for (int w : it.rw.writes)
                    if (all.widths.contains(w) && !all.now.contains(w)) f.stored[w] = f.first_value(w);
                f.run(process);
                if (f.failed) {
                    for (int w : it.rw.writes)
                        if (const auto width = all.widths.find(w); width != all.widths.end()) lower(w, known_cast({}, Follow::storage(width->second), false));
                    continue;
                }
                for (int w : it.rw.writes) // A function that the text only calls may write it
                    if (const auto width = all.widths.find(w); width != all.widths.end() && !f.targets.contains(w))
                        lower(w, known_cast({}, Follow::storage(width->second), false));
                if (f.waits) continue; // Its inputs wake it again
                for (const auto& [id, value] : f.out) lower(id, value);
                for (const auto& [id, value] : f.passed) lower(id, value);
                if (!process)
                    for (const auto& [id, value] : f.stored) lower(id, value);
            }
        };
        settle();
        // What still waits is logic that feeds itself.
        for (const auto& [id, width] : all.widths)
            if (!all.now.contains(id)) lower(id, known_cast({}, Follow::storage(width), false));
        settle();

        for (const auto& [id, value] : all.now)
            if (value.whole()) constants_.emplace(id, value.bits);
        if (constants_.empty()) return;
        std::vector<char> still(items_.size(), 0);
        for (size_t i = 0; i < items_.size(); ++i) {
            bool waits = false;
            still[i] = plain(*items_[i]) && stands_still(*items_[i], waits) && !waits;
        }
        size_t kept = 0;
        for (size_t i = 0; i < items_.size(); ++i)
            if (!still[i]) {
                if (kept != i) items_[kept] = std::move(items_[i]);
                items_[kept]->idx_or_id = static_cast<int>(kept);
                ++kept;
            }
        items_.resize(kept);
        use_constants();
    }

    // Whether a value is made of literals only, so that it never changes.
    static bool names_nothing(const std::string& code) {
        bool names = false;
        each_name(code, [&](std::string_view name, size_t) {
            int width = 0;
            bool sgn = false;
            names |= name != "static_cast" && !Follow::type(name, width, sgn);
        });
        return !names;
    }

    // The clocks and changes that no process waits for any more need no test.
    void drop_unused_clocks() {
        if (has_seq_udp_ || parts_.size() != 1) return;
        PartInfo& P = parts_[0];
        // A process may wait for a constant beside something that changes, such as a reset that is tied off.
        if (!constants_.empty())
            for (const auto& it : items_) {
                if (!says_all(*it)) continue;
                const auto still_edge = [&](const auto& use) { return names_nothing(P.edge_code[static_cast<size_t>(use.first)]); };
                if (!it->chg_use.empty() || !std::all_of(it->edge_use.begin(), it->edge_use.end(), still_edge)) std::erase_if(it->edge_use, still_edge);
                // A process that waits for changes runs once at the start, so one of them stays.
                std::vector<int> live;
                for (int change : it->chg_use)
                    if (!names_nothing(P.chg_code[static_cast<size_t>(change)])) live.push_back(change);
                if (live.empty() && !it->chg_use.empty()) live.push_back(it->chg_use.front());
                it->chg_use = std::move(live);
            }
        std::vector<int> edges(P.edge_code.size(), -1), changes(P.chg_code.size(), -1);
        for (const auto& it : items_) {
            for (const auto& [edge, rising] : it->edge_use) edges[static_cast<size_t>(edge)] = 0;
            for (int change : it->chg_use) changes[static_cast<size_t>(change)] = 0;
        }
        const auto renumber = [](std::vector<int>& ids, auto&... lists) {
            size_t kept = 0;
            for (size_t i = 0; i < ids.size(); ++i)
                if (ids[i] >= 0) {
                    if (kept != i) ((lists[kept] = std::move(lists[i])), ...);
                    ids[i] = static_cast<int>(kept++);
                }
            (lists.resize(kept), ...);
        };
        renumber(edges, P.edge_code);
        renumber(changes, P.chg_code, P.chg_types);
        P.edge_ids.clear();
        P.chg_ids.clear();
        for (const auto& it : items_) {
            for (auto& [edge, rising] : it->edge_use) edge = edges[static_cast<size_t>(edge)];
            for (int& change : it->chg_use) change = changes[static_cast<size_t>(change)];
        }
    }
