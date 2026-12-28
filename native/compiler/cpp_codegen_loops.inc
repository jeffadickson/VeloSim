// Counted loops. A loop such as `for (int i = 0; i < 64; i++) line[i] <= line[i-1];` becomes a plain C++ loop
// over a local counter, without bounds checks that can't fail and with its sum in a local variable, because
// that is the form Clang turns into vector instructions. Any loop outside this form takes the general path.

    struct LoopIndex {
        std::string cpp;
        int64_t low = 0, high = 0; // Values the body sees. Neither is negative.
        int64_t step = 1;
    };
    std::unordered_map<const Sig*, LoopIndex> loop_indices_;
    uint64_t loop_turns_ = 1;       // Of all counted loops around the statement
    std::unordered_set<const Node*> loop_elements_; // Selections the innermost loop assigns on every turn
    struct LoopStore { Arr* arr; std::string first, last; };
    const Sig* innermost_ = nullptr;
    std::vector<LoopStore>* loop_stores_ = nullptr; // Whole-element stores the innermost loop makes on every turn

    // constant + sum of factor * index, with the interval its value stays in.
    struct Affine {
        int64_t constant = 0;
        std::map<const Sig*, int64_t> factors;
        int64_t low = 0, high = 0;
    };

    // The values that an index expression takes in the counted loops around it: one if it is constant, and
    // none if it depends on anything but the counters of loops or takes too many.
    std::vector<int64_t> index_values(const std::string& text) const {
        if (const auto one = constant_index(text)) return {*one};
        std::vector<const LoopIndex*> used;
        uint64_t turns = 1;
        for (const auto& [sig, loop] : loop_indices_)
            if (names(text, loop.cpp)) {
                used.push_back(&loop);
                turns *= static_cast<uint64_t>((loop.high - loop.low) / loop.step) + 1;
                if (turns > 1024) return {};
            }
        if (used.empty()) return {};
        std::set<int64_t> found;
        ConstantIndex::Values values;
        for (uint64_t turn = 0; turn < turns; ++turn) {
            uint64_t rest = turn;
            for (const LoopIndex* loop : used) {
                const uint64_t count = static_cast<uint64_t>((loop->high - loop->low) / loop->step) + 1;
                values[loop->cpp] = loop->low + static_cast<int64_t>(rest % count) * loop->step;
                rest /= count;
            }
            const auto v = ConstantIndex(text, &values).value();
            if (!v) return {};
            found.insert(*v);
        }
        return {found.begin(), found.end()};
    }

    // Notes W bits from bit FIRST on, at each value of a position that counts units of EACH bits. SIZE is the number
    // of units. False if the values aren't known.
    bool note_positions(Access& access, int id, const std::string& text, uint32_t w, int64_t size, int64_t each = 1, int64_t first = 0) const {
        const auto values = index_values(text);
        std::vector<std::pair<int64_t, int64_t>> ranges;
        for (int64_t lo : values) {
            const int64_t from = std::max<int64_t>(lo * each + first, 0), to = std::min(lo * each + first + w, size * each);
            if (from >= to) continue; // outside
            if (!ranges.empty() && from <= ranges.back().second) ranges.back().second = std::max(ranges.back().second, to);
            else ranges.emplace_back(from, to);
        }
        if (ranges.empty()) return false;
        for (const auto& [from, to] : ranges) access.insert_bits(id, from, to - from);
        if (values.size() > 1 || !constant_index(text)) access.note_counted(id);
        return true;
    }

    std::string affine_text(const Affine& a) const {
        std::string text;
        for (const auto& [index, factor] : a.factors) {
            if (!factor) continue;
            text += (text.empty() ? "" : " + ") + ("int64_t{" + loop_indices_.at(index).cpp + "}");
            if (factor != 1) text += " * " + std::to_string(factor);
        }
        if (text.empty()) return "int64_t{" + std::to_string(a.constant) + "}";
        if (a.constant) text += (a.constant < 0 ? " - " : " + ") + std::to_string(std::llabs(a.constant));
        return "(" + text + ")";
    }

    bool affine_range(Affine& a) const {
        constexpr int64_t limit = int64_t{1} << 31;
        a.low = a.high = a.constant;
        for (const auto& [index, factor] : a.factors) {
            const LoopIndex& i = loop_indices_.at(index);
            if (std::llabs(factor) >= limit) return false;
            a.low += factor * (factor < 0 ? i.high : i.low);
            a.high += factor * (factor < 0 ? i.low : i.high);
            if (a.low <= -limit || a.high >= limit) return false;
        }
        return a.low > -limit && a.high < limit;
    }

    // Exact only while no intermediate value wraps, so every step has to fit its own width. All leaves are
    // nonnegative: widening one gives the same value whether the expression is signed or not.
    std::optional<Affine> affine(Node* n, int depth = 0) {
        if (!n || depth > 32 || bound_indices_.contains(n)) return std::nullopt;
        Affine a;
        if (n->object_type() == OT::RefObj) {
            const Ref r = resolve_ref(n);
            if (r.sig) {
                const auto index = loop_indices_.find(r.sig);
                if (index == loop_indices_.end()) return std::nullopt;
                if (index->second.low == index->second.high) { // A single turn, or one that is written out
                    a.constant = a.low = a.high = index->second.low;
                    return a;
                }
                a.factors[r.sig] = 1;
                return affine_range(a) ? std::optional(a) : std::nullopt;
            }
            if (!r.param) return std::nullopt;
            n = r.param;
        }
        if (n->object_type() != OT::Operation) {
            const ConstVal value = parse_const(n);
            if (!value.ok || value.w > 64 || is_real_expr(n)) return std::nullopt;
            if (value.v() >= uint64_t{1} << 31 || (value.sgn && value.w && value.w < 64 && value.v() >> (value.w - 1))) return std::nullopt;
            a.constant = a.low = a.high = static_cast<int64_t>(value.v());
            return a;
        }
        const auto operands = lst(n, "Operands");
        const int64_t op = n->get_field_int("VpiOpType");
        if (op == V::VpiCastOp && operands.size() == 1 && !is_real_expr(n) && !is_real_expr(operands[0])) { // of a value that fits
            const auto value = affine(operands[0], depth + 1);
            const SW type = self(n);
            if (!value || value->low < 0 || !type.w || value->high >= int64_t{1} << (std::min(type.w, 32u) - (type.s ? 1 : 0))) return std::nullopt;
            return value;
        }
        if (operands.size() != 2 || (op != V::VpiAddOp && op != V::VpiSubOp && op != V::VpiMultOp)) return std::nullopt;
        const auto left = affine(operands[0], depth + 1), right = affine(operands[1], depth + 1);
        if (!left || !right) return std::nullopt;
        if (op == V::VpiMultOp) {
            const Affine &scaled = right->factors.empty() ? *left : *right, &scale = right->factors.empty() ? *right : *left;
            if (!scale.factors.empty() || std::llabs(scaled.constant * scale.constant) >= int64_t{1} << 31) return std::nullopt;
            a.constant = scaled.constant * scale.constant;
            for (const auto& [index, factor] : scaled.factors) a.factors[index] = factor * scale.constant;
        } else {
            const int64_t sign = op == V::VpiSubOp ? -1 : 1;
            a = *left;
            a.constant += sign * right->constant;
            for (const auto& [index, factor] : right->factors) a.factors[index] += sign * factor;
        }
        if (!affine_range(a)) return std::nullopt;
        const SW type = self(n);
        const uint32_t bits = std::min(type.w, 32u) - (type.s ? 1 : 0);
        if (a.high >= int64_t{1} << bits || a.low < (type.s ? -(int64_t{1} << bits) : 0)) return std::nullopt;
        return a;
    }

    // Offset of a fixed array's element when the selection can't leave the array.
    std::optional<Affine> certain_offset(const Arr* a, Node* index) {
        if (opts_.four_state || !a || a->akind != 0 || !index) return std::nullopt;
        struct Axis { Node* selector; int64_t low; uint64_t count; };
        std::vector<Axis> axes;
        if (checked_index(index)) {
            const auto args = lst(index, "Tf_call_args"); // Selector, low bound and length of each axis
            for (size_t i = 0; i + 2 < args.size(); i += 3) {
                const auto low = affine(args[i + 1]), count = affine(args[i + 2]);
                if (!low || !count || !low->factors.empty() || !count->factors.empty()) return std::nullopt;
                axes.push_back({args[i], low->constant, static_cast<uint64_t>(count->constant)});
            }
            if (axes.empty()) return std::nullopt;
        } else if (!a->fixed_axes.empty() && is_axis_list(index)) {
            const auto indices = lst(index, "Operands");
            if (indices.size() != a->fixed_axes.size()) return std::nullopt;
            for (size_t i = 0; i < indices.size(); ++i) axes.push_back({indices[i], a->fixed_axes[i].first, a->fixed_axes[i].second});
        } else {
            auto offset = affine(index);
            if (!offset || offset->low < a->lo || offset->high >= a->lo + a->depth) return std::nullopt;
            offset->constant -= a->lo;
            offset->low -= a->lo;
            offset->high -= a->lo;
            return offset;
        }
        if (a->lo != 0) return std::nullopt;
        Affine offset;
        for (const auto& [selector, low, count] : axes) {
            const auto axis = affine(selector);
            if (!axis || count >= uint64_t{1} << 31 || axis->low < low || axis->high >= low + static_cast<int64_t>(count)) return std::nullopt;
            offset.constant = offset.constant * static_cast<int64_t>(count) + axis->constant - low;
            for (auto& [index_of, factor] : offset.factors) factor *= static_cast<int64_t>(count);
            for (const auto& [index_of, factor] : axis->factors) offset.factors[index_of] += factor;
            if (!affine_range(offset)) return std::nullopt;
        }
        if (offset.low < 0 || offset.high >= a->depth) return std::nullopt;
        return offset;
    }

    // Drops the masks of a value of which only the low bits count: a sum, difference or product has the same
    // low bits whatever the operands hold above them. The masks would keep Clang from seeing a plain sum.
    static std::string low_bits(const std::string& text, uint64_t kept) {
        constexpr std::string_view cast = "static_cast<uint64_t>(";
        const auto closes = [&](size_t open) { // The bracket that ends the one at `open`
            int depth = 0;
            for (size_t p = open; p < text.size(); ++p) {
                if (text[p] == '"' || text[p] == '\'') return std::string::npos;
                if (text[p] == '(') ++depth;
                else if (text[p] == ')' && --depth == 0) return p;
            }
            return std::string::npos;
        };
        if (text.starts_with(cast) && closes(cast.size() - 1) == text.size() - 1)
            return std::string(cast) + low_bits(text.substr(cast.size(), text.size() - cast.size() - 1), kept) + ")";
        if (text.empty() || text[0] != '(' || closes(0) != text.size() - 1) return text;
        int depth = 0;
        for (size_t p = 1; p + 3 < text.size(); ++p) {
            if (std::string_view("([{").find(text[p]) != std::string_view::npos) ++depth;
            else if (std::string_view(")]}").find(text[p]) != std::string_view::npos) --depth;
            else if (depth == 0 && text[p] == ' ' && text[p + 2] == ' ') {
                const std::string left = text.substr(1, p - 1), right = text.substr(p + 3, text.size() - p - 4);
                if (right.find(" ? ") != std::string::npos || right.find(" : ") != std::string::npos) return text;
                const auto plain = [&](const std::string& operand) {
                    // One bracketed term or call, so no other operator can bind differently.
                    const size_t open = operand.find('(');
                    if (open == std::string::npos) return operand.find(' ') == std::string::npos;
                    int level = 0;
                    for (size_t q = open; q < operand.size(); ++q) {
                        level += operand[q] == '(' ? 1 : operand[q] == ')' ? -1 : 0;
                        if (level == 0) return q + 1 == operand.size() && operand.find(' ') >= open;
                    }
                    return false;
                };
                if (!plain(left) || !plain(right)) return text;
                if (text[p + 1] == '&' && right.starts_with("0x") && right.ends_with("ULL")) {
                    const uint64_t mask = std::strtoull(right.c_str(), nullptr, 16);
                    if ((mask & kept) != kept) return text;
                    const std::string inner = low_bits(left, kept);
                    return inner.starts_with(cast) ? inner : std::string(cast) + inner + ")";
                }
                if (text[p + 1] == '+' || text[p + 1] == '-' || text[p + 1] == '*')
                    return "(" + low_bits(left, kept) + " " + text[p + 1] + " " + low_bits(right, kept) + ")";
                return text;
            }
        }
        return text;
    }

    struct CountedLoop {
        Sig* index = nullptr;
        int64_t first = 0, last = 0, step = 0;
    };

    static Node* only_statement(Node* s) {
        for (int depth = 0; s && s->object_type() == OT::Begin && depth < 64; ++depth) {
            const auto statements = lst(s, "Stmts");
            if (statements.size() != 1 || !lst(s, "Variables").empty()) return nullptr;
            s = statements[0];
        }
        return s;
    }

    std::optional<CountedLoop> counted_loop(Node* s) {
        if (opts_.four_state || opts_.emit_trace || opts_.emit_vpi || opts_.root_access ||
            cov_active_ || cur_cls_ || !has_attr(s, "vfe.unnamed_block.1")) return std::nullopt;
        const auto starts = lst(s, "VpiForInitStmts"), steps = lst(s, "VpiForIncStmts");
        Node* test = ref1(s, "VpiCondition");
        if (starts.size() != 1 || steps.size() != 1 || !test || test->object_type() != OT::Operation) return std::nullopt;
        CountedLoop loop;
        const auto is_index = [&](Node* n) { return n && n->object_type() == OT::RefObj && resolve_ref(n).sig == loop.index; };
        const auto constant = [&](Node* n) -> std::optional<int64_t> {
            const auto value = affine(n);
            return value && value->factors.empty() ? std::optional(value->constant) : std::nullopt;
        };
        if (starts[0]->object_type() != OT::Assignment) return std::nullopt;
        Node* target = ref1(starts[0], "Lhs");
        if (!target || target->object_type() != OT::RefObj) return std::nullopt;
        loop.index = resolve_ref(target).sig;
        // Another loop or a task can share a static variable. This one belongs to the loop.
        const Sig* i = loop.index;
        if (!i || i->w != 32 || i->vkind != 0 || i->nba || i->forced || i->top_port || i->is_scalar_ref ||
            i->copy_of || i->alias_of || host_writes(i) || loop_indices_.contains(i)) return std::nullopt;
        const auto first = constant(ref1(starts[0], "Rhs"));
        const auto sides = lst(test, "Operands");
        if (!first || sides.size() != 2 || !is_index(sides[0])) return std::nullopt;
        const auto bound = constant(sides[1]);
        if (!bound) return std::nullopt;

        Node* step = steps[0];
        if (step->object_type() == OT::Operation) {
            const int64_t op = step->get_field_int("VpiOpType");
            const auto operands = lst(step, "Operands");
            if (operands.size() != 1 || !is_index(operands[0])) return std::nullopt;
            loop.step = op == V::VpiPostIncOp || op == V::VpiPreIncOp ? 1 : op == V::VpiPostDecOp || op == V::VpiPreDecOp ? -1 : 0;
        } else if (step->object_type() == OT::Assignment && is_index(ref1(step, "Lhs"))) {
            Node* value = ref1(step, "Rhs");
            if (!value || value->object_type() != OT::Operation) return std::nullopt;
            const int64_t op = value->get_field_int("VpiOpType");
            const auto operands = lst(value, "Operands");
            if (operands.size() != 2 || !is_index(operands[0]) || (op != V::VpiAddOp && op != V::VpiSubOp)) return std::nullopt;
            const auto by = constant(operands[1]);
            if (!by) return std::nullopt;
            loop.step = op == V::VpiAddOp ? *by : -*by;
        }
        if (!loop.step || (loop.step < 0 && (!i->sgn || !self(sides[1]).s))) return std::nullopt;

        int64_t end = *bound; // First value on the far side of the bound
        switch (test->get_field_int("VpiOpType")) {
            case V::VpiLtOp: if (loop.step < 0) return std::nullopt; break;
            case V::VpiLeOp: if (loop.step < 0) return std::nullopt; ++end; break;
            case V::VpiGtOp: if (loop.step > 0) return std::nullopt; break;
            case V::VpiGeOp: if (loop.step > 0) return std::nullopt; --end; break;
            default: return std::nullopt;
        }
        loop.first = *first;
        const int64_t span = loop.step > 0 ? end - loop.first : loop.first - end;
        if (span <= 0) return std::nullopt;
        loop.last = loop.first + (span - 1) / std::llabs(loop.step) * loop.step;
        const int64_t after = loop.last + loop.step;
        if (std::min(loop.first, loop.last) < 0 || std::max({loop.first, loop.last, after}) >= INT32_MAX) return std::nullopt;
        return plain_body(ref1(s, "VpiStmt"), loop.index) ? std::optional(loop) : std::nullopt;
    }

    // Whether a loop body runs to its end at once, without a statement that could keep or change the counter.
    bool plain_body(Node* body, const Sig* index) {
        const auto mentions = [&](Node* n, auto&& again, int depth = 0) -> bool {
            if (!n || depth > 32) return n != nullptr;
            if (n->object_type() == OT::RefObj) return resolve_ref(n).sig == index;
            if (n->object_type() == OT::Operation)
                for (Node* part : lst(n, "Operands")) if (again(part, again, depth + 1)) return true;
            return false;
        };
        std::unordered_set<const Node*> seen;
        const auto plain_value = [&](Node* n, auto&& again, int depth = 0) -> bool {
            if (!n || !seen.insert(n).second) return true;
            if (depth > 200) return false;
            switch (n->object_type()) {
                case OT::Constant: case OT::RefObj: case OT::Parameter: return true;
                case OT::Operation: {
                    const int64_t op = n->get_field_int("VpiOpType");
                    if (op == V::VpiPostIncOp || op == V::VpiPostDecOp || op == V::VpiPreIncOp || op == V::VpiPreDecOp || op == V::VpiAssignmentOp)
                        return false;
                    for (Node* part : lst(n, "Operands")) if (!again(part, again, depth + 1)) return false;
                    return true;
                }
                case OT::BitSelect: case OT::PartSelect: case OT::IndexedPartSelect:
                    for (const char* part : {"VpiIndex", "Left_range", "Right_range", "Base_expr", "Width_expr"})
                        if (!again(ref1(n, part), again, depth + 1)) return false;
                    return true;
                case OT::SysFuncCall: {
                    static constexpr std::array pure{"$signed", "$unsigned", "$clog2", "$countones", "$onehot", "$onehot0", "$bits"};
                    if (std::ranges::find(pure, n->name()) == pure.end()) return false;
                    for (Node* part : lst(n, "Tf_call_args")) if (!again(part, again, depth + 1)) return false;
                    return true;
                }
                case OT::HierPath: // A field of a structure
                    for (Node* part : path_elems(n)) if (!again(part, again, depth + 1)) return false;
                    return true;
                default: return false;
            }
        };
        const auto plain = [&](Node* s, auto&& again, int depth = 0) -> bool {
            if (!s) return true;
            if (depth > 200) return false;
            switch (s->object_type()) {
                case OT::Begin:
                    if (!lst(s, "Array_vars").empty()) return false;
                    for (Node* variable : lst(s, "Variables")) {
                        switch (variable->object_type()) {
                            case OT::BitVar: case OT::LogicVar: case OT::ByteVar: case OT::ShortIntVar: case OT::IntVar: case OT::LongIntVar: break;
                            default: return false;
                        }
                        if (!plain_value(ref1(variable, "Expr"), plain_value)) return false;
                    }
                    for (Node* part : lst(s, "Stmts")) if (!again(part, again, depth + 1)) return false;
                    return true;
                case OT::IfStmt: case OT::IfElse:
                    return plain_value(ref1(s, "VpiCondition"), plain_value) &&
                           again(ref1(s, "VpiStmt"), again, depth + 1) && again(ref1(s, "VpiElseStmt"), again, depth + 1);
                case OT::ForStmt:
                    for (const char* list : {"VpiForInitStmts", "VpiForIncStmts"})
                        for (Node* part : lst(s, list)) {
                            if (part->object_type() != OT::Assignment && part->object_type() != OT::Operation) return false;
                            Node* target = part->object_type() == OT::Assignment ? ref1(part, "Lhs") : part;
                            if (mentions(target, mentions)) return false;
                        }
                    return plain_value(ref1(s, "VpiCondition"), plain_value) && again(ref1(s, "VpiStmt"), again, depth + 1);
                case OT::Assignment: {
                    if (ref1(s, "Delay_control") || ref1(s, "Event_control")) return false;
                    Node* target = ref1(s, "Lhs");
                    if (!target || mentions(target, mentions)) return false;
                    const OT kind = target->object_type();
                    if (kind != OT::RefObj && kind != OT::BitSelect && kind != OT::PartSelect && kind != OT::IndexedPartSelect && kind != OT::HierPath) return false;
                    return plain_value(target, plain_value) && plain_value(ref1(s, "Rhs"), plain_value);
                }
                case OT::CaseStmt:
                    if (s->get_field_int("VpiRandType") == 2 || !plain_value(ref1(s, "VpiCondition"), plain_value)) return false;
                    for (Node* item : lst(s, "Case_items")) {
                        for (Node* label : lst(item, "VpiExprs")) if (!plain_value(label, plain_value)) return false;
                        if (!again(ref1(item, "Stmt"), again, depth + 1)) return false;
                    }
                    return true;
                default: return false;
            }
        };
        return plain(body, plain);
    }

    // ---- Search loops ----
    // `for (...) if (!found && request[i]) begin found = 1; ... end` does nothing after the first hit, so the
    // loop can end there. Apart from that statement a turn may only set variables of its own. Returns the
    // statement with its flag. Expects a body that plain_body accepts.
    struct Search { Node* hit = nullptr; Node* flag = nullptr; };
    std::unordered_map<const Node*, Node*> loop_exits_; // By the statement after which a loop can end, its flag

    // The variables that an expression reads, or nothing if there are others.
    bool collect_reads(Node* n, std::unordered_set<const Sig*>& reads, int depth = 0) {
        if (!n) return true;
        if (depth > 32) return false;
        switch (n->object_type()) {
            case OT::Constant: case OT::Parameter: return true;
            case OT::RefObj: case OT::BitSelect: {
                const Ref base = base_of(n);
                if (base.arr || (base.expr ? !collect_reads(base.expr, reads, depth + 1) : !base.sig)) return false;
                if (base.sig) reads.insert(base.sig);
                return n->object_type() == OT::RefObj || collect_reads(ref1(n, "VpiIndex"), reads, depth + 1);
            }
            case OT::Operation:
                for (Node* part : lst(n, "Operands")) if (!collect_reads(part, reads, depth + 1)) return false;
                return true;
            default: return false;
        }
    }
    // The variables that a statement sets at once, or nothing if there are others.
    bool collect_writes(Node* s, std::unordered_set<const Sig*>& writes, int depth = 0) {
        if (!s) return true;
        if (depth > 64) return false;
        switch (s->object_type()) {
            case OT::Begin:
                for (Node* part : lst(s, "Stmts")) if (!collect_writes(part, writes, depth + 1)) return false;
                return true;
            case OT::IfStmt: case OT::IfElse:
                return collect_writes(ref1(s, "VpiStmt"), writes, depth + 1) && collect_writes(ref1(s, "VpiElseStmt"), writes, depth + 1);
            case OT::Assignment: {
                Node* target = ref1(s, "Lhs");
                const OT kind = target ? target->object_type() : OT::Constant;
                if (kind != OT::RefObj && kind != OT::BitSelect && kind != OT::PartSelect && kind != OT::IndexedPartSelect) return false;
                const Sig* to = variable_of(target);
                if (to && s->get_field_bool("VpiBlocking")) writes.insert(to);
                return to || base_of(target).arr;
            }
            default: return false;
        }
    }
    std::optional<Search> search_loop(Node* body, const Sig* index) {
        std::unordered_set<const Sig*> own;
        Node* last = body;
        for (int depth = 0; last && last->object_type() == OT::Begin && depth < 64; ++depth) {
            for (Node* variable : lst(last, "Variables")) {
                const auto sig = sig_by_node_.find(variable);
                if (sig == sig_by_node_.end() || !variable->get_field_bool("VpiAutomatic")) return std::nullopt;
                own.insert(sig->second);
            }
            const auto statements = lst(last, "Stmts");
            if (statements.empty()) return std::nullopt;
            for (size_t n = 0; n + 1 < statements.size(); ++n) {
                Node* s = statements[n];
                Node* target = s && s->object_type() == OT::Assignment ? ref1(s, "Lhs") : nullptr;
                if (!target || target->object_type() != OT::RefObj || !own.contains(resolve_ref(target).sig)) return std::nullopt;
            }
            last = statements.back();
        }
        if (!last || (last->object_type() != OT::IfStmt && last->object_type() != OT::IfElse) || ref1(last, "VpiElseStmt")) return std::nullopt;
        std::unordered_set<const Sig*> writes;
        if (!collect_writes(ref1(last, "VpiStmt"), writes)) return std::nullopt;
        std::vector<Node*> conditions{ref1(last, "VpiCondition")};
        while (!conditions.empty()) {
            Node* n = conditions.back();
            conditions.pop_back();
            if (!n || n->object_type() != OT::Operation) continue;
            const int64_t op = n->get_field_int("VpiOpType");
            const auto operands = lst(n, "Operands");
            if (op == V::VpiLogAndOp) {
                conditions.insert(conditions.end(), operands.begin(), operands.end());
                continue;
            }
            if ((op != V::VpiNotOp && op != V::VpiBitNegOp) || operands.size() != 1) continue;
            Node* flag = operands[0];
            if (!flag || (flag->object_type() != OT::RefObj && flag->object_type() != OT::BitSelect)) continue;
            const Sig* found = variable_of(flag);
            if (!found || found->vkind != 0 || !writes.contains(found) || own.contains(found) || self(flag).w != 1) continue;
            // It must be the same flag on every turn. After the hit nothing else changes its place.
            std::unordered_set<const Sig*> place;
            if (flag->object_type() == OT::BitSelect && !collect_reads(flag, place)) continue;
            if (std::ranges::any_of(place, [&](const Sig* s) { return s == index || own.contains(s); })) continue;
            return Search{last, flag};
        }
        return std::nullopt;
    }

    // In a loop, `if (a && b) begin x = c; y[i] = d; end` runs both assignments and then selects the old or the new
    // values. That takes a few instructions more than a branch but none that the processor can guess wrong.
    bool gen_selected(Node* s, std::string& o, int in, bool comb) {
        if (!comb || loop_indices_.empty() || cur_fn_ || cur_cls_ ||
            ref1(s, "VpiElseStmt") || stmt_has_concurrent_sva(s) || loop_exits_.contains(s)) return false;
        Node* c = ref1(s, "VpiCondition");
        int left = 24;
        if (!c || c->object_type() != OT::Operation || !few_bits(c, left)) return false;
        std::vector<Node*> stores{ref1(s, "VpiStmt")};
        while (stores.size() == 1 && stores[0] && stores[0]->object_type() == OT::Begin) {
            if (!lst(stores[0], "Variables").empty()) return false;
            const auto statements = lst(stores[0], "Stmts");
            stores.assign(statements.begin(), statements.end());
        }
        if (stores.empty() || stores.size() > 3) return false;
        std::vector<Sig*> targets;
        for (Node* store : stores) {
            if (!store || store->object_type() != OT::Assignment || !store->get_field_bool("VpiBlocking") ||
                ref1(store, "Delay_control") || ref1(store, "Event_control")) return false;
            const int64_t op = store->get_field_int("VpiOpType");
            if (op && op != V::VpiAssignmentOp) return false;
            Node* target = ref1(store, "Lhs");
            int parts = 12;
            if (!few_bits(target, parts) || target->object_type() == OT::Constant || target->object_type() == OT::Parameter ||
                target->object_type() == OT::Operation || !few_bits(ref1(store, "Rhs"), parts)) return false;
            Sig* to = variable_of(target);
            if (!to || to->forced || to->nba || to->top_port || to->is_scalar_ref || to->copy_of || to->alias_of || host_writes(to)) return false;
            if (std::ranges::find(targets, to) == targets.end()) targets.push_back(to);
        }
        const std::string I = ind_s(in), selects = "_sel" + std::to_string(next_tmp_++);
        const SW sw = self(c);
        o += I + "{\n" + I + "  const bool " + selects + " = " + nz(gen(c, sw.w, sw.s), sw.w) + ";\n";
        std::string after;
        for (Sig* to : targets) {
            const std::string before = "_old" + std::to_string(next_tmp_++);
            o += I + "  const auto " + before + " = " + to->cpp + ";\n";
            after += I + "  " + to->cpp + " = VSIM_ONE_BRANCH(" + selects + ") ? " + to->cpp + " : " + before + ";\n";
        }
        for (Node* store : stores) gen_stmt(store, o, in + 1, comb);
        o += after + I + "}\n";
        return true;
    }

    // `sum = sum + value` as the only statement of a loop.
    struct Accumulation {
        Node* target = nullptr;
        Node* value = nullptr;
        SW context;
    };
    std::optional<Accumulation> accumulation(Node* body) {
        Node* s = only_statement(body);
        if (!s || s->object_type() != OT::Assignment || !s->get_field_bool("VpiBlocking")) return std::nullopt;
        Accumulation sum;
        sum.target = ref1(s, "Lhs");
        Node* total = ref1(s, "Rhs");
        if (!sum.target || sum.target->object_type() != OT::RefObj || !total || total->object_type() != OT::Operation ||
            total->get_field_int("VpiOpType") != V::VpiAddOp) return std::nullopt;
        const auto operands = lst(total, "Operands");
        const Sig* to = resolve_ref(sum.target).sig;
        if (operands.size() != 2 || !to || to->vkind != 0 || to->w > 64 || to->is_scalar_ref || to->forced || to->copy_of || to->alias_of ||
            operands[0]->object_type() != OT::RefObj || resolve_ref(operands[0]).sig != to || is_real_expr(total)) return std::nullopt;
        sum.value = operands[1];
        sum.context = self(total);
        sum.context.w = std::max(sum.context.w, to->w);
        if (sum.context.w > 64) return std::nullopt;
        return sum;
    }

    static void every_turn(Node* s, std::unordered_set<const Node*>& elements) {
        if (!s) return;
        if (s->object_type() == OT::Begin) {
            for (Node* part : lst(s, "Stmts")) every_turn(part, elements);
        } else if (s->object_type() == OT::Assignment) {
            if (Node* target = ref1(s, "Lhs"); target && target->object_type() == OT::BitSelect) elements.insert(ref1(target, "VpiIndex"));
        }
    }

    // A nonblocking store of a whole element that the innermost loop makes on every turn. The loop reports the
    // range it wrote once, at its end, so the store itself is a plain one.
    bool store_in_loop(const LV& lv, const std::string& value, std::string& o, int in) {
        const Arr* a = lv.arr;
        if (!loop_stores_ || opts_.savable || lv.slice || a->ew > 64 || cur_cls_ || !lv.element || !loop_elements_.contains(lv.element)) return false;
        const auto offset = certain_offset(a, lv.element);
        if (!offset) return false;
        const Sig* inner = nullptr;
        for (const auto& [index, factor] : offset->factors)
            if (factor && index == innermost_) inner = index;
        Affine first = *offset, last = *offset;
        if (inner) {
            const int64_t factor = offset->factors.at(inner);
            const LoopIndex& range = loop_indices_.at(inner);
            first.constant += factor * (factor < 0 ? range.high : range.low);
            last.constant += factor * (factor < 0 ? range.low : range.high);
            first.factors.erase(inner);
            last.factors.erase(inner);
        }
        o += ind_s(in) + "q_" + a->cpp + ".put(" + affine_text(*offset) + ", " + value + ");\n";
        loop_stores_->push_back({lv.arr, affine_text(first), affine_text(last)});
        return true;
    }

    // ---- Loops as vectors ----
    // `for (...) state[i] <= state[i+1] + x * c[i];` and `for (...) sum += line[i] * c[i];` calculate several elements at
    // once in the vectors of velosim_simd.hpp, which are std::simd where a compiler has it. That leaves nothing for the
    // compiler to guess. Lanes hold values cut to their size, so only operators whose low bits follow from the low
    // bits of the operands fit. Any other loop stays as it is, and so does one that only moves elements.
    struct Lanes {
        int bits = 0, count = 0;
        std::string of(const std::string& type) const { return "vsim_simd::vec<" + type + ", " + std::to_string(count) + ">"; }
        std::string type() const { return "uint" + std::to_string(bits) + "_t"; }
    };
    static int storage_bits(uint32_t w) { return w <= 8 ? 8 : w <= 16 ? 16 : w <= 32 ? 32 : 64; }

    // The elements that the turns of the innermost loop select one after the other.
    std::optional<std::string> element_lanes(Node* n, const Lanes& lanes, const std::string& to, int to_bits, bool sign) {
        if (n->object_type() != OT::BitSelect) return std::nullopt;
        const Node* group = ref1(n, "Actual_group");
        const Ref b = base_of(n);
        const Arr* a = b.arr;
        if (!a || a->ew > 64 || (group && group->object_type() == OT::HierPath)) return std::nullopt;
        const std::string stored = "uint" + std::to_string(storage_bits(a->ew)) + "_t";
        const auto offset = certain_offset(a, ref1(n, "VpiIndex"));
        if (!offset || arr_elem_cpp_type(a) != stored || self(n).w != a->ew) return std::nullopt;
        const auto by = offset->factors.find(innermost_);
        if (by == offset->factors.end() || by->second != 1) return std::nullopt;
        std::string text = "vsim_simd::unchecked_load<" + lanes.of(stored) + ">(" + selected_storage(n, b.arr) + ".data() + " + affine_text(*offset) + ", " + std::to_string(lanes.count) + ")";
        const int from = storage_bits(a->ew);
        if (sign && static_cast<int>(a->ew) < to_bits) {
            if (static_cast<int>(a->ew) != from) return std::nullopt; // The sign isn't at the top of the lane.
            text = lanes.of(stored.substr(1)) + "(" + text + ")";
        }
        return from == to_bits && to[0] == 'u' ? text : lanes.of(to) + "(" + text + ")";
    }

    // The value of an expression in lanes. Bits above `w` may be anything.
    std::optional<std::string> lane_value(Node* n, uint32_t w, bool sign, const Lanes& lanes, const std::string& index, bool& calculates, int depth = 0) {
        if (!n || depth > 8 || is_real_expr(n)) return std::nullopt;
        if (const std::string one = gen(n, w, sign); !names(one, index)) {
            if (one.find("[&]") != std::string::npos) return std::nullopt;
            return lanes.of(lanes.type()) + "(static_cast<" + lanes.type() + ">(" + one + "))";
        }
        if (auto elements = element_lanes(n, lanes, lanes.type(), lanes.bits, sign)) return elements;
        if (n->object_type() != OT::Operation) return std::nullopt;
        const auto parts = lst(n, "Operands");
        const int64_t op = n->get_field_int("VpiOpType");
        // A cast that keeps all bits that count: a wider or equal type with the same sign.
        if (op == V::VpiCastOp) {
            const SW to = self(n), from = parts.size() == 1 ? self(parts[0]) : SW{};
            if (!from.w || to.s != from.s || to.w < std::min<uint32_t>(w, static_cast<uint32_t>(lanes.bits)) || (from.w < w && from.s != sign)) return std::nullopt;
            return lane_value(parts[0], std::max(from.w, to.w), from.s, lanes, index, calculates, depth + 1);
        }
        const auto part = [&](size_t i) { return lane_value(parts[i], w, sign, lanes, index, calculates, depth + 1); };
        calculates = true;
        if (parts.size() == 1 && (op == V::VpiBitNegOp || op == V::VpiMinusOp)) {
            const auto value = part(0);
            return value ? std::optional((op == V::VpiBitNegOp ? "(~" : "(-") + *value + ")") : std::nullopt;
        }
        const char* sign_of = op == V::VpiAddOp ? " + " : op == V::VpiSubOp ? " - " : op == V::VpiMultOp ? " * " :
            op == V::VpiBitAndOp ? " & " : op == V::VpiBitOrOp ? " | " : op == V::VpiBitXorOp ? " ^ " : nullptr;
        if (!sign_of || parts.size() != 2) return std::nullopt;
        if (op == V::VpiMultOp && lanes.bits == 64) {
            const std::string type = sign ? "int16_t" : "uint16_t";
            const auto narrow = [&](Node* side) -> std::optional<std::string> {
                while (side && side->object_type() == OT::Operation && side->get_field_int("VpiOpType") == V::VpiCastOp) { // to a wider type
                    const auto of = lst(side, "Operands");
                    if (of.size() != 1 || is_real_expr(side) || self(side).s != self(of[0]).s || self(side).w < self(of[0]).w) return std::nullopt;
                    side = of[0];
                }
                if (!side || side->object_type() == OT::Operation || is_real_expr(side) || !self(side).w || self(side).w > 16 || self(side).s != sign) return std::nullopt;
                if (const std::string one = gen(side, 16, sign); !names(one, index))
                    return one.find("[&]") == std::string::npos ? std::optional(lanes.of(type) + "(static_cast<" + type + ">(" + one + "))") : std::nullopt;
                return element_lanes(side, lanes, type, 16, sign);
            };
            const auto left = narrow(parts[0]), right = left ? narrow(parts[1]) : left;
            if (right) return "vsim_rt::products<" + lanes.of("uint64_t") + ">(" + *left + ", " + *right + ")";
        }
        const auto left = part(0), right = left ? part(1) : left;
        return right ? std::optional("(" + *left + sign_of + *right + ")") : std::nullopt;
    }

    bool may_use_lanes(const CountedLoop& loop, uint64_t turns) const {
        return turns >= 8 && (loop.step == 1 || loop.step == -1) && (compat() || has_dpi_); // Others have no runtime headers.
    }

    // The statement of a loop that adds up `sum`, or nothing. `rest` is the first turn left for a plain loop.
    std::string sum_lanes(const Accumulation& sum, const CountedLoop& loop, uint64_t turns, const std::string& index, const std::string& total, uint32_t w, int in, int64_t& rest) {
        if (!may_use_lanes(loop, turns)) return {};
        const Lanes lanes{w <= 32 ? 32 : 64, 8};
        bool calculates = false;
        const auto value = lane_value(sum.value, sum.context.w, sum.context.s, lanes, index, calculates);
        if (!value) return {};
        const int64_t first = std::min(loop.first, loop.last);
        rest = first + static_cast<int64_t>(turns / 8 * 8);
        const std::string I = ind_s(in), all = "_lanes" + std::to_string(next_tmp_++);
        return I + lanes.of(lanes.type()) + " " + all + "(" + lanes.type() + "{0});\n" +
            I + "for (int32_t " + index + " = " + std::to_string(first) + "; " + index + " < " + std::to_string(rest) + "; " + index + " += 8) " + all + " += " + *value + ";\n" +
            I + total + " += vsim_simd::reduce(" + all + ");\n";
    }

    // The same for a loop that stores whole elements at the end of the time step. Such a turn reads nothing that another
    // one writes, so the last vector may repeat some of them.
    std::string store_lanes(Node* body, const CountedLoop& loop, uint64_t turns, const std::string& index, int in) {
        Node* s = only_statement(body);
        if (!s || !may_use_lanes(loop, turns) || s->object_type() != OT::Assignment || s->get_field_bool("VpiBlocking")) return {};
        const int64_t op = s->get_field_int("VpiOpType");
        Node *target = ref1(s, "Lhs"), *source = ref1(s, "Rhs");
        if ((op != 0 && op != V::VpiAssignmentOp) || !source || !target || target->object_type() != OT::BitSelect || is_real_expr(source)) return {};
        const Arr* a = base_of(target).arr;
        const auto offset = a && a->ew <= 64 ? certain_offset(a, ref1(target, "VpiIndex")) : std::nullopt;
        if (!offset) return {};
        const auto by = offset->factors.find(loop.index);
        if (by == offset->factors.end() || by->second != 1) return {};
        const int bits = storage_bits(a->ew);
        const Lanes lanes{bits, bits == 8 && turns >= 16 ? 16 : 8};
        const SW type = self(source);
        bool calculates = false;
        auto value = lane_value(source, std::max(type.w, a->ew), type.s, lanes, index, calculates);
        if (!value || !calculates) return {};
        if (static_cast<int>(a->ew) != bits) value = "(" + *value + " & " + lanes.of(lanes.type()) + "(" + lanes.type() + "{" + lit(maskv(a->ew)) + "}))";
        const int64_t first = std::min(loop.first, loop.last), last = std::max(loop.first, loop.last), n = lanes.count;
        const int64_t whole = first + (static_cast<int64_t>(turns) / n - 1) * n; // where the last vector starts that repeats nothing
        const std::string next = whole + n - 1 == last ? index + " += " + std::to_string(n)
            : index + " = " + index + " == " + std::to_string(whole) + " ? " + std::to_string(last - n + 1) + " : " + index + " + " + std::to_string(n);
        return ind_s(in) + "for (int32_t " + index + " = " + std::to_string(first) + "; " + index + " <= " + std::to_string(last) + "; " + next + ") q_" + a->cpp +
            ".put_lanes(" + affine_text(*offset) + ", " + *value + ");\n";
    }
    std::string vector_form(Node* s, const CountedLoop& loop, uint64_t turns, const std::string& index, int in) {
        Node* const scope = std::exchange(cur_scope_, s); // as gen_loop_body sets it
        std::string text = store_lanes(ref1(s, "VpiStmt"), loop, turns, index, in);
        cur_scope_ = scope;
        return text;
    }

    static constexpr uint64_t kUnrolledTurns = 64;
    static constexpr size_t kUnrolledSize = 256 * 1024; // Characters of code that a loop may turn into
    bool selects_record_ = false;                       // the current loop selects bits of a wide wire at a position it calculates
    size_t unrolled_size_ = 0;                          // of the unrolled loops within the current one
    std::set<std::pair<const Node*, const Sig*>> written_out_; // loops generated turn by turn, with the counter of their instance

    // Whether a loop body reads or writes parts of a vector at places that depend on the index. Such a part needs
    // range checks, masks and shifts, and a wide vector a word address too. Once the index is a constant, they are gone.
    // Parts at fixed places gain nothing: a checksum and a random number of 64 turns made FFT-parallel 1.3 times slower.
    static bool gains_from_unrolling(std::string_view text, std::string_view index) {
        if (text.find("co_await") != std::string_view::npos || text.find(index) == std::string_view::npos) return false;
        if (text.find("vsim_smod(") != std::string_view::npos) return true;
        struct Part { std::string_view call; int place; }; // and which argument says where the part is
        for (const Part part : {Part{".extract_u64(", 0}, {".piece_u64<", 0}, {".extract<", 0}, {".set_u64(", 0}, {".set_wide(", 0}, {".get64(", 0}, {"vsim_bit(", 1}, {"vsim_slice_shr(", 1}})
            for (size_t p = text.find(part.call); p != std::string_view::npos; p = text.find(part.call, p + 1))
                if (!fixed_argument(text, text.find('(', p), part.place)) return true;
        return false;
    }

    // Whether an argument of a generated call names no variable. All of them have an underscore in their name.
    static bool fixed_argument(std::string_view text, size_t open, int number) {
        if (open == std::string_view::npos) return false;
        int depth = 0;
        for (size_t p = open; p < text.size(); ++p) {
            const char c = text[p];
            if (c == '(' || c == '{' || c == '[') ++depth;
            else if (c == ')' || c == '}' || c == ']') { if (--depth == 0) return true; }
            else if (c == ',' && depth == 1) { if (number-- == 0) return true; }
            else if (c == '_' && number == 0) {
                if (text.substr(p - std::min<size_t>(p, 6), 12) == "static_cast<") continue;
                if (p >= 5 && text.substr(p - 5, 7) == "int64_t") continue;
                return false;
            }
        }
        return false;
    }

    // Where a select lies in its vector: a bit such as `v[31 - i]`, a row, or either of them in a row, such as
    // `state[x][y][z]`. Nothing if the counters of the loops don't tell, or if it could lie outside.
    struct PackedPlace {
        Sig* sig = nullptr;
        Affine low;
        uint32_t w = 0;
    };
    std::optional<PackedPlace> packed_place(Node* n, int depth = 0) {
        if (!n || depth > 8) return std::nullopt;
        const bool bit = n->object_type() == OT::BitSelect;
        if (!bit && (n->object_type() != OT::IndexedPartSelect || n->get_field_int("VpiIndexedPartSelectType") == V::VpiNegIndexed)) return std::nullopt;
        const Ref base = base_of(n);
        PackedPlace outer;
        if (base.arr) return std::nullopt;
        if (base.sig) {
            const Sig* v = base.sig;
            if (v->vkind != 0 || v->mixed_record || v->string_record || v->is_scalar_ref) return std::nullopt;
            outer = {base.sig, {}, v->w};
        } else {
            const auto row = packed_place(base.expr, depth + 1);
            if (!row || base.expr->object_type() == OT::BitSelect) return std::nullopt;
            outer = *row;
        }
        int64_t left = 0, right = 0;
        if (get_packed_range(base, left, right) && (left < right || right != 0)) return std::nullopt;
        const uint32_t w = self(n).w;
        const auto at = affine(ref1(n, bit ? "VpiIndex" : "Base_expr"));
        if (!at || !w || (bit && w != 1) || at->low < 0 || at->high + w > outer.w) return std::nullopt;
        outer.low.constant += at->constant;
        for (const auto& [index, factor] : at->factors) outer.low.factors[index] += factor;
        outer.w = w;
        return affine_range(outer.low) ? std::optional(outer) : std::nullopt;
    }

    // Bits that a loop selects one by one.
    struct BitRun {
        Sig* sig = nullptr;
        std::string low;   // position of the lowest one
        bool down = false; // From the highest bit to the lowest
    };
    std::optional<BitRun> bit_run(Node* n, const CountedLoop& loop) {
        if (!n || n->object_type() != OT::BitSelect) return std::nullopt;
        auto place = packed_place(n);
        if (!place) return std::nullopt;
        const auto by = place->low.factors.find(loop.index);
        const int64_t factor = by == place->low.factors.end() ? 0 : by->second;
        if (factor != 1 && factor != -1) return std::nullopt;
        place->low.factors.erase(by);
        place->low.constant += factor > 0 ? std::min(loop.first, loop.last) : -std::max(loop.first, loop.last);
        const bool fixed = std::ranges::all_of(place->low.factors, [](const auto& entry) { return !entry.second; });
        return BitRun{place->sig, fixed ? std::to_string(place->low.constant) : affine_text(place->low), (factor * loop.step) < 0};
    }

    // The value a loop gives to a run of bits when every bit follows from the bits of other vectors at one
    // position each, or nothing. `down` is the direction of the target.
    std::string run_value(Node* n, const CountedLoop& loop, const Sig* target, bool down, uint32_t bits, int depth = 0) {
        if (!n || depth > 32) return {};
        if (n->object_type() == OT::Operation) {
            const auto parts = lst(n, "Operands");
            const int64_t op = n->get_field_int("VpiOpType");
            const char* sign = op == V::VpiBitAndOp ? " & " : op == V::VpiBitOrOp ? " | " : op == V::VpiBitXorOp ? " ^ " : nullptr;
            if (op == V::VpiBitNegOp && parts.size() == 1) {
                const std::string value = run_value(parts[0], loop, target, down, bits, depth + 1);
                if (value.empty()) return {};
                return bits <= 64 ? and_mask("(~" + value + ")", bits) : "(~" + value + ")";
            }
            if (!sign || parts.size() != 2) return {};
            const std::string left = run_value(parts[0], loop, target, down, bits, depth + 1);
            const std::string right = left.empty() ? left : run_value(parts[1], loop, target, down, bits, depth + 1);
            return right.empty() ? right : "(" + left + sign + right + ")";
        }
        const auto run = bit_run(n, loop);
        if (!run) return {};
        const auto storage = [](const Sig* s) {
            for (int hops = 0; hops < 64 && (s->copy_of || s->alias_of); ++hops) s = s->copy_of ? s->copy_of : s->alias_of;
            return s;
        };
        if (storage(run->sig) == storage(target)) return {};
        const std::string value = slice_read(rd(run->sig), run->sig->w, run->low, bits);
        if (run->down == down) return value;
        any_bits_back_ = true;
        return bits <= 64 ? "vsim_bits_back(" + value + ", " + std::to_string(bits) + "u)" : "vsim_bits_back(" + ty(bits) + "(" + value + "))";
    }
    bool any_bits_back_ = false;

    // `for (...) a[i] = b[31 - i] & c[i];` moves and combines whole vectors.
    bool gen_bit_runs(Node* s, const CountedLoop& loop, uint64_t turns, std::string& o, int in, bool comb) {
        Node* body = only_statement(ref1(s, "VpiStmt"));
        if (!body || body->object_type() != OT::Assignment || turns < 2 || (loop.step != 1 && loop.step != -1)) return false;
        const int64_t op = body->get_field_int("VpiOpType");
        if (op != 0 && op != V::VpiAssignmentOp) return false;
        const auto target = bit_run(ref1(body, "Lhs"), loop);
        if (!target || target->sig->is_scalar_ref || target->sig->forced || target->sig->copy_of || target->sig->alias_of) return false;
        const uint32_t bits = static_cast<uint32_t>(turns);
        const std::string value = run_value(ref1(body, "Rhs"), loop, target->sig, target->down, bits);
        if (value.empty()) return false;
        LV whole;
        whole.sig = target->sig;
        whole.w = target->sig->w;
        const bool all = bits == whole.w;
        emit_store(all ? whole : compose(whole, target->low, bits), value, !comb && !body->get_field_bool("VpiBlocking"), comb, o, in);
        return true;
    }

    bool gen_counted_loop(Node* s, std::string& o, int in, bool comb) {
        const auto loop = counted_loop(s);
        if (!loop) return false;
        const std::string I = ind_s(in);
        const std::string index = "_i" + std::to_string(next_tmp_++);
        Node* body = ref1(s, "VpiStmt");
        const uint64_t turns = static_cast<uint64_t>((loop->last - loop->first) / loop->step) + 1;
        const uint64_t outer_turns = std::exchange(loop_turns_, loop_turns_ * turns);
        std::unordered_set<const Node*> elements;
        every_turn(body, elements);
        const auto outer_elements = std::exchange(loop_elements_, std::move(elements));
        std::vector<LoopStore> stores;
        auto* const outer_stores = std::exchange(loop_stores_, &stores);
        const std::string name = std::exchange(loop->index->cpp, index);
        const bool local = std::exchange(loop->index->local, true);
        const Sig* const outer = std::exchange(innermost_, loop->index);
        loop_indices_[loop->index] = {index, std::min(loop->first, loop->last), std::max(loop->first, loop->last), std::llabs(loop->step)};

        Node* const scope_before = std::exchange(cur_scope_, s);
        std::string moved;
        const bool runs = gen_bit_runs(s, *loop, turns, moved, in, comb);
        cur_scope_ = scope_before;
        std::string head = "for (int32_t " + index + " = " + std::to_string(loop->first) + "; " + index +
            (loop->step > 0 ? " <= " : " >= ") + std::to_string(loop->last) + "; " + index +
            (loop->step > 0 ? " += " : " -= ") + std::to_string(std::llabs(loop->step)) + ") {\n";
        const auto sum = runs ? std::nullopt : accumulation(body);
        std::string value;
        if (sum) {
            // Its own scope, as gen_loop_body would set.
            Node* const scope = std::exchange(cur_scope_, s);
            value = gen(sum->value, sum->context.w, sum->context.s);
            cur_scope_ = scope;
            const Sig* to = resolve_ref(sum->target).sig;
            if (names(value, to->cpp) || value.find("[&]") != std::string::npos) value.clear();
        }
        if (runs) {
            o += moved;
        } else if (!value.empty()) {
            Sig* to = resolve_ref(sum->target).sig;
            const std::string total = "_sum" + std::to_string(next_tmp_++), type = to->w <= 32 ? "uint32_t" : "uint64_t";
            int64_t rest = 0;
            Node* const scope = std::exchange(cur_scope_, s);
            const std::string lanes = sum_lanes(*sum, *loop, turns, index, total, to->w, in + 1, rest);
            cur_scope_ = scope;
            o += I + "{\n" + I + "  " + type + " " + total + " = static_cast<" + type + ">(" + rd(to) + ");\n" + lanes;
            if (!lanes.empty()) head = "for (int32_t " + index + " = " + std::to_string(rest) + "; " + index + " <= " + std::to_string(std::max(loop->first, loop->last)) + "; " + index + " += 1) {\n";
            if (lanes.empty() || turns % 8) o += I + "  " + head + I + "    " + total + " += static_cast<" + type + ">(" + low_bits(value, maskv(to->w)) + ");\n" + I + "  }\n";
            emit_store(parse_lv(sum->target), and_mask("static_cast<uint64_t>(" + total + ")", to->w), false, comb, o, in + 1);
            o += I + "}\n";
        } else {
            std::string text;
            const size_t outer_size = std::exchange(unrolled_size_, 0);
            const bool outer_selects = std::exchange(selects_record_, false);
            const RW before = cur_rw_ ? *cur_rw_ : RW{};
            const size_t indexed = newly_indexed_.size();
            const auto search = turns > 1 ? search_loop(body, loop->index) : std::nullopt;
            if (search) loop_exits_[search->hit] = search->flag;
            gen_loop_body(s, [&](Node* statement) { gen_stmt(statement, text, in + 1, comb); });
            if (search) loop_exits_.erase(search->hit);
            const size_t size = (text.size() + unrolled_size_) * turns;
            const bool unroll = turns > 1 && turns <= kUnrolledTurns && size <= kUnrolledSize && gains_from_unrolling(text, index);
            // Once written out, a loop stays so in the next pass: split_buses() counts on it, although a wire that turned
            // out to be a register no longer shows as one here.
            const std::pair<const Node*, const Sig*> place{s, loop->index};
            if (!search && (written_out_.contains(place) || (unroll && turns <= 16 && comb && selects_record_ && may_drop_wires()))) {
                written_out_.insert(place);
                // Written out, every turn uses parts of a record or a wide bus at constant positions. See split_buses().
                *cur_rw_ = before;
                for (; newly_indexed_.size() > indexed; newly_indexed_.pop_back()) indexed_.erase(newly_indexed_.back());
                text.clear();
                for (int64_t turn = loop->first;; turn += loop->step) {
                    loop->index->cpp = std::to_string(turn);
                    loop_indices_[loop->index] = {loop->index->cpp, turn, turn};
                    text += I + "{\n";
                    gen_loop_body(s, [&](Node* statement) { gen_stmt(statement, text, in + 1, comb); });
                    text += I + "}\n";
                    if (turn == loop->last) break;
                }
                o += text;
            }
            else if (const std::string lanes = search || stores.size() != 1 ? "" : vector_form(s, *loop, turns, index, in); !lanes.empty()) o += lanes;
            else o += I + (unroll ? "VSIM_UNROLL " : "") + head + text + I + "}\n";
            unrolled_size_ = outer_size + (unroll ? size : unrolled_size_);
            selects_record_ |= outer_selects;
        }
        loop_indices_.erase(loop->index);
        innermost_ = outer;
        loop->index->cpp = name;
        loop->index->local = local;
        loop_stores_ = outer_stores;
        loop_elements_ = outer_elements;
        loop_turns_ = outer_turns;
        for (const LoopStore& store : stores)
            o += I + "q_" + store.arr->cpp + ".wrote(" + store.first + ", " + store.last + ");\n";
        return true;
    }

    // ---- Nonblocking stores to arrays ----
    // A queue holds {element, mask, value} until the commit. That suits a memory with one write per clock. An
    // array that a clock rewrites largely, such as a delay line, gets a second array instead: the stores go
    // there directly and the commit copies the range they touched. Outside
    // that range both arrays are equal, or `Whole` is false and other statements own the difference.
    static std::string nba_types() {
        return R"(// A queue that also sets its bit in a word for many queues, so that a commit finds the ones with stores.
template <class T> struct MarkedQueue : std::vector<T> {
  MarkedQueue(uint64_t& word, uint64_t bit) : word_(word), bit_(bit) {}
  [[gnu::always_inline]] void push_back(T&& w) { word_ |= bit_; std::vector<T>::push_back(std::move(w)); }
private:
  uint64_t& word_;
  uint64_t bit_;
};
template <uint64_t Mask, class Queue = std::vector<Nba>> struct NbaQueue : Queue {
  using Queue::Queue;
  void put(int64_t i, uint64_t v) { this->push_back({static_cast<uint32_t>(i), Mask, v}); }
  template <class V> void put_lanes(int64_t i, const V& v) { for (int n = 0; n < V::size(); ++n) put(i + n, v[n]); }
  void wrote(int64_t, int64_t) {}
  template <class From> void assign(const From& from) {
    for (uint32_t i = 0; i < from.size(); ++i) put(i, static_cast<uint64_t>(from[i]));
  }
};
// The last N samples of a value, for $past and its relatives. [0] is the newest. Three samples or more stay where they
// are, and only the place of the newest moves.
template <class T, size_t N> struct History {
  static constexpr bool Moves = N <= 2;
  std::array<T, N> kept{};
  size_t newest = 0;
  void start(const T& value) { kept.fill(value); }
  const T& operator[](size_t age) const {
    if constexpr (Moves) return kept[age];
    else { const size_t at = newest + age; return kept[at < N ? at : at - N]; }
  }
  void push(const T& value) {
    if constexpr (Moves) { if constexpr (N == 2) kept[1] = kept[0]; }
    else newest = newest == 0 ? N - 1 : newest - 1;
    kept[newest] = value;
  }
};
template <class T, size_t N, bool Whole> struct NbaCopy {
  std::array<T, N> next{};
  uint32_t first = N, end = 0;
  void put(int64_t i, uint64_t v) { next[static_cast<size_t>(i)] = static_cast<T>(v); }
  template <class V> void put_lanes(int64_t i, const V& v) { unchecked_store(v, next.data() + i, V::size()); }
  void wrote(int64_t low, int64_t high) {
    first = std::min(first, static_cast<uint32_t>(low));
    end = std::max(end, static_cast<uint32_t>(high) + 1);
  }
  void push_back(const Nba& w) {
    next[w.idx] = static_cast<T>((static_cast<uint64_t>(next[w.idx]) & ~w.mask) | w.val);
    wrote(w.idx, w.idx);
  }
  template <class From> void assign(const From& from) {
    std::copy_n(from.begin(), N, next.begin());
    first = 0;
    end = N;
  }
  bool empty() const { return first >= end; }
  // A next state usually starts as a copy of the old one, and often stays that.
  bool differs(const std::array<T, N>& now) const {
    return !empty() && !std::equal(next.begin() + first, next.begin() + end, now.begin() + first);
  }
  void clear() {}
  void align(const std::array<T, N>& now) { next = now; first = N; end = 0; }
  void commit(std::array<T, N>& now) {
    if (empty()) return;
    if constexpr (Whole && sizeof(next) <= 256) now = next;
    else std::copy(next.begin() + first, next.begin() + end, now.begin() + first);
    first = N;
    end = 0;
  }
};
)";
    }

    std::unordered_map<int, size_t> queue_marks_; // The bit of each marked queue, by array

    // Of many small memories, few are written in one step.
    std::string plan_queue_marks() {
        queue_marks_.clear();
        if (!keeps_shadows() || !compat()) return {};
        size_t count = 0;
        for (const Arr* a : parts_[0].nba_arrs)
            if (!a->nba_copy && a->akind == 0) queue_marks_.emplace(a->id, count++);
        if (count < 16) {
            queue_marks_.clear();
            return {};
        }
        return "  std::array<uint64_t, " + std::to_string((count + 63) / 64) + "> _queued{};\n";
    }

    // The queue entry for part of element `i`: the last one if it is for the same element, or a new one without any bits.
    static std::string wide_part(const Arr* a, const std::string& queue, const std::string& i) {
        return "NbaW_" + a->cpp + "::part(" + queue + ", static_cast<uint32_t>(" + i + "))";
    }

    // Entries for arrays of wide elements that are also written in parts: `mask` has the bits to write.
    static std::string wide_parts_queue(const Arr& a, const std::string& type, const std::string& planes, const std::string& start = "") {
        const std::string name = "NbaW_" + a.cpp;
        const std::string queue = (start.empty() ? "std::vector<" : "MarkedQueue<") + name + ">";
        std::string merge;
        for (const char plane : planes) merge += std::string(" r.") + plane + "[k] = (r." + plane + "[k] & ~m) | (val." + plane + "[k] & m);";
        return "  struct " + name + " {\n    uint32_t idx; " + type + " val; " + type + " mask = " + type + "::ones();\n" +
               "    static " + name + "& part(" + queue + "& q, uint32_t i) {\n" +
               "      if (q.empty() || q.back().idx != i) q.push_back({i, " + type + "::zero(), " + type + "::zero()});\n      return q.back();\n    }\n" +
               "    " + type + " over(" + type + " r) const {\n      for (size_t k = 0; k < " + std::to_string((a.ew + 63) / 64) + "; ++k) { const uint64_t m = mask." + planes[0] + "[k];" + merge + " }\n      return r;\n    }\n" +
               "  };\n  " + queue + " q_" + a.cpp + start + ";\n";
    }

    std::string nba_member(const Arr& a) const {
        std::string start; // Constructor arguments of a marked queue
        if (const auto mark = queue_marks_.find(a.id); mark != queue_marks_.end())
            start = "{_queued[" + std::to_string(mark->second / 64) + "], " + lit(uint64_t{1} << (mark->second % 64)) + "}";
        if (a.ew > 64 && a.nba_parts) return wide_parts_queue(a, stype(a.ew), "w", start);
        if (a.ew > 64) {
            const std::string store = "NbaW_" + a.cpp;
            return "  struct " + store + " { uint32_t idx; " + stype(a.ew) + " val; };\n  " + (start.empty() ? "std::vector<" : "MarkedQueue<") + store + "> q_" + a.cpp + start + ";\n";
        }
        if (opts_.savable) return "  std::vector<Nba> q_" + a.cpp + ";\n";
        return "  " + (a.nba_copy ? "NbaCopy<" + arr_elem_cpp_type(&a) + ", " + std::to_string(a.depth) + (a.nba_apart ? ", false>" : ", true>")
                                  : "NbaQueue<" + lit(maskv(a.ew)) + (start.empty() ? ">" : ", MarkedQueue<Nba>>")) +
               " q_" + a.cpp + start + ";\n";
    }

    // Whether the queue of an array can take a nonblocking store to the whole array.
    bool queues_whole(const Arr* a) const {
        return !opts_.four_state && !a->function_local && !a->block_array && !a->cpp.starts_with("f_") && a->cpp.find("::") == std::string::npos &&
               !a->elem_is_str && !a->elem_is_real && !a->elem_cls && !a->elem_mixed_rec && a->elem_vif_def.empty();
    }

    static void schedules_whole(Arr* a) {
        a->nba = true;
        a->nba_span = {std::min<int64_t>(a->nba_span.first, 0), std::max<int64_t>(a->nba_span.second, a->depth)};
    }

    void plan_copies() {
        // plan_settle has ruled out access by name, threads and C code that writes signals. A write through VPI would miss the copy.
        if (!skips_settle_ || opts_.savable || opts_.emit_trace || !clocking_blocks_.empty()) return;
        std::unordered_map<int, Arr*> candidates;
        for (const auto& a : arrs_) {
            if (!a->nba || a->akind != 0 || a->ew > 64 || a->static_prop || a->function_local || a->block_array || a->forced || host_writes(a.get()) ||
                a->elem_is_str || a->elem_is_real || a->elem_is_event || a->elem_cls || a->cpp.rfind("f_", 0) == 0) continue;
            const uint64_t bytes = static_cast<uint64_t>(a->depth) * (a->ew <= 8 ? 1 : a->ew <= 16 ? 2 : a->ew <= 32 ? 4 : 8);
            // Two copied cache lines cost about as much as one queued store.
            if (bytes <= 65536 && bytes <= 128 * a->nba_writes && (bytes <= 256 || a->nba_moving <= 1)) candidates[a->id] = a.get();
        }
        for (int id : late_writes_) candidates.erase(id);
        if (candidates.empty()) return;
        for (const auto& it : items_)
            if (reaches_objects(it->code)) return;
        struct Stores { bool initial = false, queued = false; };
        std::unordered_map<int, Stores> stores; // By initial blocks
        for (const auto& it : items_) {
            std::vector<Arr*> written;
            for (int id : it->rw.writes)
                if (const auto a = candidates.find(id); a != candidates.end()) written.push_back(a->second);
            if (written.empty()) continue;
            const std::string code = reached_code(it->code);
            const bool objects = reaches_objects(code);
            for (Arr* a : written) {
                const bool apart = a->nba_span.second < a->direct_span.first || a->direct_span.second < a->nba_span.first;
                const bool direct = stores_array(code, a->cpp, apart);
                if (objects || (direct && it->k != IK::Initial)) candidates.erase(a->id);
                else if (it->k == IK::Initial) {
                    stores[a->id].initial |= direct;
                    stores[a->id].queued |= names(code, "q_" + a->cpp);
                }
            }
        }
        for (size_t i = 0; i < coro_launch_items_.size(); ++i) {
            const std::string code = reached_code(coro_launch_items_[i].second);
            if (process_reaches_objects(code)) return;
            const bool waits = !plain_starts_.contains(coro_init_launches_[i]);
            std::erase_if(candidates, [&](const auto& c) {
                const std::string& name = c.second->cpp;
                const bool direct = names(code, name) && stores_array(code, name);
                if (direct && waits) return true; // It may store at any time, and what it stores at once would miss the copy.
                stores[c.first].initial |= direct;
                stores[c.first].queued |= names(code, "q_" + name);
                return false;
            });
        }
        for (const auto& [id, a] : candidates) {
            const Stores by = stores[id];
            if (by.initial && by.queued) continue; // Their order would matter
            a->nba_copy = true;
            a->nba_apart = a->direct_span.first <= a->direct_span.second &&
                           (a->nba_span.second < a->direct_span.first || a->direct_span.second < a->nba_span.first);
            a->nba_realign = by.initial;
        }
    }

    // ---- Order of the model's members ----
    // Repeated instances run the same statements on different signals. With the signals of one kind side by
    // side, in the order of evaluation, Clang turns such statements into vector instructions, and the settled
    // logic walks through memory in one direction.
    std::vector<Sig*> members_in_order() const {
        std::unordered_map<int, Sig*> by_id;
        for (const auto& s : sigs_) by_id[s->id] = s.get();
        std::map<std::pair<std::string, uint32_t>, size_t> kinds; // Name without its number, and width
        std::vector<std::vector<Sig*>> groups;
        std::unordered_set<const Sig*> placed;
        for (const PartInfo& part : parts_)
            for (int i : part.comb)
                for (int id : items_[static_cast<size_t>(i)]->rw.writes) {
                    const auto s = by_id.find(id);
                    if (s == by_id.end() || s->second->vkind != 0 || !placed.insert(s->second).second) continue;
                    const std::string& name = s->second->cpp;
                    const auto [kind, fresh] = kinds.emplace(std::pair(name.substr(name.find('_') + 1), s->second->w), groups.size());
                    if (fresh) groups.emplace_back();
                    groups[kind->second].push_back(s->second);
                }
        std::vector<Sig*> order;
        std::unordered_set<size_t> rows;
        const auto add = [&](Sig* s) {
            const auto row = pick_row_of_.find(s->id);
            if (row == pick_row_of_.end()) order.push_back(s);
            else if (rows.insert(row->second).second)
                for (int id : pick_rows_[row->second]) order.push_back(by_id.at(id));
        };
        for (const auto& group : groups)
            for (Sig* s : group) add(s);
        for (const auto& s : sigs_)
            if (!placed.contains(s.get())) add(s.get());
        return order;
    }
