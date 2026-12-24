// Recognizes state machines, for state and transition coverage.
#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "coverage.hpp"
#include "coverage_graph.hpp"

namespace velosim::compiler::coverage {

/// A module that only registers its input, named by a configuration directive. All members are port names, except
/// `reset_value`, which is a parameter.
struct RegisterModule {
    std::string data, output, clock, reset, reset_value;
};

struct MachineArc {
    enum class From { State, Reset, Default } from = From::State;
    size_t source = 0, target = 0; ///< Indexes of states.
};

struct Machine {
    Node* variable = nullptr; ///< Holds the current state.
    Node* site = nullptr;     ///< The statement that chooses the next state.
    Node* trigger = nullptr;  ///< Clocked process that updates the state.
    Node* reset = nullptr;
    bool reset_low = false;
    struct State { std::string label; CoverageValue value; };
    std::vector<State> states;
    std::vector<MachineArc> arcs;
};

struct MachineQuery {
    const CoverageTypes& types;
    const std::map<std::string, RegisterModule>& registers;
    std::function<bool(const Node*)> conditional; ///< Whether default branches of this variable count as transitions.
};

/// The state machines of one scope, which is a module instance or a generate block.
///
/// Three forms are recognized, each with a case statement or a chain of ifs that compares one variable with constants:
/// in the clocked process of that variable, or in combinational logic that computes the next value of a register, which
/// is another process or an instance of a `RegisterModule`.
std::vector<Machine> find_machines(Node* scope, const MachineQuery& query);

} // namespace velosim::compiler::coverage
