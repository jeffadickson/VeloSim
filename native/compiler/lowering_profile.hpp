// Opt-in qualification observations. Emit only compiler-owned names and
// counts. Source strings, diagnostics and elaborated values stay private.
#pragma once
#include <map>

#include "velosim_log.hpp"

namespace lowering_profile {
using Counts = std::map<std::string,size_t>;

inline void report(const char* stage, const Counts& counts) {
    std::ostringstream out;
    out << "VSIM_LOWERING {\"stage\":\"" << stage << "\",\"counts\":{";
    bool first=true;
    for (const auto& [key,count] : counts) {
        if (!first) out << ',';
        out << '"' << key << "\":" << count;
        first=false;
    }
    vsim_log::say(vsim_log::Level::info) << out.str() << "}}\n";
}

// The SimpleTokens CST emits kind properties only for syntax nodes.
// Match object starts, never raw token text (embedded quotes are escaped).
inline void syntax(const std::vector<SyntaxTree>& trees, bool failed) {
    Counts counts;
    constexpr std::string_view prefix=R"({"kind":")";
    for (const auto& tree : trees) {
        const auto json=tree.to_cst_json(CstJsonMode::SimpleTokens);
        size_t pos=0;
        while ((pos=json.find(prefix,pos))!=std::string::npos) {
            pos+=prefix.size();
            const auto end=json.find('"',pos);
            if (end==std::string::npos) break;
            const auto kind=json.substr(pos,end-pos);
            if (!kind.empty() && kind.find_first_not_of(
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==std::string::npos)
                ++counts[kind];
            pos=end+1;
        }
    }
    report(failed ? "parse-error" : "parse",counts);
}

inline void graph(const UhdmDatabase& db) {
    using O=UhdmObjectType;
    Counts counts;
    for (auto* root : db.get_factory(O::ArrayVar)) {
        if (root->parent && root->parent->object_type()==O::ArrayVar) continue;
        std::string shape=root->parent && root->parent->object_type()==O::ClassDefn ?
                          "class" : "other";
        if (root->get_field_int("VpiRandType")==2) shape+=".rand";
        auto* n=root;
        for (unsigned depth=0; depth<32 && n && n->object_type()==O::ArrayVar; ++depth) {
            const auto type=n->get_field_int("VpiArrayType");
            shape+=type==UhdmVpi::VpiDynamicArray ? ".dynamic" :
                   type==UhdmVpi::VpiQueueArray ? ".queue" :
                   type==UhdmVpi::VpiStaticArray ? ".fixed" :
                   type==UhdmVpi::VpiAssocArray ? ".map" : ".unknown";
            auto elements=n->get_field_list("Variables");
            n=elements.size()==1 ? elements.front() : nullptr;
        }
        ++counts[shape];
    }
    for (auto* loop : db.get_factory(O::ForStmt)) {
        ++counts["for"];
        auto* body=loop->get_field_ref("VpiStmt");
        if (body && body->object_type()==O::ForStmt) ++counts["for.nested"];
    }
    for (auto* constraint : db.get_factory(O::Constraint)) {
        ++counts["constraint"];
        for (auto* attr : constraint->get_field_list("Attributes"))
            if (attr->name()=="vfe.unsolved_constraint") ++counts["constraint.opaque"];
    }
    for (auto type : {O::MethodFuncCall,O::MethodTaskCall}) {
        for (auto* call : db.get_factory(type)) {
            auto* receiver=call->get_field_ref("Prefix");
            std::string key=receiver && receiver->object_type()==O::BitSelect ? "row" :
                            receiver && receiver->object_type()==O::HierPath ? "path" : "other";
            for (auto method : {"size","push_back","push_front","randomize","put","get","exists"})
                if (call->name()==method) ++counts[key+"."+method];
        }
    }
    report("uhdm",counts);
}
} // namespace lowering_profile
