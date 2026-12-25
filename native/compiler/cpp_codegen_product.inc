    // ---- Checksums as matrix products ----
    // A CRC or scrambler computes each bit as the parity of its input under a constant mask of its own:
    //     assign state[n] = ^({data, state} & mask_n);
    // Together the bits are a matrix times a vector over single bits. Small tables, indexed by four input bits at a
    // time, hold the sums of the matrix columns, so that all bits come out of one short run of lookups.
    struct Product {
        Node* input = nullptr; // The operand without the mask
        uint32_t w = 0;        // Its width
        Sig* target = nullptr;
        int64_t low = 0;       // The first bit computed
        std::vector<std::vector<uint64_t>> rows; // The masks, from there on
    };
    std::unordered_map<const Item*, Product> products_;
    std::map<std::string, std::string> product_tables_; // Name of each table, by its definition

    // The words of a constant in generated code: a number, or a wide value made of numbers.
    static std::optional<std::vector<uint64_t>> constant_words(std::string_view text, uint32_t w) {
        constexpr std::string_view wide = "::fromw(", narrow = "static_cast<uint64_t>(";
        const auto blank = [](char c) { return c == ' ' || c == '\n'; };
        while (!text.empty() && blank(text.front())) text.remove_prefix(1);
        while (!text.empty() && blank(text.back())) text.remove_suffix(1);
        while (text.starts_with("static_cast<") && text.ends_with(')')) {
            const size_t open = text.find(">(");
            if (open == std::string_view::npos) return std::nullopt;
            text = text.substr(open + 2, text.size() - open - 3);
        }
        if (text.starts_with("vsim_rt::Wide<") && text.ends_with(')') && text.find(wide) != std::string_view::npos) {
            text.remove_prefix(text.find(wide) + wide.size());
            text.remove_suffix(1);
        }
        std::vector<uint64_t> words;
        while (!text.empty()) {
            const size_t comma = std::min(text.find(", "), text.size());
            std::string_view number = text.substr(0, comma);
            text.remove_prefix(std::min(comma + 2, text.size()));
            if (!number.starts_with("0x") || !number.ends_with("ULL")) return std::nullopt;
            number = number.substr(2, number.size() - 5);
            uint64_t value = 0;
            if (const auto read = std::from_chars(number.data(), number.data() + number.size(), value, 16); read.ptr != number.data() + number.size()) return std::nullopt;
            words.push_back(value);
        }
        if (words.empty() || words.size() > (w + 63) / 64) return std::nullopt;
        words.resize((w + 63) / 64, 0);
        return words;
    }

    // Finds such bits after the first pass. The first item of each run computes them all.
    void find_products() {
        if (!may_drop_wires()) return;
        std::unordered_map<int, const Item*> writer; // The only item that writes a signal
        for (const auto& it : items_)
            for (int w : it->rw.writes)
                if (const auto [known, fresh] = writer.emplace(w, it.get()); !fresh) known->second = nullptr;
        for (const auto& f : fns_)
            for (int w : f->rwset.writes) writer[w] = nullptr;
        const auto mask = [&](Node* n, Node* scope, uint32_t w) -> std::optional<std::vector<uint64_t>> {
            if (!n || n->object_type() != OT::RefObj) return std::nullopt;
            Node* const outer = std::exchange(cur_scope_, scope);
            const Sig* s = resolve_ref(n).sig;
            cur_scope_ = outer;
            if (!s || s->w != w || !plain_wire(*s)) return std::nullopt;
            const auto by = writer.find(s->id);
            if (by == writer.end() || !by->second || !by->second->rw.reads.empty() || (by->second->k != IK::Cont && by->second->k != IK::Bind)) return std::nullopt;
            const std::string_view value = only_assignment(by->second->code, s->cpp);
            return value.empty() ? std::nullopt : constant_words(value, w);
        };
        struct Bit { Item* item; Node* input; std::vector<uint64_t> row; };
        struct Bits { Sig* target; uint32_t w; RW rw; std::map<int64_t, Bit> bits; bool twice = false; };
        std::map<std::pair<int, std::string>, Bits> found; // By target and input
        std::unordered_map<int, Sig*> sigs;
        for (const auto& s : sigs_) sigs[s->id] = s.get();
        for (const auto& it : items_) {
            if (it->k != IK::Cont || it->prim || it->net >= 0 || it->grp >= 0 || it->rw.writes.size() != 1 || (it->continuous && ref1(it->continuous, "Delay"))) continue;
            if (!it->rhs || it->rhs->object_type() != OT::Operation || it->rhs->get_field_int("VpiOpType") != V::VpiUnaryXorOp) continue;
            const auto inner = lst(it->rhs, "Operands");
            if (inner.size() != 1 || inner[0]->object_type() != OT::Operation || inner[0]->get_field_int("VpiOpType") != V::VpiBitAndOp) continue;
            const auto operands = lst(inner[0], "Operands");
            const auto target = sigs.find(*it->rw.writes.begin());
            const auto* bits = it->rw.writes.ranges(*it->rw.writes.begin());
            if (operands.size() != 2 || target == sigs.end() || target->second->nba || target->second->vkind || target->second->forced ||
                !bits || bits->size() != 1 || bits->front().second != bits->front().first + 1) continue;
            Node* const outer = std::exchange(cur_scope_, it->rscope);
            const uint32_t w = self(inner[0]).w, left = self(operands[0]).w, right = self(operands[1]).w;
            cur_scope_ = outer;
            if (left != w || right != w) continue;
            for (const auto& [m, x] : {std::pair(operands[1], operands[0]), std::pair(operands[0], operands[1])}) {
                auto row = mask(m, it->rscope, w);
                if (!row) continue;
                RW rw;
                const std::string input = product_input(*it, x, w, rw);
                if (!pure_input(input) || intersects(rw.reads, it->rw.writes) || !rw.writes.empty()) break;
                Bits& all = found.try_emplace({target->first, input}, Bits{target->second, w, rw, {}, false}).first->second;
                all.twice |= !all.bits.emplace(bits->front().first, Bit{it.get(), x, std::move(*row)}).second;
                break;
            }
        }
        constexpr size_t fewest = 8; // Fewer bits cost less one by one
        for (auto& [key, all] : found) {
            if (all.twice) continue;
            for (auto from = all.bits.begin(); from != all.bits.end();) {
                auto to = from;
                Product p{from->second.input, all.w, all.target, from->first, {}};
                for (int64_t bit = from->first; to != all.bits.end() && to->first == bit && p.rows.size() < 64; ++to, ++bit) p.rows.push_back(to->second.row);
                if (p.rows.size() >= fewest) {
                    Item& first = *from->second.item;
                    first.rw = RW{};
                    first.rw.reads = all.rw.reads;
                    first.rw.writes.insert_bits(all.target->id, p.low, static_cast<uint32_t>(p.rows.size()));
                    for (auto bit = std::next(from); bit != to; ++bit) {
                        bit->second.item->is_shared_copy = true;
                        bit->second.item->code.clear();
                        bit->second.item->rw = RW{};
                    }
                    products_.emplace(&first, std::move(p));
                }
                from = to;
            }
        }
    }

    // Only reads variables, so that computing it once is the same as computing it for every bit.
    static bool pure_input(std::string_view text) {
        for (const std::string_view other : {" = ", "++", "--", "[&]", ";", "vsim_rand"})
            if (text.find(other) != std::string_view::npos) return false;
        return true;
    }

    std::string product_input(Item& it, Node* input, uint32_t w, RW& rw) {
        const auto saved = std::make_tuple(settle_item_, cur_item_, cur_rw_, cur_scope_, track_);
        cur_item_ = &it;
        cur_rw_ = &rw;
        cur_scope_ = it.rscope;
        track_ = false;
        std::string text = gen(input, w, self(input).s);
        std::tie(settle_item_, cur_item_, cur_rw_, cur_scope_, track_) = saved;
        return text;
    }

    void gen_product(Item& it, const Product& p) {
        const std::string type = stype(static_cast<uint32_t>(p.rows.size()));
        std::string table = "vsim_rt::BitProduct<" + std::to_string(p.w) + ", " + type + ", " + std::to_string(p.rows.size()) + ">{{{";
        for (const auto& row : p.rows) {
            table += "{";
            for (uint64_t word : row) table += lit(word) + ", ";
            table += "}, ";
        }
        table += "}}}";
        const std::string& name = product_tables_.emplace(table, "product" + std::to_string(product_tables_.size()) + "_").first->second;
        const std::string value = "static_cast<uint64_t>(vsim_rt::bit_product(" + name + ", " + product_input(it, p.input, p.w, it.rw) + "))";
        LV whole;
        whole.sig = p.target;
        whole.w = p.target->w;
        const uint32_t bits = static_cast<uint32_t>(p.rows.size());
        emit_store(bits == whole.w ? whole : compose(whole, std::to_string(p.low), bits), value, false, true, it.code, 2);
    }

    // The tables, for the class of the model.
    std::string product_members() const {
        std::string o;
        for (const auto& [table, name] : product_tables_) o += "  static constexpr auto " + name + " = " + table + ";\n";
        return o;
    }
