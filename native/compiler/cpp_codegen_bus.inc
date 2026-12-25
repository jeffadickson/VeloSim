// Gives the pieces of a bus or record variables of their own.
// Part of class Gen; see split_buses().

    struct BusPiece { int64_t lo = 0; Sig* sig = nullptr; };
    struct Bits { Sig* sig = nullptr; uint32_t lo = 0, w = 0; }; // constant bits of a signal, or all of them
    struct Copy { Bits to, from; };                              // bits that a combinational block always leaves equal to others
    std::unordered_map<int, std::vector<BusPiece>> buses_; // pieces of each split bus by position, by signal id
    struct BlockCopies { std::vector<const Item*> block; std::vector<Copy> copies; };
    std::vector<BlockCopies> block_copies_;
    std::unordered_set<int> indexed_; // signals used at a position that is only known at run time, or by their name

    void note_indexed(const Sig* s) {
        indexed_.insert(s->id);
        if (!s->local && s->w > 64 && plain_wire(*s)) selects_record_ = true;
    }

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

    // Bits [lo, lo + w) of a split bus, as one value.
    std::string read_pieces(const Sig* s, int64_t lo, uint32_t w) {
        std::vector<std::pair<std::string, uint32_t>> parts;
        for (const BusPiece& p : buses_.at(s->id)) {
            const int64_t from = std::max(lo, p.lo), to = std::min<int64_t>(lo + w, p.lo + p.sig->w);
            if (from >= to) continue;
            const auto width = static_cast<uint32_t>(to - from);
            parts.emplace_back(slice_read(rd(p.sig), p.sig->w, std::to_string(from - p.lo), width), width);
        }
        std::reverse(parts.begin(), parts.end());
        return parts.size() == 1 ? parts.front().first : joined_parts(std::move(parts), w);
    }

    // Stores VAL in W bits of a split bus, from bit LO on.
    void store_pieces(const Sig* s, int64_t lo, uint32_t w, const std::string& val, bool nba, bool comb, std::string& o, int in) {
        const std::string value = tmp();
        o += ind_s(in) + "{ const " + ty(w) + " " + value + " = " + val + ";\n";
        for (const BusPiece& p : buses_.at(s->id)) {
            const int64_t from = std::max(lo, p.lo), to = std::min<int64_t>(lo + w, p.lo + p.sig->w);
            if (from >= to || moved_out(p.sig)) continue;
            LV part;
            part.sig = p.sig;
            part.w = static_cast<uint32_t>(to - from);
            part.slice = part.w != p.sig->w;
            if (part.slice) part.lo = std::to_string(from - p.lo);
            emit_raw_store(part, slice_read(value, w, std::to_string(from - lo), part.w), nba, comb, o, in + 1);
        }
        o += ind_s(in) + "}\n";
    }

    std::optional<Bits> fixed_bits(Node* n, Node* scope) {
        if (!n) return std::nullopt;
        const auto type = n->object_type();
        if (type != OT::RefObj && type != OT::HierPath && type != OT::BitSelect && type != OT::PartSelect && type != OT::IndexedPartSelect) return std::nullopt;
        RW ignored;
        RW* const rw = std::exchange(cur_rw_, &ignored);
        Node* const outer = std::exchange(cur_scope_, scope);
        std::optional<Bits> found;
        const size_t errors = res_.errors.size();
        if (type == OT::RefObj) {
            if (Sig* s = resolve_ref(n).sig) found = Bits{s, 0, s->w};
        } else {
            const LV lv = parse_lv(n);
            const auto at = lv.sig && lv.mixed_lval.empty() ? (lv.slice ? constant_index(lv.lo) : std::optional<int64_t>(0)) : std::nullopt;
            if (at && *at >= 0 && *at + lv.w <= lv.sig->w) found = Bits{lv.sig, static_cast<uint32_t>(*at), lv.w};
        }
        while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
        cur_scope_ = outer;
        cur_rw_ = rw;
        if (found && (found->sig->vkind || found->sig->local || found->sig->mixed_record || found->sig->is_scalar_ref || found->sig->parr)) return std::nullopt;
        return found;
    }

    // Where the bits of an assigned value come from.
    struct Source { uint32_t at = 0; Bits from; };
    struct Sources {
        std::vector<Source> copies;                       // bits of signals
        std::vector<std::pair<uint32_t, uint32_t>> whole; // calculated together, first and last bit + 1
        bool pure = true;
    };

    // Bits [lo, lo + w) of N as they reach bit AT of the value. The operators are those that treat every bit alike.
    void find_sources(Node* n, Node* scope, uint32_t lo, uint32_t w, uint32_t at, Sources& out, unsigned depth = 0) {
        if (!w || !out.pure) return;
        if (!n || depth > 64) { out.pure = false; return; }
        if (const auto bits = fixed_bits(n, scope)) {
            if (lo < bits->w) out.copies.push_back({at, {bits->sig, bits->lo + lo, std::min(w, bits->w - lo)}});
            if (bits->sig->sgn && lo + w > bits->w) out.whole.emplace_back(at, at + w);
            return;
        }
        Node* const outer = std::exchange(cur_scope_, scope);
        const auto ops = n->object_type() == OT::Operation ? lst(n, "Operands") : decltype(lst(n, "Operands")){};
        const int64_t op = ops.empty() ? 0 : n->get_field_int("VpiOpType");
        const auto simple = [&](Node* o) { std::set<int> reads; return find_reads(o, reads); };
        switch (op) {
            case V::VpiConcatOp: {
                uint32_t from = 0;
                for (size_t i = ops.size(); i-- > 0;) {
                    const uint32_t width = self_concat_w(ops[i]), to = from + width;
                    if (width && to > lo && from < lo + w) {
                        const uint32_t first = std::max(from, lo), last = std::min(to, lo + w);
                        find_sources(ops[i], scope, first - from, last - first, at + first - lo, out, depth + 1);
                    }
                    from = to;
                }
                break;
            }
            case V::VpiConditionOp:
                out.pure = out.pure && ops.size() == 3 && simple(ops[0]);
                if (!out.pure) break;
                find_sources(ops[1], scope, lo, w, at, out, depth + 1);
                find_sources(ops[2], scope, lo, w, at, out, depth + 1);
                break;
            case V::VpiBitAndOp: case V::VpiBitOrOp: case V::VpiBitXorOp: case V::VpiBitNegOp:
                for (Node* o : ops) find_sources(o, scope, lo, w, at, out, depth + 1);
                break;
            default:
                if (n->object_type() == OT::Constant) break;
                out.pure = out.pure && simple(n);
                out.whole.emplace_back(at, at + w);
        }
        cur_scope_ = outer;
    }

    std::string read_bits(const Bits& b) {
        if (buses_.contains(b.sig->id)) return read_pieces(b.sig, b.lo, b.w);
        const auto outer = std::exchange(read_piece_, ReadPiece{b.sig, b.lo, b.w});
        const std::string value = slice_read(rd(b.sig), b.sig->w, std::to_string(b.lo), b.w);
        read_piece_ = outer;
        return value;
    }

    // Bits [lo, lo + w) of N, evaluated with W bits. See find_sources().
    std::string gen_bits(Node* n, uint32_t W, bool S, uint32_t lo, uint32_t w) {
        if (const auto bits = fixed_bits(n, cur_scope_); bits && lo + w <= bits->w) return read_bits({bits->sig, bits->lo + lo, w});
        const auto ops = n->object_type() == OT::Operation ? lst(n, "Operands") : decltype(lst(n, "Operands")){};
        const int64_t op = ops.empty() ? 0 : n->get_field_int("VpiOpType");
        switch (op) {
            case V::VpiConcatOp: {
                std::vector<std::pair<std::string, uint32_t>> parts;
                uint32_t from = 0, covered = 0;
                for (size_t i = ops.size(); i-- > 0;) {
                    const uint32_t width = self_concat_w(ops[i]), to = from + width;
                    if (width && to > lo && from < lo + w) {
                        const uint32_t first = std::max(from, lo), last = std::min(to, lo + w);
                        parts.emplace_back(gen_bits(ops[i], width, self(ops[i]).s, first - from, last - first), last - first);
                        covered += last - first;
                    }
                    from = to;
                }
                if (covered < w) parts.emplace_back(zeroc(w - covered), w - covered);
                std::reverse(parts.begin(), parts.end());
                return parts.size() == 1 ? parts.front().first : joined_parts(std::move(parts), w);
            }
            case V::VpiConditionOp: {
                const uint32_t sc = self(ops[0]).w;
                const std::string condition = nz(gen(ops[0], sc, self(ops[0]).s), sc);
                return "(" + condition + " ? " + gen_bits(ops[1], W, S, lo, w) + " : " + gen_bits(ops[2], W, S, lo, w) + ")";
            }
            case V::VpiBitAndOp: case V::VpiBitOrOp: case V::VpiBitXorOp: {
                const char* sign = op == V::VpiBitAndOp ? " & " : op == V::VpiBitOrOp ? " | " : " ^ ";
                std::string value = gen_bits(ops[0], W, S, lo, w);
                for (size_t i = 1; i < ops.size(); ++i) value = "(" + value + sign + gen_bits(ops[i], W, S, lo, w) + ")";
                return value;
            }
            case V::VpiBitNegOp: {
                const std::string value = "(~" + gen_bits(ops[0], W, S, lo, w) + ")";
                return w > 64 ? value : and_mask(value, w);
            }
            default:
                return slice_read(gen(n, W, S), W, std::to_string(lo), w);
        }
    }

    // Whether an item of its own stores this piece instead of the block that is being generated.
    bool moved_out(const Sig* piece) const { return cur_item_ && cur_item_->moved.contains(piece->id); }

    // The part of an assignment that starts at bit LO of the value, W bits long.
    void gen_part(const Bits& target, Node* rhs, Node* lscope, Node* rscope, uint32_t lo, uint32_t w, bool comb, std::string& o, int in) {
        Node* const outer = std::exchange(cur_scope_, rscope);
        const SW rs = self(rhs);
        LV part;
        part.sig = target.sig;
        part.slice = true;
        part.lo = std::to_string(target.lo + lo);
        part.w = w;
        const std::string value = gen_bits(rhs, std::max(rs.w, target.w), rs.s, lo, w);
        cur_scope_ = lscope;
        emit_store(part, value, false, comb, o, in);
        cur_scope_ = outer;
    }

    // Where to divide an assignment to TARGET: at the ends of its pieces, but not within bits that are calculated together.
    template <class Pieces> // of the signal, with a first bit and an end
    static std::set<uint32_t> part_bounds(const Bits& target, const Sources& sources, const Pieces& pieces) {
        std::set<uint32_t> at{0, target.w};
        for (const auto& [lo, hi] : pieces)
            if (lo > target.lo && lo < target.lo + target.w) at.insert(static_cast<uint32_t>(lo - target.lo));
        for (const auto& [lo, hi] : sources.whole) at.erase(at.upper_bound(lo), at.lower_bound(hi));
        return at;
    }

    // An assignment to a split record in a combinational block, field by field. False if it has to be made at once.
    bool gen_record_assign(Node* lhs, Node* rhs, std::string& o, int in, Node* lscope, Node* rscope) {
        if (buses_.empty() || !cur_item_ || cur_item_->k != IK::Comb || cur_fn_ || !lhs || !rhs) return false;
        const auto target = fixed_bits(lhs, lscope);
        if (!target || !buses_.contains(target->sig->id)) return false;
        std::vector<std::pair<int64_t, int64_t>> pieces;
        bool all_moved = true;
        for (const BusPiece& p : buses_.at(target->sig->id)) {
            if (p.lo >= int64_t{target->lo} + target->w || p.lo + p.sig->w <= target->lo) continue;
            pieces.emplace_back(p.lo, p.lo + p.sig->w);
            all_moved &= moved_out(p.sig);
        }
        if (all_moved) return true;
        if (pieces.size() < 2) return false;
        Node* const outer = std::exchange(cur_scope_, rscope);
        const bool number = !is_real_expr(rhs) && !is_str_expr(rhs);
        cur_scope_ = outer;
        Sources sources;
        if (number) find_sources(rhs, rscope, 0, target->w, 0, sources);
        if (!number || !sources.pure || std::ranges::any_of(sources.copies, [&](const Source& c) { return c.from.sig == target->sig; })) return false;
        const auto at = part_bounds(*target, sources, pieces);
        if (at.size() < 3 || !sources.whole.empty()) return false;
        for (auto from = at.begin(); std::next(from) != at.end(); ++from) {
            const BusPiece* piece = bus_piece(target->sig, int64_t{target->lo} + *from, *std::next(from) - *from);
            if (!piece || !moved_out(piece->sig)) gen_part(*target, rhs, lscope, rscope, *from, *std::next(from) - *from, true, o, in);
        }
        return true;
    }

    // Goes through a block in the order it runs. False if it has a statement that this can't follow.
    bool follow_copies(Node* s, bool always, std::vector<Copy>& copies, unsigned depth = 0) {
        if (!s) return true;
        if (depth > 64) return false;
        const auto overwrite = [&](const Bits& b) {
            std::vector<Copy> kept;
            for (const Copy& c : copies) {
                const uint32_t end = c.to.lo + c.to.w, over = b.lo + b.w;
                if (c.to.sig != b.sig || end <= b.lo || over <= c.to.lo) { kept.push_back(c); continue; }
                if (c.to.lo < b.lo) kept.push_back({{c.to.sig, c.to.lo, b.lo - c.to.lo}, {c.from.sig, c.from.lo, b.lo - c.to.lo}});
                if (end > over) kept.push_back({{c.to.sig, over, end - over}, {c.from.sig, c.from.lo + (over - c.to.lo), end - over}});
            }
            copies = std::move(kept);
        };
        const auto copied = [&](Node* n, uint32_t lo, uint32_t w, const Bits& to, auto&& again, unsigned level = 0) -> void {
            if (!w || level > 64) return;
            if (const auto from = fixed_bits(n, cur_scope_)) {
                if (lo < from->w) copies.push_back({{to.sig, to.lo, std::min(w, from->w - lo)}, {from->sig, from->lo + lo, std::min(w, from->w - lo)}});
                return;
            }
            if (!n || n->object_type() != OT::Operation || n->get_field_int("VpiOpType") != V::VpiConcatOp) return;
            const auto parts = lst(n, "Operands");
            uint32_t from = 0;
            for (size_t i = parts.size(); i-- > 0;) {
                const uint32_t width = self_concat_w(parts[i]), end = from + width, first = std::max(from, lo), last = std::min(end, lo + w);
                if (first < last) again(parts[i], first - from, last - first, Bits{to.sig, to.lo + first - lo, last - first}, again, level + 1);
                from = end;
            }
        };
        switch (s->object_type()) {
            case OT::NullStmt: return true;
            case OT::Begin: {
                Node* const outer = std::exchange(cur_scope_, s);
                bool known = lst(s, "Variables").empty() && lst(s, "Array_vars").empty();
                if (known) for (Node* part : lst(s, "Stmts")) if (!(known = follow_copies(part, always, copies, depth + 1))) break;
                cur_scope_ = outer;
                return known;
            }
            case OT::IfStmt: case OT::IfElse:
                return follow_copies(ref1(s, "VpiStmt"), false, copies, depth + 1) && follow_copies(ref1(s, "VpiElseStmt"), false, copies, depth + 1);
            case OT::CaseStmt:
                return std::ranges::all_of(lst(s, "Case_items"), [&](Node* item) { return follow_copies(ref1(item, "Stmt"), false, copies, depth + 1); });
            case OT::ForStmt: {
                const auto loop = counted_loop(s);
                if (!loop || (loop->last - loop->first) / loop->step >= 16) return false;
                const std::string name = loop->index->cpp;
                const bool local = std::exchange(loop->index->local, true);
                bool known = true;
                for (int64_t turn = loop->first; known; turn += loop->step) {
                    loop->index->cpp = std::to_string(turn);
                    loop_indices_[loop->index] = {loop->index->cpp, turn, turn};
                    gen_loop_body(s, [&](Node* body) { known = follow_copies(body, always, copies, depth + 1); });
                    if (turn == loop->last) break;
                }
                loop_indices_.erase(loop->index);
                loop->index->cpp = name;
                loop->index->local = local;
                return known;
            }
            case OT::Assignment: {
                const int64_t op = s->get_field_int("VpiOpType");
                if (!s->get_field_bool("VpiBlocking") || ref1(s, "Delay_control") || ref1(s, "Event_control")) return false;
                Node* const lhs = ref1(s, "Lhs");
                if (std::set<int> reads; !find_reads(ref1(s, "Rhs"), reads)) return false; // It may do more than give a value
                const auto to = fixed_bits(lhs, cur_scope_);
                if (!to) { // Anything but a constant part of a signal: nothing is known about what it names.
                    std::set<int> sets, reads;
                    if (!find_targets(lhs, sets, reads)) return false;
                    std::erase_if(copies, [&](const Copy& c) { return sets.contains(c.to.sig->id) || sets.contains(c.from.sig->id); });
                    return true;
                }
                overwrite(*to);
                if (always && (op == 0 || op == V::VpiAssignmentOp)) copied(ref1(s, "Rhs"), 0, to->w, *to, copied);
                return true;
            }
            default: return false;
        }
    }

    // An assignment whose target is split runs in pieces, each an item of its own.
    void gen_piece(Item& it) {
        if (it.piece_to) {
            const Bits from{it.piece_from, it.piece_lo, it.piece_w};
            LV whole;
            whole.sig = it.piece_to;
            whole.w = it.piece_w;
            emit_store(whole, read_bits(from), false, true, it.code, 2);
            return;
        }
        gen_part(*fixed_bits(it.lhs, it.lscope), it.rhs, it.lscope, it.rscope, it.piece_lo, it.piece_w, true, it.code, 2);
    }

    // Uses the accesses found by the first pass to give the parts of a wire variables of their own. A vector qualifies
    // if every access is at a constant position and every read lies within bits that are written together. One of over
    // 64 bits, such as a record, may also be read and written whole. It is cut where it is written in parts and where
    // parts are copied between two of them, and these cuts pass on along all copies. True if logic must be generated again.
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
        std::unordered_set<int> whole; // Used whole somewhere
        for (const auto& item : items_) {
            const Item& it = *item;
            const bool wires = (it.k == IK::Cont || it.k == IK::Bind || it.k == IK::Comb) && !it.prim && it.net < 0 && !it.is_inout_bind &&
                               !(it.continuous && ref1(it.continuous, "Delay")) && !(it.lhs && net_controls_.contains(ref1(it.lhs, "Actual_group")));
            if (!wires) rule_out(it.rw.writes);
            for (const auto& [access, ranges] : {std::pair(&it.rw.writes, &written), std::pair(&it.rw.reads, &read)})
                for (int id : *access) {
                    const auto s = open.find(id);
                    if (s == open.end()) continue;
                    const auto* bits = access->ranges(id);
                    if (!bits && s->second->w > 64 && !indexed_.contains(id)) {
                        whole.insert(id);
                        (*ranges)[id].emplace_back(0, s->second->w);
                    }
                    else if (!bits || std::any_of(bits->begin(), bits->end(), [&](const Range& r) { return r.first < 0 || r.second > s->second->w; })) open.erase(s);
                    else (*ranges)[id].insert((*ranges)[id].end(), bits->begin(), bits->end());
                }
        }
        std::map<int, std::vector<Range>> split;
        const auto assigned = cut_records(open, written, split);
        for (const auto& [id, s] : open) {
            if (whole.contains(id) || split.contains(id)) continue;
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
        if (!assigned.empty() || !block_copies_.empty()) {
            std::vector<std::unique_ptr<Item>> items;
            const auto moved = move_copies(items);
            for (auto& it : items_) {
                if (const auto pieces = moved.find(it.get()); pieces != moved.end()) it->moved = pieces->second;
                const auto cuts = assigned.find(it.get());
                if (cuts == assigned.end()) { items.push_back(std::move(it)); continue; }
                for (auto at = cuts->second.begin(); std::next(at) != cuts->second.end(); ++at) {
                    items.push_back(std::make_unique<Item>(*it));
                    items.back()->piece_lo = *at;
                    items.back()->piece_w = *std::next(at) - *at;
                }
            }
            items_ = std::move(items);
            for (size_t i = 0; i < items_.size(); ++i) items_[i]->idx_or_id = static_cast<int>(i);
        }
        return !split.empty();
    }

    // Pieces that a block only copies get items of their own, so that they can share the storage of their source.
    // The result has these pieces for every statement of the block.
    std::unordered_map<const Item*, std::unordered_set<int>> move_copies(std::vector<std::unique_ptr<Item>>& items) {
        std::unordered_map<const Item*, std::unordered_set<int>> result;
        for (const auto& [block, copies] : block_copies_) {
            std::unordered_set<int> moved;
            for (const auto& [to, from] : copies) {
                const auto bus = buses_.find(to.sig->id);
                if (bus == buses_.end()) continue;
                for (const BusPiece& p : bus->second) {
                    if (p.lo < to.lo || p.lo + p.sig->w > to.lo + to.w || !moved.insert(p.sig->id).second) continue;
                    auto it = std::make_unique<Item>();
                    it->k = IK::Cont;
                    it->lscope = it->rscope = block.front()->lscope;
                    it->piece_to = p.sig;
                    it->piece_from = from.sig;
                    it->piece_lo = from.lo + static_cast<uint32_t>(p.lo - to.lo);
                    it->piece_w = p.sig->w;
                    items.push_back(std::move(it));
                }
            }
            if (!moved.empty())
                for (const Item* it : block) result[it] = moved;
        }
        return result;
    }

    // Adds the pieces of the vectors of over 64 bits to SPLIT. The result has the assignments to run in pieces, and
    // where these begin and end.
    std::map<const Item*, std::set<uint32_t>> cut_records(const std::unordered_map<int, Sig*>& open,
                                                          const std::unordered_map<int, std::vector<std::pair<int64_t, int64_t>>>& written,
                                                          std::map<int, std::vector<std::pair<int64_t, int64_t>>>& split) {
        block_copies_.clear();
        std::set<int> records;
        for (const auto& [id, s] : open)
            if (s->w > 64 && written.contains(id)) records.insert(id);
        struct Assignment { const Item* item; Bits target; Sources sources; };
        std::vector<Assignment> assignments;
        for (const auto& it : items_) {
            if ((it->k != IK::Cont && it->k != IK::Bind) || it->prim || it->net >= 0 || it->is_inout_bind || !it->lhs || !it->rhs ||
                (it->continuous && ref1(it->continuous, "Delay")) || net_controls_.contains(ref1(it->lhs, "Actual_group")) || !it->extra_drivers.empty()) continue;
            const auto target = fixed_bits(it->lhs, it->lscope);
            if (!target || !it->rw.writes.contains(target->sig->id) || host_held(it->lhs, it->lscope)) continue;
            const bool any = records.contains(target->sig->id) || std::ranges::any_of(it->rw.reads, [&](int id) { return records.contains(id); });
            if (!any || target->w < 2) continue;
            Assignment a{it.get(), *target, {}};
            cur_scope_ = it->rscope;
            if (is_real_expr(it->rhs) || is_str_expr(it->rhs)) continue;
            find_sources(it->rhs, it->rscope, 0, target->w, 0, a.sources);
            if (a.sources.pure) assignments.push_back(std::move(a));
        }
        const auto takes_part = [&](const Copy& c) { return records.contains(c.to.sig->id) || records.contains(c.from.sig->id); };
        std::map<int, std::vector<const Item*>> blocks; // The statements of one block in order
        for (const auto& it : items_)
            if (it->k == IK::Comb) blocks[it->grp >= 0 ? it->grp : -1 - static_cast<int>(blocks.size())].push_back(it.get());
        for (auto& [group, block] : blocks) {
            std::ranges::sort(block, {}, &Item::gidx);
            RW rw;
            for (const Item* it : block) {
                for (int id : it->rw.reads) rw.reads.join(it->rw.reads, id, id);
                for (int id : it->rw.writes) rw.writes.join(it->rw.writes, id, id);
            }
            if (std::ranges::any_of(block, [](const Item* it) { return it->implicit_list || it->prim || it->net >= 0 || !it->left_out.empty(); }) ||
                std::ranges::none_of(rw.writes, [&](int id) { return records.contains(id); })) continue;
            std::vector<Copy> copies;
            if (!std::ranges::all_of(block, [&](const Item* it) { cur_scope_ = it->lscope; return follow_copies(it->body, true, copies); })) continue;
            std::erase_if(copies, [&](const Copy& c) {
                if (!takes_part(c) || rw.writes.contains(c.from.sig->id)) return true;
                if (!rw.reads.contains(c.to.sig->id)) return false;
                const auto* read = rw.reads.ranges(c.to.sig->id); // The block may read what it has written
                return !read || std::ranges::any_of(*read, [&](const auto& bits) { return bits.first < c.to.lo + c.to.w && bits.second > c.to.lo; });
            });
            if (!copies.empty()) block_copies_.push_back({std::move(block), std::move(copies)});
        }
        const auto links = [&](auto&& use) {
            for (const auto& a : assignments)
                for (const auto& [at, from] : a.sources.copies) use(Bits{a.target.sig, a.target.lo + at, from.w}, from);
            for (const auto& [block, copies] : block_copies_)
                for (const Copy& c : copies) use(c.to, c.from);
        };
        std::map<int, std::set<uint32_t>> cuts;
        for (;;) {
            cuts.clear();
            const auto cut = [&](const Sig* s, int64_t at) {
                return at > 0 && at < s->w && records.contains(s->id) && cuts[s->id].insert(static_cast<uint32_t>(at)).second;
            };
            for (int id : records)
                for (const auto& [lo, hi] : written.at(id)) { cut(open.at(id), lo); cut(open.at(id), hi); }
            links([&](const Bits& to, const Bits& from) {
                if (!records.contains(to.sig->id) || !records.contains(from.sig->id)) return;
                for (const Bits& b : {to, from}) { cut(b.sig, b.lo); cut(b.sig, int64_t{b.lo} + b.w); }
            });
            for (bool more = true; more;) {
                more = false;
                links([&](const Bits& to, const Bits& from) {
                    const auto pass = [&](const Bits& a, const Bits& b) {
                        const auto known = cuts.find(a.sig->id);
                        if (known == cuts.end() || !records.contains(b.sig->id)) return;
                        const std::vector<uint32_t> inside(known->second.upper_bound(a.lo), known->second.lower_bound(a.lo + a.w));
                        for (uint32_t c : inside) more |= cut(b.sig, int64_t{c} - a.lo + b.lo);
                    };
                    pass(from, to);
                    pass(to, from);
                });
            }
            // Single bits of a wide vector cost more apart than together.
            size_t dropped = 0;
            for (const auto& [id, at] : cuts)
                if (at.size() + 1 > open.at(id)->w / 8) dropped += records.erase(id);
            if (!dropped) break;
        }
        for (int id : records) {
            const auto at = cuts.find(id);
            if (at == cuts.end() || at->second.empty()) continue;
            int64_t from = 0;
            for (uint32_t to : at->second) { split[id].emplace_back(from, to); from = to; }
            split[id].emplace_back(from, open.at(id)->w);
        }
        std::map<const Item*, std::set<uint32_t>> result;
        for (const auto& a : assignments) {
            const auto pieces = split.find(a.target.sig->id);
            if (pieces == split.end()) continue;
            auto at = part_bounds(a.target, a.sources, pieces->second);
            if (at.size() > 2) result[a.item] = std::move(at);
        }
        return result;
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
