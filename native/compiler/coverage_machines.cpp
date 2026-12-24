#include "coverage_machines.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <sstream>

namespace velosim::compiler::coverage {
namespace {

bool is_block(const Node* n) { return n->object_type() == OT::Begin || n->object_type() == OT::NamedBegin; }
bool is_if(const Node* n) { return n && (n->object_type() == OT::IfStmt || n->object_type() == OT::IfElse); }

/// Statements in order, without the blocks around them.
void flatten(Node* n, std::vector<Node*>& out) {
    if (!n || n->object_type() == OT::NullStmt) return;
    if (!is_block(n)) { out.push_back(n); return; }
    for (Node* s : list(n, "Stmts")) flatten(s, out);
}
std::vector<Node*> flat(Node* n) {
    std::vector<Node*> out;
    flatten(n, out);
    return out;
}
Node* first(Node* n) {
    const auto all = flat(n);
    return all.empty() ? nullptr : all[0];
}
Node* then_arm(const Node* n) { return ref(n, "VpiStmt"); }
Node* else_arm(const Node* n) { return n->object_type() == OT::IfElse ? ref(n, "VpiElseStmt") : nullptr; }

bool is_operation(const Node* n, int64_t type) {
    return n && n->object_type() == OT::Operation && n->get_field_int("VpiOpType") == type;
}

std::string hex(const CoverageValue& value) {
    std::ostringstream out;
    out << std::hex;
    size_t word = value.size();
    while (word > 1 && value[word - 1] == 0) --word;
    out << value[word - 1];
    while (--word > 0) {
        out.width(16);
        out.fill('0');
        out << value[word - 1];
    }
    return out.str();
}

class Finder {
public:
    Finder(Node* scope, const MachineQuery& query) : scope_(scope), query_(query) {}

    std::vector<Machine> run() {
        for (Node* a : list(scope_, "Cont_assigns")) note_alias(ref(a, "Lhs"), ref(a, "Rhs"), aliases_);
        std::vector<Node*> clocked, combinational;
        for (Node* p : list(scope_, "Process")) {
            if (p->object_type() != OT::Always) continue;
            const Node* const body = ref(p, "Stmt");
            const bool waits = body && body->object_type() == OT::EventControl;
            if (waits && has_edge(ref(body, "VpiCondition"))) clocked.push_back(p);
            else if (!waits ? p->get_field_int("VpiAlwaysType") == 2 : only_levels(ref(body, "VpiCondition"))) combinational.push_back(p);
        }
        for (Node* p : clocked)
            if (auto r = match_register(p); r && !std::any_of(registers_.begin(), registers_.end(), [&](const Register& other) { return other.state == r->state; }))
                registers_.push_back(std::move(*r));
        for (Node* m : list(scope_, "Modules"))
            if (auto r = match_instance(m)) registers_.push_back(std::move(*r));
        for (Node* p : clocked) one_process(p);
        for (Node* p : combinational) next_state_process(p);
        return std::move(machines_);
    }

private:
    /// A clocked variable and the expression it takes its next value from.
    struct Register {
        Node* state = nullptr;
        Node* next = nullptr;
        Node* trigger = nullptr;
        Node* reset = nullptr;
        bool reset_low = false;
        std::vector<Node*> reset_values;
    };
    struct Comparison {
        Node* variable = nullptr;
        Node* value = nullptr;
        CoverageValue bits;
    };
    struct Aliases {
        std::map<const Node*, Comparison> known;
        std::set<const Node*> ambiguous;
    };
    struct Branch {
        Node* body = nullptr;
        std::vector<Node*> values; ///< Source states. Empty for the default.
    };
    /// A case statement or chain of ifs that selects on one variable.
    struct Dispatch {
        Node* site = nullptr;
        Node* variable = nullptr;
        std::vector<Branch> branches;
    };

    Node* const scope_;
    const MachineQuery& query_;
    Aliases aliases_;
    std::vector<Register> registers_;
    std::vector<Machine> machines_;
    std::set<const Node*> paired_;

    // ---- expressions ----
    /// The variable that an expression names as a whole.
    Node* variable(Node* n) const {
        if (!n) return nullptr;
        if (n->object_type() != OT::RefObj && n->object_type() != OT::PartSelect) return nullptr;
        Node* const actual = ref(n, "Actual_group");
        if (!actual) return nullptr;
        switch (actual->object_type()) {
            case OT::LogicVar: case OT::BitVar: case OT::EnumVar: case OT::IntVar: case OT::IntegerVar: case OT::ByteVar:
            case OT::ShortIntVar: case OT::LongIntVar: case OT::StructVar: case OT::PackedArrayVar: case OT::LogicNet: case OT::EnumNet: break;
            default: return nullptr;
        }
        if (n->object_type() == OT::PartSelect && query_.types.width(n) != query_.types.width(actual)) return nullptr;
        return actual;
    }
    std::optional<CoverageValue> constant(Node* n, const Node* state) const {
        return n ? query_.types.constant(n, query_.types.width(const_cast<Node*>(state))) : std::nullopt;
    }
    std::optional<Comparison> comparison(Node* n) const {
        if (!is_operation(n, op::Eq) && !is_operation(n, op::CaseEq)) return std::nullopt;
        const auto sides = list(n, "Operands");
        for (const bool swapped : {false, true}) {
            Node* side = sides[swapped];
            if (is_operation(side, op::Add) || is_operation(side, op::Sub))
                if (const auto parts = list(side, "Operands"); parts.size() == 2)
                    if (const auto zero = constant(parts[1], parts[0]); zero && std::all_of(zero->begin(), zero->end(), [](uint64_t w) { return w == 0; })) side = parts[0];
            Node* const v = variable(side);
            if (!v) continue;
            if (auto bits = constant(sides[!swapped], v)) return Comparison{v, sides[!swapped], std::move(*bits)};
        }
        return std::nullopt;
    }
    void note_alias(Node* target, Node* value, Aliases& aliases) const {
        const Node* const v = variable(target);
        if (!v || aliases.ambiguous.contains(v)) return;
        auto c = comparison(value);
        if (!c) return;
        const auto [known, fresh] = aliases.known.try_emplace(v, *c);
        if (fresh || (known->second.variable == c->variable && known->second.bits == c->bits)) return;
        aliases.known.erase(known);
        aliases.ambiguous.insert(v);
    }

    // ---- events ----
    static bool has_edge(const Node* event) {
        if (!event) return false;
        if (is_operation(event, op::Posedge) || is_operation(event, op::Negedge)) return true;
        if (event->object_type() != OT::Operation) return false;
        const auto parts = list(event, "Operands");
        return std::any_of(parts.begin(), parts.end(), has_edge);
    }
    static bool only_levels(const Node* event) {
        return !event || (!has_edge(event) && (event->object_type() != OT::RefObj || !ref(event, "Actual_group") ||
                                                ref(event, "Actual_group")->object_type() != OT::NamedEvent));
    }
    /// Whether a process waits for the falling edge of the signal, if it waits for one of its edges at all.
    static std::optional<bool> falling(const Node* event, const Node* signal) {
        if (!event || event->object_type() != OT::Operation) return std::nullopt;
        const auto type = event->get_field_int("VpiOpType");
        for (const Node* part : list(event, "Operands")) {
            if (type == op::Posedge || type == op::Negedge) {
                if (ref(part, "Actual_group") == signal) return type == op::Negedge;
            } else if (const auto found = falling(part, signal)) return found;
        }
        return std::nullopt;
    }

    // ---- registers ----
    /// A reset that is one signal or its inverse.
    static bool describe_reset(Node* condition, Register& r, const Finder& f) {
        bool low = false;
        while (condition && condition->object_type() == OT::Operation && list(condition, "Operands").size() == 1 &&
               (is_operation(condition, op::Not) || is_operation(condition, op::BitNeg)) && f.query_.types.width(list(condition, "Operands")[0]) == 1) {
            low = !low;
            condition = list(condition, "Operands")[0];
        }
        r.reset = f.variable(condition);
        r.reset_low = low;
        return r.reset != nullptr;
    }
    /// Constants that a reset branch loads into a variable. A branch that loads it twice is not described.
    std::vector<Node*> reset_values(Node* branch, const Node* state) const {
        std::vector<Node*> found;
        for (Node* s : flat(branch)) {
            if (s->object_type() != OT::Assignment || variable(ref(s, "Lhs")) != state) break;
            if (!constant(ref(s, "Rhs"), state)) return {};
            found.push_back(ref(s, "Rhs"));
        }
        return found.size() == 1 ? found : std::vector<Node*>{};
    }
    std::optional<Register> match_register(Node* process) const {
        Register r;
        r.trigger = process;
        const auto body = flat(ref(ref(process, "Stmt"), "Stmt"));
        if (body.size() != 1) return std::nullopt;
        const auto commit = [&](Node* s) {
            if (!s || s->object_type() != OT::Assignment) return false;
            r.state = variable(ref(s, "Lhs"));
            r.next = variable(ref(s, "Rhs"));
            return r.state && r.next;
        };
        if (is_if(body[0])) {
            if (!describe_reset(ref(body[0], "VpiCondition"), r, *this) || !commit(first(else_arm(body[0])))) return std::nullopt;
            if (Node* load = assigned(then_arm(body[0]), r.state); !load || !constant(load, r.state)) return std::nullopt;
            r.reset_values = reset_values(then_arm(body[0]), r.state);
            return r;
        }
        if (commit(body[0])) return r;
        if (body[0]->object_type() != OT::Assignment || !is_operation(ref(body[0], "Rhs"), op::Cond)) return std::nullopt;
        const auto parts = list(ref(body[0], "Rhs"), "Operands");
        r.state = variable(ref(body[0], "Lhs"));
        r.next = variable(parts[2]);
        if (!r.state || !r.next || !constant(parts[1], r.state) || !describe_reset(parts[0], r, *this)) return std::nullopt;
        r.reset_values = {parts[1]};
        return r;
    }
    static Node* clocked_process(Node* module) {
        for (Node* p : list(module, "Process")) {
            const Node* const body = ref(p, "Stmt");
            if (p->object_type() == OT::Always && body && body->object_type() == OT::EventControl && has_edge(ref(body, "VpiCondition"))) return p;
        }
        for (Node* m : list(module, "Modules"))
            if (Node* p = clocked_process(m)) return p;
        return nullptr;
    }
    static Node* port(Node* module, const std::string& name) {
        for (Node* p : list(module, "Ports"))
            if (p->name() == name) return p;
        return nullptr;
    }
    /// The edge of a port that clocks something in a module or below it.
    static std::optional<bool> port_falling(Node* module, const Node* inner) {
        if (!inner) return std::nullopt;
        for (Node* p : list(module, "Process"))
            if (const Node* body = ref(p, "Stmt"); body && body->object_type() == OT::EventControl)
                if (const auto found = falling(ref(body, "VpiCondition"), inner)) return found;
        for (Node* m : list(module, "Modules"))
            for (Node* p : list(m, "Ports"))
                if (ref(ref(p, "High_conn"), "Actual_group") == inner)
                    if (const auto found = port_falling(m, ref(ref(p, "Low_conn"), "Actual_group"))) return found;
        return std::nullopt;
    }
    std::optional<Register> match_instance(Node* module) const {
        const auto known = query_.registers.find(tail_name(module->def_name()));
        if (known == query_.registers.end()) return std::nullopt;
        const RegisterModule& roles = known->second;
        const auto outer = [&](const std::string& name) {
            Node* const p = name.empty() ? nullptr : port(module, name);
            return p ? variable(ref(p, "High_conn")) : nullptr;
        };
        Register r;
        r.state = outer(roles.output);
        r.next = outer(roles.data);
        r.trigger = clocked_process(module);
        if (!r.state || !r.next || !r.trigger || !outer(roles.clock)) return std::nullopt;
        Node* const reset = outer(roles.reset);
        if (!reset || roles.reset_value.empty()) return r;
        const auto low = port_falling(module, ref(ref(port(module, roles.reset), "Low_conn"), "Actual_group"));
        if (!low) return r;
        for (Node* assign : list(module, "Param_assigns")) {
            Node* const parameter = ref(assign, "Lhs");
            if (!parameter || parameter->name() != roles.reset_value || !constant(ref(assign, "Rhs"), r.state)) continue;
            r.reset = reset;
            r.reset_low = *low;
            r.reset_values = {ref(assign, "Rhs")};
        }
        return r;
    }

    // ---- choices of the next state ----
    std::optional<Dispatch> from_case(Node* s) const {
        Dispatch d;
        d.site = s;
        d.variable = variable(ref(s, "VpiCondition"));
        if (!d.variable) return std::nullopt;
        for (Node* item : list(s, "Case_items")) {
            const auto values = list(item, "VpiExprs");
            d.branches.push_back({ref(item, "Stmt"), {values.begin(), values.end()}});
        }
        return d;
    }
    /// Each condition must compare the variable with one more constant. Other terms joined with `and` are guards.
    std::optional<Dispatch> from_ifs(Node* s, const Aliases& aliases) const {
        Dispatch d;
        d.site = s;
        std::vector<CoverageValue> seen;
        while (is_if(s)) {
            std::optional<Comparison> found;
            std::vector<Node*> terms{ref(s, "VpiCondition")};
            while (!terms.empty()) {
                Node* const term = terms.back();
                terms.pop_back();
                if (is_operation(term, op::LogAnd) || is_operation(term, op::BitAnd)) {
                    for (Node* part : list(term, "Operands")) terms.push_back(part);
                    continue;
                }
                auto c = comparison(term);
                if (!c)
                    if (const auto alias = aliases.known.find(variable(term)); alias != aliases.known.end()) c = alias->second;
                if (c) {
                    if (found) return std::nullopt;
                    found = std::move(c);
                    continue;
                }
                for (const auto either : {op::LogOr, op::BitOr, op::RedAnd, op::RedOr, op::RedXor})
                    if (is_operation(term, either)) return std::nullopt;
            }
            if (!found || (d.variable && d.variable != found->variable) || std::find(seen.begin(), seen.end(), found->bits) != seen.end())
                return std::nullopt;
            d.variable = found->variable;
            seen.push_back(found->bits);
            d.branches.push_back({then_arm(s), {found->value}});
            s = first(else_arm(s));
        }
        // With a value for every other case, the chain is one expression and not a choice between states.
        if (s && s->object_type() == OT::Assignment) return std::nullopt;
        return d.branches.size() >= 2 ? std::optional(d) : std::nullopt;
    }
    Aliases aliases_before(const std::vector<Node*>& body, const Node* limit) const {
        Aliases aliases = aliases_;
        for (Node* s : body) {
            if (s == limit) break;
            if (s->object_type() == OT::Assignment) note_alias(ref(s, "Lhs"), ref(s, "Rhs"), aliases);
        }
        return aliases;
    }

    // ---- transitions ----
    /// The value that a branch starts by assigning to a variable.
    Node* assigned(Node* body, const Node* target) const {
        Node* const s = first(body);
        return s && s->object_type() == OT::Assignment && variable(ref(s, "Lhs")) == target ? ref(s, "Rhs") : nullptr;
    }
    /// Constants that a branch can move to: one, or two that a condition selects from.
    std::vector<Node*> targets(Node* body, const Node* target) const {
        if (Node* value = assigned(body, target)) {
            if (constant(value, target)) return {value};
            if (!is_operation(value, op::Cond)) return {};
            const auto parts = list(value, "Operands");
            if (constant(parts[1], target) && constant(parts[2], target)) return {parts[1], parts[2]};
            return {};
        }
        const auto all = flat(body);
        if (all.empty() || !is_if(all[0])) return {};
        const Node* yes = first(then_arm(all[0]));
        const Node* no = first(else_arm(all[0]));
        if (!yes || !no || yes->object_type() != OT::Assignment || no->object_type() != OT::Assignment) return {};
        Node* const held = variable(ref(yes, "Lhs"));
        if (!held || variable(ref(no, "Lhs")) != held) return {};
        // Both arms may set a temporary that the next statement copies.
        if (held != target && (all.size() < 2 || all[1]->object_type() != OT::Assignment || variable(ref(all[1], "Lhs")) != target ||
                               variable(ref(all[1], "Rhs")) != held))
            return {};
        if (!constant(ref(yes, "Rhs"), target) || !constant(ref(no, "Rhs"), target)) return {};
        return {ref(yes, "Rhs"), ref(no, "Rhs")};
    }

    // ---- machines ----
    static std::string parameter_name(const Node* value) {
        const Node* const actual = ref(value, "Actual_group");
        return actual && actual->object_type() == OT::Parameter ? actual->name() : "";
    }
    /// Adds a state seen in the code. Fails if two parameters name the same value.
    bool add_state(Machine& m, Node* value) const {
        auto bits = constant(value, m.variable);
        if (!bits) return false;
        const std::string name = parameter_name(value);
        const auto literal = [&] {
            return std::to_string(query_.types.width(m.variable)) + (query_.types.is_signed(m.variable) ? "'sh" : "'h") + hex(*bits);
        };
        const auto known = std::find_if(m.states.begin(), m.states.end(), [&](const auto& s) { return s.value == *bits; });
        if (known == m.states.end()) m.states.push_back({name.empty() ? literal() : name, *bits});
        else if (!name.empty() && known->label != name) {
            if (known->label != literal()) return false;
            known->label = name;
        }
        return true;
    }
    static Node* enumeration(const Node* variable) {
        Node* const type = resolved_type(ref(variable, "Typespec"));
        return type && type->object_type() == OT::EnumTypespec ? type : nullptr;
    }
    bool find_states(Machine& m, const Dispatch& d, const Node* target, const Register& r) const {
        if (const Node* type = enumeration(m.variable)) {
            for (Node* item : list(type, "Enum_consts"))
                if (auto bits = constant(item, m.variable)) m.states.push_back({item->name(), std::move(*bits)});
            return m.states.size() >= 2;
        }
        for (Node* value : r.reset_values)
            if (!add_state(m, value)) return false;
        for (const auto& branch : d.branches) {
            for (Node* value : branch.values)
                if (!add_state(m, value)) return false;
            if (!assigned(branch.body, target) && d.site->object_type() == OT::CaseStmt) continue;
            const auto to = targets(branch.body, target);
            if (to.empty()) return false;
            for (Node* value : to)
                if (!add_state(m, value)) return false;
        }
        return m.states.size() >= 2;
    }
    void add_arcs(Machine& m, const Dispatch& d, const Node* target) const {
        const auto index = [&](Node* value) -> std::optional<size_t> {
            const auto bits = constant(value, m.variable);
            for (size_t i = 0; bits && i < m.states.size(); ++i)
                if (m.states[i].value == *bits) return i;
            return std::nullopt;
        };
        for (const auto& branch : d.branches) {
            if (branch.values.empty() && !query_.conditional(m.variable)) continue;
            for (Node* to : targets(branch.body, target)) {
                const auto end = index(to);
                if (!end) continue;
                if (branch.values.empty()) m.arcs.push_back({MachineArc::From::Default, 0, *end});
                for (Node* from : branch.values)
                    if (const auto begin = index(from)) m.arcs.push_back({MachineArc::From::State, *begin, *end});
            }
        }
    }
    void add_machine(const Dispatch& d, const Node* target, const Register& r) {
        Machine m;
        m.variable = r.state;
        m.site = d.site;
        m.trigger = r.trigger;
        m.reset = r.reset;
        m.reset_low = r.reset_low;
        if (!find_states(m, d, target, r)) return;
        const auto known = std::find_if(machines_.begin(), machines_.end(), [&](const Machine& other) { return other.variable == r.state; });
        if (known != machines_.end()) { add_arcs(*known, d, target); return; }
        for (Node* value : r.reset_values)
            for (size_t i = 0; i < m.states.size(); ++i)
                if (m.states[i].value == constant(value, m.variable)) m.arcs.push_back({MachineArc::From::Reset, 0, i});
        add_arcs(m, d, target);
        machines_.push_back(std::move(m));
    }

    /// A clocked process that both holds and computes the state. Only its first machine counts.
    void one_process(Node* process) {
        const auto body = flat(ref(ref(process, "Stmt"), "Stmt"));
        struct Candidate { Node* s; Node* reset_test; };
        std::vector<Candidate> candidates;
        if (!body.empty() && is_if(body[0]))
            if (Node* inner = first(else_arm(body[0]))) candidates.push_back({inner, body[0]});
        for (Node* s : body) candidates.push_back({s, nullptr});
        for (const bool chains : {false, true})
            for (const auto& [s, reset_test] : candidates) {
                std::optional<Dispatch> d;
                if (!chains && s->object_type() == OT::CaseStmt) d = from_case(s);
                else if (chains && is_if(s)) d = from_ifs(s, aliases_before(body, reset_test ? reset_test : s));
                if (!d) continue;
                if (chains && !std::all_of(d->branches.begin(), d->branches.end(), [&](const Branch& b) { return direct(b, d->variable); })) continue;
                Register r;
                r.state = r.next = d->variable;
                r.trigger = process;
                if (reset_test && describe_reset(ref(reset_test, "VpiCondition"), r, *this)) r.reset_values = reset_values(then_arm(reset_test), r.state);
                add_machine(*d, d->variable, r);
                return;
            }
    }
    /// Whether a branch does no more than choose the next state.
    bool direct(const Branch& b, const Node* target) const {
        if (targets(b.body, target).empty()) return false;
        Node* const s = first(b.body);
        return !is_if(s) || (flat(then_arm(s)).size() == 1 && flat(else_arm(s)).size() == 1 && assigned(then_arm(s), target));
    }

    /// Whether `next` starts out as a copy of `state`, and nothing else is assigned to it before `limit`.
    bool holds_by_default(const std::vector<Node*>& body, const Node* limit, const Register& r) const {
        int copies = 0;
        for (const Node* s : body) {
            if (s == limit) break;
            if (s->object_type() != OT::Assignment || variable(ref(s, "Lhs")) != r.next) continue;
            if (variable(ref(s, "Rhs")) != r.state || copies++) return false;
        }
        return copies == 1;
    }
    /// Combinational logic that computes the next value of a register.
    void next_state_process(Node* process) {
        Node* top = ref(process, "Stmt");
        if (top && top->object_type() == OT::EventControl) top = ref(top, "Stmt");
        const auto body = flat(top);
        for (const bool chains : {false, true})
            for (Node* s : body) {
                std::optional<Dispatch> d;
                if (!chains && s->object_type() == OT::CaseStmt) d = from_case(s);
                else if (chains && is_if(s)) d = from_ifs(s, aliases_before(body, s));
                if (!d) continue;
                const Register* match = nullptr;
                for (const auto& r : registers_) {
                    if (d->variable == r.next ? !holds_by_default(body, s, r) : d->variable != r.state) continue;
                    const auto moves = [&](const Branch& b) {
                        if (chains) return direct(b, r.next);
                        return (!b.values.empty() || query_.conditional(r.state)) && !targets(b.body, r.next).empty();
                    };
                    if (chains ? std::all_of(d->branches.begin(), d->branches.end(), moves) : std::any_of(d->branches.begin(), d->branches.end(), moves)) match = &r;
                }
                if (!match || !paired_.insert(match->state).second) continue;
                add_machine(*d, match->next, *match);
                return;
            }
    }
};

} // namespace

std::vector<Machine> find_machines(Node* scope, const MachineQuery& query) { return Finder(scope, query).run(); }

} // namespace velosim::compiler::coverage
