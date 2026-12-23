// Included inside Gen. Expand only bounded temporal compositions.
// A path is a conjunction of sampled leaves indexed by relative clock tick.
// Alternatives keep distinct endpoints so overlapping attempts are independent.
    using SvaPath = std::vector<std::pair<int, int>>;
    using SvaPaths = std::vector<SvaPath>;
    std::unordered_set<Node*> expanding_sequences_;

    bool requires_paths(Node* n) {
        if (n && n->object_type() == OT::SequenceInst) return true;
        if (!n || n->object_type() != OT::Operation) return false;
        const auto t = n->get_field_int("VpiOpType");
        if (t == V::VpiThroughoutOp || t == V::VpiIntersectOp || t == V::VpiFirstMatchOp ||
            t == V::VpiWithinOp) return true;
        if (t == V::VpiLogAndOp || t == V::VpiLogOrOp || t == V::VpiCycleDelayOp) {
            for (auto* op : lst(n, "Operands")) {
                if (requires_paths(op)) return true;
                if (t != V::VpiCycleDelayOp && op && op->object_type() == OT::Operation &&
                    (op->get_field_int("VpiOpType") == V::VpiCycleDelayOp ||
                     op->get_field_int("VpiOpType") == V::VpiConsecRepeatOp)) return true;
            }
        }
        return false;
    }

    SvaPaths finite_paths(Node* n, int& budget) {
        auto reject = [&]() -> SvaPaths {
            if (sva_ctx_->ok) unsupported(n, "sequence composition requires finite nonempty operands within expansion budget");
            sva_ctx_->ok = false;
            return {};
        };
        if (!n || --budget < 0) return reject();
        if (n->object_type() == OT::SequenceInst) {
            auto* decl = ref1(n, "Sequence_decl");
            auto* body = decl ? ref1(decl, "Sequence_expr_multiclock_group") : nullptr;
            if (!body || !expanding_sequences_.insert(decl).second) return reject();
            auto paths = finite_paths(body, budget);
            expanding_sequences_.erase(decl);
            return paths;
        }
        if (n->object_type() != OT::Operation) return {{{0, sva_leaf(n)}}};
        const auto t = n->get_field_int("VpiOpType");
        auto ops = lst(n, "Operands");
        if (t == V::VpiFirstMatchOp) {
            if (ops.size() != 1) return reject();
            auto paths = finite_paths(ops[0], budget);
            // All paths finish on the same tick. Variable-length first_match
            // needs cancellation scoped to a particular start tick.
            for (const auto& p : paths)
                if (p.back().first != paths.front().back().first) return reject();
            return paths;
        }
        const bool delay = t == V::VpiCycleDelayOp;
        const bool repeat = t == V::VpiConsecRepeatOp;
        if (!delay && !repeat && !requires_paths(n)) return {{{0, sva_leaf(n)}}};
        if (ops.size() != 2 && !(delay && ops.size() == 3)) return reject();
        int lo = 0, hi = 0;
        if (delay || repeat) {
            auto* range = ops[repeat ? 1 : ops.size() - 2];
            if (!range) return reject();
            auto limit = [&](Node* bound) {
                if (!bound || bound->object_type() != OT::Constant) return -1;
                if (bound->get_field_string("VpiValue") == "STRING:$") return -1;
                auto value = parse_const(bound);
                if (!value.ok || value.w > 64 || value.v() > 1024 ||
                    std::any_of(value.b4.begin(), value.b4.end(), [](auto word){ return word != 0; })) return -1;
                return static_cast<int>(value.v());
            };
            lo = limit(ref1(range, "Left_expr"));
            auto* right = ref1(range, "Right_expr");
            hi = right ? limit(right) : lo;
            if (lo < (repeat ? 1 : 0) || hi < lo) return reject();
        }
        SvaPaths result;
        if (repeat) {
            auto base = finite_paths(ops[0], budget);
            if (base.size() != 1 || base[0].size() != 1 || base[0][0].first) return reject();
            for (int count = lo; count <= hi; ++count) {
                if ((budget -= count) < 0) return reject();
                auto& p = result.emplace_back();
                for (int j = 0; j < count; ++j) p.emplace_back(j, base[0][0].second);
            }
            return result;
        }
        auto left = delay && ops.size() == 2 ? SvaPaths{SvaPath{}} : finite_paths(ops[0], budget);
        auto right = finite_paths(ops.back(), budget);
        if (t == V::VpiLogOrOp) {
            left.insert(left.end(), right.begin(), right.end());
            return left;
        }
        for (const auto& a : left) for (const auto& b : right) {
            if (--budget < 0) return reject();
            const int x = a.empty() ? 0 : a.back().first, y = b.back().first;
            if (t == V::VpiIntersectOp && x != y) continue;
            if (t == V::VpiWithinOp && x > y) continue;
            if (t == V::VpiThroughoutOp && x != 0) return reject();
            const int last = t == V::VpiWithinOp ? y - x : hi;
            for (int d = lo; d <= last; ++d) {
                const int from = t == V::VpiWithinOp ? d : 0;
                const int to = t == V::VpiThroughoutOp ? y : from;
                const auto cost = b.size() + a.size() * size_t(to - from + 1);
                if (cost > size_t(budget)) return reject();
                budget -= static_cast<int>(cost);
                auto& path = result.emplace_back();
                for (int i = from; i <= to; ++i)
                    for (auto [cycle, id] : a) path.emplace_back(cycle + i, id);
                for (auto [cycle, id] : b) path.emplace_back(cycle + (delay ? x + d : 0), id);
                std::stable_sort(path.begin(), path.end());
            }
        }
        return result;
    }

    void compose_sequence(Node* n, std::vector<SvaStep>& steps) {
        int budget = 8192;
        auto paths = finite_paths(n, budget);
        if (!sva_ctx_->ok) return;
        if (paths.empty()) {
            // Disjoint intersect endpoints cannot produce a match. Fail a
            // consequent immediately and never start an implication from it.
            auto id = static_cast<int>(sva_ctx_->leaves.size());
            sva_ctx_->leaves.emplace_back("[](const std::vector<uint64_t>&) -> bool { return false; }");
            steps.push_back({0, 0, id, 1, 1});
        }
        for (const auto& path : paths) {
            int prev = 0;
            for (auto [cycle, id] : path) {
                steps.push_back({cycle - prev, cycle - prev, id, 1, 1});
                prev = cycle;
            }
            steps.back().terminal = true;
        }
    }
