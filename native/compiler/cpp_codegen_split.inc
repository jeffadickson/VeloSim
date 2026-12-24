// Included inside class Gen.
//
// One if or case statement may set several unrelated variables. As one item it links the
// inputs of each variable to the readers of all the others, which can close a loop that the
// design doesn't have. Such a statement is emitted once per variable instead, and each copy
// leaves out whatever only concerns the others. That evaluates the conditions more than once,
// so it is done only where it takes logic out of a settle loop.

using Targets = std::unordered_map<Node*, std::set<int>>; // what each statement assigns

// Whether evaluating an expression only reads variables.
bool only_reads(Node* n, unsigned depth = 0) {
    if (!n) return true;
    if (depth > 64) return false;
    switch (n->object_type()) {
        case OT::Constant:
        case OT::RefObj:
            return true;
        case OT::Operation: {
            const int64_t op = n->get_field_int("VpiOpType");
            if (op == V::VpiAssignmentOp || op == V::VpiPreIncOp || op == V::VpiPreDecOp || op == V::VpiPostIncOp || op == V::VpiPostDecOp)
                return false;
            return std::ranges::all_of(lst(n, "Operands"), [&](Node* o) { return only_reads(o, depth + 1); });
        }
        case OT::BitSelect:
            return only_reads(ref1(n, "VpiIndex"), depth + 1);
        case OT::PartSelect:
            return true;
        case OT::IndexedPartSelect:
            return only_reads(ref1(n, "Base_expr"), depth + 1);
        default:
            return false;
    }
}

// Collects what a statement assigns. False if it does anything else that a copy would repeat.
bool find_targets(Node* s, Targets& found, unsigned depth = 0) {
    if (!s) return true;
    if (depth > 64) return false;
    std::set<int> own;
    const auto child = [&](Node* c) {
        if (!find_targets(c, found, depth + 1)) return false;
        if (c) own.insert(found[c].begin(), found[c].end());
        return true;
    };
    switch (s->object_type()) {
        case OT::Begin:
            if (!lst(s, "Variables").empty() || !std::ranges::all_of(lst(s, "Stmts"), child)) return false;
            break;
        case OT::IfStmt:
        case OT::IfElse:
            if (s->get_field_int("VpiQualifier") || !only_reads(ref1(s, "VpiCondition")) ||
                !child(ref1(s, "VpiStmt")) || !child(ref1(s, "VpiElseStmt"))) return false;
            break;
        case OT::CaseStmt:
            if (s->get_field_int("VpiQualifier") || !only_reads(ref1(s, "VpiCondition"))) return false;
            for (Node* item : lst(s, "Case_items"))
                if (!std::ranges::all_of(lst(item, "VpiExprs"), [&](Node* e) { return only_reads(e); }) || !child(ref1(item, "Stmt"))) return false;
            break;
        case OT::Assignment: {
            Node* const lhs = ref1(s, "Lhs");
            const int64_t op = s->get_field_int("VpiOpType");
            if (!lhs || !s->get_field_bool("VpiBlocking") || (op != 0 && op != V::VpiAssignmentOp) || ref1(s, "Delay_control") ||
                ref1(s, "Event_control") || !only_reads(lhs) || !only_reads(ref1(s, "Rhs"))) return false;
            const Sig* target = nullptr;
            if (lhs->object_type() == OT::RefObj) target = resolve_ref(lhs).sig;
            else if (lhs->object_type() != OT::Constant && lhs->object_type() != OT::Operation) target = base_of(lhs).sig;
            if (!target || target->local || target->vkind) return false;
            own.insert(target->id);
            break;
        }
        default:
            return false;
    }
    found[s] = std::move(own);
    return true;
}

// The copies of an item, one per variable, or nothing if it can't be split.
std::vector<std::unique_ptr<Item>> split_item(const Item& it) {
    std::vector<std::unique_ptr<Item>> copies;
    if (it.k != IK::Comb || it.rw.writes.size() < 2 || it.rw.writes.size() > 16 || intersects(it.rw.reads, it.rw.writes)) return copies;
    Targets targets;
    Node* const scope = std::exchange(cur_scope_, it.lscope);
    const bool possible = find_targets(it.body, targets);
    cur_scope_ = scope;
    if (!possible) return copies;
    for (int target : targets[it.body]) {
        auto copy = std::make_unique<Item>(it);
        for (const auto& [statement, ids] : targets)
            if (!ids.contains(target)) copy->left_out.insert(statement);
        copies.push_back(std::move(copy));
    }
    if (copies.size() < 2) copies.clear();
    return copies;
}

// Splits the statements in settle loops, and keeps the result if it takes logic out of a loop.
void split_loops() {
    if (!cyclic_ || cov_active_ || process_type_ || opts_.four_state || opts_.threads != 1 || any_force_) return;
    const size_t before = loop_of_.size();
    std::vector<std::unique_ptr<Item>> whole = std::move(items_);
    items_.clear();
    std::vector<std::pair<size_t, size_t>> pieces; // first copy and count, per original item
    std::unordered_map<int, int> shift;            // of the position within a block
    bool any = false;
    for (size_t i = 0; i < whole.size(); ++i) {
        auto copies = loop_of_.contains(static_cast<int>(i)) ? split_item(*whole[i]) : std::vector<std::unique_ptr<Item>>{};
        const int gidx = whole[i]->gidx;
        const int grp = whole[i]->grp;
        pieces.emplace_back(items_.size(), copies.size());
        if (copies.empty()) {
            if (grp >= 0) whole[i]->gidx += shift[grp];
            items_.push_back(std::move(whole[i]));
            continue;
        }
        any = true;
        const int block = grp >= 0 ? grp : next_grp_++;
        for (size_t c = 0; c < copies.size(); ++c) {
            copies[c]->grp = block;
            copies[c]->gidx = gidx + shift[block] + static_cast<int>(c);
            gen_item(*copies[c]);
            use_sources(copies[c]->rw);
            items_.push_back(std::move(copies[c]));
        }
        shift[block] += static_cast<int>(copies.size()) - 1;
    }
    const auto order_again = [&] {
        cyclic_ = false;
        cyc_left_.clear();
        loop_of_.clear();
        res_.stats.static_items = 0;
        for (size_t i = 0; i < items_.size(); ++i) items_[i]->idx_or_id = static_cast<int>(i);
        topo_order();
    };
    if (any) order_again();
    if (any && loop_of_.size() < before) return;
    for (size_t i = 0; i < whole.size(); ++i)
        if (!pieces[i].second) whole[i] = std::move(items_[pieces[i].first]);
    items_ = std::move(whole);
    if (any) order_again();
}
