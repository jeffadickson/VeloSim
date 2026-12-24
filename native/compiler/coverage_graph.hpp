// Small helpers for the coverage planner to read the elaborated graph.
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "vfe/uhdm/uhdm_graph.hpp"

namespace velosim::compiler::coverage {

using Node = vfe::uhdm::UhdmNode;
using OT = vfe::uhdm::UhdmObjectType;

namespace op {
enum : int64_t {
    Minus = 1, Plus = 2, Not = 3, BitNeg = 4, RedAnd = 5, RedNand = 6, RedOr = 7, RedNor = 8, RedXor = 9, RedXnor = 10,
    Sub = 11, Eq = 14, CaseEq = 16, Add = 24, LogAnd = 26, LogOr = 27, BitAnd = 28, BitOr = 29, BitXor = 30, BitXnor = 31, Cond = 32,
    Concat = 33, Posedge = 39, Negedge = 40, Implies = 50, Cast = 67, Iff = 68,
};
}

inline std::span<Node* const> list(const Node* n, std::string_view field) {
    return n ? n->get_field_list(field) : std::span<Node* const>{};
}
inline Node* ref(const Node* n, std::string_view field) { return n ? n->get_field_ref(field) : nullptr; }

inline Node* resolved_type(Node* type) {
    for (int i = 0; i < 8 && type && type->object_type() == OT::RefTypespec; ++i) type = ref(type, "Actual_typespec");
    return type;
}

/// Last component of a hierarchical name, without the library.
inline std::string tail_name(std::string name) {
    if (const auto at = name.rfind('@'); at != std::string::npos) name.erase(0, at + 1);
    int depth = 0;
    for (size_t i = name.size(); i-- > 0;) {
        if (name[i] == ']') ++depth;
        else if (name[i] == '[') --depth;
        else if (name[i] == '.' && depth == 0) return name.substr(i + 1);
    }
    return name;
}

} // namespace velosim::compiler::coverage
