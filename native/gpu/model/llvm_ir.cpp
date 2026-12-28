#include "llvm_ir.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>
#include <string_view>

namespace velosim::gpu::ir {

namespace {

uint64_t round_up(uint64_t v, uint64_t to) { return (v + to - 1) / to * to; }

/// One statement, cut into words. Names keep their % or @, texts are "c" and their bytes.
class Words {
public:
    explicit Words(std::string_view text) {
        size_t i = 0;
        const auto name_char = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == '$' || c == '-'; };
        while (i < text.size()) {
            const char c = text[i];
            if (std::isspace(static_cast<unsigned char>(c))) { ++i; continue; }
            if (c == ';') break;
            size_t end = i + 1;
            if (c == '%' || c == '@' || c == '!' || c == '#') {
                if (end < text.size() && text[end] == '"') {
                    end = text.find('"', end + 1);
                    if (end == std::string_view::npos) throw Error("LLVM IR: a name without its end");
                    words_.push_back(std::string(1, c) + std::string(text.substr(i + 2, end - i - 2)));
                    i = end + 1;
                    continue;
                }
                while (end < text.size() && name_char(text[end])) ++end;
            } else if (c == '"' || (c == 'c' && end < text.size() && text[end] == '"')) {
                const size_t first = text.find('"', i) + 1;
                end = text.find('"', first);
                if (end == std::string_view::npos) throw Error("LLVM IR: a text without its end");
                words_.push_back("\"" + std::string(text.substr(first, end - first)));
                i = end + 1;
                continue;
            } else if (name_char(c)) {
                while (end < text.size() && name_char(text[end])) ++end;
            } else if (text.substr(i, 3) == "...") {
                end = i + 3;
            }
            words_.emplace_back(text.substr(i, end - i));
            i = end;
        }
    }

    const std::string& peek(size_t ahead = 0) const {
        static const std::string none;
        return at_ + ahead < words_.size() ? words_[at_ + ahead] : none;
    }
    std::string next() {
        if (at_ >= words_.size()) throw Error("LLVM IR: a statement ends too early: " + all());
        return words_[at_++];
    }
    bool take(std::string_view w) {
        if (peek() != w) return false;
        ++at_;
        return true;
    }
    void expect(std::string_view w) {
        if (!take(w)) throw Error("LLVM IR: expected '" + std::string(w) + "' and found '" + peek() + "' in: " + all());
    }
    bool done() const { return at_ >= words_.size(); }
    void skip_brackets() { // Behind an opening bracket
        for (int depth = 1; depth > 0;) {
            const std::string w = next();
            if (w == "(" || w == "[" || w == "{" || w == "<") ++depth;
            if (w == ")" || w == "]" || w == "}" || w == ">") --depth;
        }
    }
    std::string all() const {
        std::string s;
        for (const std::string& w : words_) (s += w) += ' ';
        return s.substr(0, 400);
    }

private:
    std::vector<std::string> words_;
    size_t at_ = 0;
};

std::vector<uint32_t> to_limbs(const std::string& number, unsigned bits) {
    std::vector<uint32_t> v((bits + 31) / 32, 0u);
    const bool negative = number.starts_with("-");
    for (const char c : std::string_view(number).substr(negative ? 1 : 0)) {
        if (c < '0' || c > '9') throw Error("LLVM IR: not a number: " + number);
        uint64_t carry = static_cast<uint64_t>(c - '0');
        for (uint32_t& limb : v) { carry += static_cast<uint64_t>(limb) * 10; limb = static_cast<uint32_t>(carry); carry >>= 32; }
    }
    if (negative) {
        uint64_t carry = 1;
        for (uint32_t& limb : v) { carry += static_cast<uint32_t>(~limb); limb = static_cast<uint32_t>(carry); carry >>= 32; }
    }
    if (bits % 32) v.back() &= (1u << (bits % 32)) - 1;
    return v;
}

class Parser {
public:
    explicit Parser(const std::string& text) : text_(text) {}

    Module run() {
        split_lines();
        read_types();
        read_globals();
        for (size_t i = 0; i < lines_.size(); ++i)
            if (lines_[i].starts_with("define ")) i = read_function(i);
        return std::move(m_);
    }

private:
    const std::string& text_;
    std::vector<std::string_view> lines_;
    Module m_;

    void split_lines() {
        const std::string_view all = text_;
        for (size_t i = 0; i < all.size();) {
            const size_t end = std::min(all.find('\n', i), all.size());
            lines_.push_back(all.substr(i, end - i));
            i = end + 1;
        }
    }

    const Type* make(Type t) {
        m_.types.push_back(std::make_unique<Type>(std::move(t)));
        return m_.types.back().get();
    }
    const Type* integer(unsigned bits) {
        static thread_local const void* owner = nullptr;
        static thread_local std::map<unsigned, const Type*> known;
        if (owner != this) { known.clear(); owner = this; }
        const Type*& t = known[bits];
        if (!t) t = make({.kind = Type::Kind::Int, .bits = bits});
        return t;
    }

    const Type* read_type(Words& w) {
        const std::string t = w.next();
        const Type* type = nullptr;
        if (t == "void") type = make({.kind = Type::Kind::Void});
        else if (t == "ptr") {
            type = make({.kind = Type::Kind::Ptr});
            if (w.take("addrspace")) { w.expect("("); w.skip_brackets(); }
        } else if (t == "float") type = make({.kind = Type::Kind::Float});
        else if (t == "double") type = make({.kind = Type::Kind::Double});
        else if (t.size() > 1 && t[0] == 'i' && std::isdigit(static_cast<unsigned char>(t[1]))) type = integer(static_cast<unsigned>(std::stoul(t.substr(1))));
        else if (t == "[") {
            Type a{.kind = Type::Kind::Array, .count = std::stoull(w.next())};
            w.expect("x");
            a.parts = {read_type(w)};
            w.expect("]");
            type = make(std::move(a));
        } else if (t == "<" && w.peek() != "{") {
            Type a{.kind = Type::Kind::Vector, .count = std::stoull(w.next())};
            w.expect("x");
            a.parts = {read_type(w)};
            w.expect(">");
            type = make(std::move(a));
        } else if (t == "{" || t == "<") {
            Type s{.kind = Type::Kind::Struct, .packed = t == "<"};
            if (s.packed) w.expect("{");
            while (!w.take("}")) {
                s.parts.push_back(read_type(w));
                w.take(",");
            }
            if (s.packed) w.expect(">");
            type = make(std::move(s));
        } else if (t[0] == '%') {
            const auto it = m_.named_types.find(t);
            if (it == m_.named_types.end()) throw Error("LLVM IR: unknown type " + t);
            type = it->second;
        } else type = make({.kind = Type::Kind::Other}); // x86_fp80, metadata, label ...
        // The type of a function, as calls with variable arguments spell it out
        if (w.peek() == "(" && (w.peek(1) == ")" || w.peek(1) == "..." || is_type(w.peek(1)))) { w.next(); w.skip_brackets(); }
        return type;
    }
    static bool is_type(const std::string& t) {
        return t == "ptr" || t == "void" || t == "float" || t == "double" || t == "[" || t == "{" || t == "<" ||
               (t.size() > 1 && t[0] == 'i' && std::isdigit(static_cast<unsigned char>(t[1])));
    }

    void read_types() {
        // Names may be used before they are defined, so make them all first.
        std::vector<std::pair<Type*, std::string_view>> later;
        for (const std::string_view line : lines_) {
            if (!line.starts_with("%")) continue;
            Words w(line);
            const std::string name = w.next();
            if (!w.take("=") || !w.take("type")) continue;
            auto t = std::make_unique<Type>();
            t->kind = Type::Kind::Other;
            later.emplace_back(t.get(), line);
            m_.named_types[name] = t.get();
            m_.types.push_back(std::move(t));
        }
        for (auto& [type, line] : later) {
            Words w(line);
            w.next(); w.next(); w.next();
            if (w.peek() != "opaque") *type = *read_type(w);
        }
    }

    void read_globals() {
        uint64_t at = kFirstGlobal, constants = 16;
        for (const std::string_view line : lines_) {
            if (line.starts_with("define ") || line.starts_with("declare ")) {
                const size_t start = line.find('@');
                Words w(line.substr(start, line.find('(', start) - start));
                const std::string name = w.next();
                m_.function_addresses[name] = kFunctionBase + 16 * static_cast<uint32_t>(m_.function_names.size());
                m_.function_names.push_back(name);
                continue;
            }
            if (!line.starts_with("@")) continue;
            Words w(line);
            Global g{.name = w.next()};
            w.expect("=");
            bool external = false, alias = false;
            for (;;) {
                const std::string word = w.next();
                if (word == "global") break;
                if (word == "constant") { g.constant = true; break; }
                if (word == "alias" || word == "ifunc") { alias = true; break; }
                if (word == "external" || word == "extern_weak") external = true;
                if (word == "(") w.skip_brackets();
            }
            if (alias) {
                read_type(w); w.expect(","); read_type(w);
                aliases_[g.name] = w.next();
                continue;
            }
            g.type = read_type(w);
            if (g.name == "@llvm.global_ctors") {
                while (!w.done()) if (const std::string word = w.next(); word.starts_with("@")) m_.constructors.push_back(word);
                continue;
            }
            if (!external) g.initial = std::string(line);
            uint64_t& end = g.constant ? constants : at;
            const uint64_t align = std::max<uint64_t>(align_of(*g.type), 16);
            end = round_up(end, align);
            g.address = static_cast<uint32_t>(end) + (g.constant ? kConstantBase : 0);
            end += std::max<uint64_t>(size_of(*g.type), 1);
            if (at > (1u << 30) || constants > (1u << 30)) throw Error("the variables of one instance need more than 1 GiB");
            m_.global_ids[g.name] = m_.globals.size();
            m_.globals.push_back(std::move(g));
        }
        for (const auto& [name, target] : aliases_)
            if (const auto it = m_.function_addresses.find(target); it != m_.function_addresses.end()) m_.function_addresses[name] = it->second;
        m_.memory.assign(round_up(at, 16), 0);
        m_.constants.assign(round_up(constants, 16), 0);
        for (const Global& g : m_.globals) {
            if (g.initial.empty()) continue;
            Words w(g.initial);
            while (w.peek() != "global" && w.peek() != "constant") w.next();
            w.next();
            read_type(w);
            const Value v = read_constant(w, g.type);
            uint8_t* to = g.constant ? m_.constants.data() + (g.address - kConstantBase) : m_.memory.data() + g.address;
            size_t next = 0;
            put(*g.type, v, next, to);
        }
    }
    std::map<std::string, std::string> aliases_;

    static void put(const Type& t, const Value& v, size_t& next, uint8_t* to) {
        if (t.scalar()) {
            const std::vector<uint32_t>& limbs = v.scalars.at(next++);
            if (!limbs.empty()) std::memcpy(to, limbs.data(), std::min<size_t>(limbs.size() * 4, (t.width() + 7) / 8));
            return;
        }
        const size_t n = t.kind == Type::Kind::Struct ? t.parts.size() : t.count;
        for (size_t i = 0; i < n; ++i) {
            const Type& part = *t.parts[t.kind == Type::Kind::Struct ? i : 0];
            put(part, v, next, to + (t.kind == Type::Kind::Struct ? offset_of(t, i) : i * size_of(part)));
        }
    }

    Value filled(const Type* type, bool defined) {
        Value v{.type = type};
        std::vector<const Type*> flat;
        flatten(*type, flat);
        for (const Type* t : flat) v.scalars.push_back(defined ? std::vector<uint32_t>(t->limbs(), 0u) : std::vector<uint32_t>{});
        return v;
    }
    static int64_t as_int(const Value& v) {
        const auto& s = v.scalars.at(0);
        if (s.empty()) return 0;
        uint64_t x = s[0] | (s.size() > 1 ? static_cast<uint64_t>(s[1]) << 32 : 0);
        const unsigned bits = v.type->width();
        if (bits < 64 && (x >> (bits - 1) & 1)) x |= ~0ull << bits;
        return static_cast<int64_t>(x);
    }

    Value read_constant(Words& w, const Type* type) {
        const std::string t = w.next();
        if (t == "undef" || t == "poison") return filled(type, false);
        if (t == "zeroinitializer" || t == "null" || t == "none") return filled(type, true);
        if (type->kind == Type::Kind::Other) return filled(type, false);
        Value v{.type = type};
        if (t == "true" || t == "false") { v.scalars = {{t == "true" ? 1u : 0u}}; return v; }
        if (t[0] == '"') {
            for (size_t i = 1; i < t.size(); ++i) {
                unsigned byte = static_cast<unsigned char>(t[i]);
                if (t[i] == '\\') { byte = static_cast<unsigned>(std::stoul(t.substr(i + 1, 2), nullptr, 16)); i += 2; }
                v.scalars.push_back({byte});
            }
            return v;
        }
        if (t == "[" || t == "{" || t == "<") {
            const bool packed = t == "<" && w.take("{");
            const std::string close = t == "[" ? "]" : packed || t == "{" ? "}" : ">";
            while (!w.take(close)) {
                const Type* part = read_type(w);
                Value p = read_constant(w, part);
                for (auto& s : p.scalars) v.scalars.push_back(std::move(s));
                w.take(",");
            }
            if (packed) w.expect(">");
            return v;
        }
        if (t == "splat") {
            w.expect("(");
            const Value one = read_constant(w, read_type(w));
            w.expect(")");
            for (uint64_t i = 0; i < type->count; ++i) v.scalars.push_back(one.scalars[0]);
            return v;
        }
        if (t[0] == '@') { v.scalars = {{address(t)}}; return v; }
        if (t == "getelementptr") {
            while (w.peek() != "(") if (w.next() == "inrange" && w.take("(")) w.skip_brackets();
            w.next();
            const Type* element = read_type(w);
            w.expect(",");
            Value base = read_constant(w, read_type(w));
            uint64_t at = base.scalars.at(0).empty() ? 0 : base.scalars[0][0];
            const Type* inside = element;
            for (bool first = true; w.take(","); first = false) {
                while (w.peek() == "inrange") { w.next(); if (w.take("(")) w.skip_brackets(); }
                const Value index = read_constant(w, read_type(w));
                at += step(inside, first, as_int(index));
            }
            w.expect(")");
            v.scalars = {{static_cast<uint32_t>(at)}};
            return v;
        }
        if (t == "ptrtoint" || t == "inttoptr" || t == "trunc" || t == "bitcast" || t == "addrspacecast") {
            w.expect("(");
            Value inner = read_constant(w, read_type(w));
            w.expect("to"); read_type(w); w.expect(")");
            auto limbs = inner.scalars.at(0);
            limbs.resize(type->limbs(), 0u);
            if (type->width() % 32) limbs.back() &= (1u << (type->width() % 32)) - 1;
            v.scalars = {limbs};
            return v;
        }
        if (t == "add" || t == "sub" || t == "xor" || t == "mul") {
            while (w.peek() != "(") w.next();
            w.next();
            const int64_t a = as_int(read_constant(w, read_type(w)));
            w.expect(",");
            const int64_t b = as_int(read_constant(w, read_type(w)));
            w.expect(")");
            const uint64_t r = static_cast<uint64_t>(t == "add" ? a + b : t == "sub" ? a - b : t == "mul" ? a * b : (a ^ b));
            std::vector<uint32_t> limbs(type->limbs(), 0u);
            limbs[0] = static_cast<uint32_t>(r);
            if (limbs.size() > 1) limbs[1] = static_cast<uint32_t>(r >> 32);
            v.scalars = {limbs};
            return v;
        }
        if (type->kind == Type::Kind::Double || type->kind == Type::Kind::Float) {
            double d = 0;
            if (t.starts_with("0x")) {
                if (!std::isdigit(static_cast<unsigned char>(t[2])) && t.size() > 18) return filled(type, false);
                const uint64_t bits = std::stoull(t.substr(2), nullptr, 16);
                std::memcpy(&d, &bits, 8);
            } else {
                std::string number = t;
                while (w.peek() == "+") { number += w.next(); number += w.next(); }
                d = std::stod(number);
            }
            uint32_t limbs[2] = {};
            if (type->kind == Type::Kind::Double) std::memcpy(limbs, &d, 8);
            else { const float f = static_cast<float>(d); std::memcpy(limbs, &f, 4); }
            v.scalars = {std::vector<uint32_t>(limbs, limbs + type->limbs())};
            return v;
        }
        if (type->kind != Type::Kind::Int) throw Error("LLVM IR: constant '" + t + "' isn't supported in: " + w.all());
        v.scalars = {to_limbs(t, type->bits)};
        return v;
    }

    uint32_t address(const std::string& name) {
        if (const auto it = m_.global_ids.find(name); it != m_.global_ids.end()) return m_.globals[it->second].address;
        if (const auto it = m_.function_addresses.find(name); it != m_.function_addresses.end()) return it->second;
        if (const auto it = aliases_.find(name); it != aliases_.end()) return address(it->second);
        throw Error("LLVM IR: unknown name " + name);
    }

    /// Bytes that an index of a getelementptr adds. `inside` becomes the type it points into.
    static uint64_t step(const Type*& inside, bool first, int64_t index) {
        if (first) return static_cast<uint64_t>(index) * size_of(*inside);
        if (inside->kind == Type::Kind::Struct) {
            const uint64_t offset = offset_of(*inside, static_cast<size_t>(index));
            inside = inside->parts[static_cast<size_t>(index)];
            return offset;
        }
        inside = inside->parts[0];
        return static_cast<uint64_t>(index) * size_of(*inside);
    }

    // ---- functions ----
    Function* f_ = nullptr;
    std::unordered_map<std::string, int> block_ids_;

    int local(const std::string& name) {
        const auto [it, added] = f_->local_ids.try_emplace(name, static_cast<int>(f_->locals.size()));
        if (added) f_->locals.push_back(nullptr);
        return it->second;
    }
    int block(const std::string& name) {
        const auto it = block_ids_.find(name);
        if (it == block_ids_.end()) throw Error("LLVM IR: unknown block " + name + " in " + f_->name);
        return it->second;
    }
    /// Returns the alignment, if one is given.
    static unsigned skip_attributes(Words& w) {
        unsigned align = 0;
        static const std::set<std::string, std::less<>> plain = {"noundef", "nonnull", "nocapture", "readonly", "writeonly", "readnone", "noalias", "returned", "immarg",
            "zeroext", "signext", "inreg", "nofree", "nest", "swiftself", "swiftasync", "swifterror", "allocptr", "allocalign", "writable", "dead_on_unwind", "noext", "dead_on_return"};
        static const std::set<std::string, std::less<>> bracketed = {"dereferenceable", "dereferenceable_or_null", "range", "captures", "sret", "byval", "byref", "initializes",
            "nofpclass", "elementtype", "preallocated", "inalloca", "alignstack"};
        for (;;) {
            if (plain.contains(w.peek())) w.next();
            else if (w.peek() == "align") {
                w.next();
                if (w.take("(")) w.skip_brackets(); else align = static_cast<unsigned>(std::stoul(w.next()));
            } else if (bracketed.contains(w.peek())) {
                w.next();
                w.expect("(");
                w.skip_brackets();
            } else if (w.peek().starts_with("\"")) {
                w.next();
                if (w.take("=")) w.next();
            } else return align;
        }
    }
    Value operand(Words& w, const Type* type) {
        if (w.peek().starts_with("%")) {
            Value v{.type = type};
            v.local = local(w.next());
            return v;
        }
        return read_constant(w, type);
    }
    Value typed(Words& w) {
        const Type* t = read_type(w);
        const unsigned align = skip_attributes(w);
        Value v = operand(w, t);
        v.align = align;
        return v;
    }

    size_t read_function(size_t line) {
        m_.functions.emplace_back();
        f_ = &m_.functions.back();
        block_ids_.clear();
        Words w(lines_[line]);
        w.next();
        static const std::set<std::string, std::less<>> before = {"dso_local", "linkonce_odr", "internal", "private", "weak_odr", "weak", "linkonce", "hidden", "protected", "fastcc",
            "ccc", "coldcc", "tailcc", "available_externally", "external", "dso_preemptable", "cc"};
        while (before.contains(w.peek())) w.next();
        skip_attributes(w);
        f_->result = read_type(w);
        f_->name = w.next();
        w.expect("(");
        while (!w.take(")")) {
            if (w.take("...")) continue;
            const Type* t = read_type(w);
            skip_attributes(w);
            const int id = local(w.next());
            f_->locals[static_cast<size_t>(id)] = t;
            f_->params.push_back(id);
            w.take(",");
        }
        size_t end = line + 1;
        // The first block has no line of its own if its name is only a number, the next one after the parameters.
        const std::string entry = "%" + std::to_string(f_->params.size());
        for (; lines_[end] != "}"; ++end) {
            const std::string_view l = lines_[end];
            if (l.empty() || l[0] == ' ' || l[0] == ';') {
                if (f_->blocks.empty() && !l.empty() && l[0] == ' ') { f_->blocks.push_back({.label = entry}); block_ids_[entry] = 0; }
                continue;
            }
            std::string label = "%";
            if (l[0] == '"') label += l.substr(1, l.find('"', 1) - 1);
            else label += l.substr(0, l.find(':'));
            block_ids_[label] = static_cast<int>(f_->blocks.size());
            f_->blocks.push_back({.label = label});
        }
        size_t at = 0;
        bool started = false;
        for (size_t i = line + 1; i < end; ++i) {
            std::string_view l = lines_[i];
            if (l.empty() || l[0] == ';') continue;
            if (l[0] != ' ') { if (started || at > 0 || f_->blocks[0].label != entry) at = static_cast<size_t>(block_ids_.at(label_of(l))); started = true; continue; }
            started = true;
            std::string joined(l);
            if (joined.find(" switch ") != std::string::npos || joined.starts_with("  switch ")) {
                while (joined.find(']') == std::string::npos) (joined += ' ') += lines_[++i];
            } else if (joined.find("invoke ") != std::string::npos && joined.find("\"invoke ") == std::string::npos) {
                (joined += ' ') += lines_[++i];
            }
            read_inst(joined, f_->blocks[at]);
        }
        m_.function_ids[f_->name] = m_.functions.size() - 1;
        return end;
    }
    static std::string label_of(std::string_view l) {
        return l[0] == '"' ? "%" + std::string(l.substr(1, l.find('"', 1) - 1)) : "%" + std::string(l.substr(0, l.find(':')));
    }

    void read_inst(const std::string& line, Block& to) {
        Words w(line);
        Inst in;
        if (w.peek().starts_with("%") && w.peek(1) == "=") { in.result = local(w.next()); w.next(); }
        in.op = w.next();
        if (in.op == "catch" || in.op == "cleanup" || in.op == "filter" || in.op == "#dbg_value" || in.op == "#dbg_declare") return;
        if (in.op == "tail" || in.op == "musttail" || in.op == "notail") in.op = w.next();
        const std::string& op = in.op;
        const auto skip_flags = [&] {
            static const std::set<std::string, std::less<>> flags = {"nuw", "nsw", "exact", "disjoint", "nneg", "inbounds", "nusw", "fast", "nnan", "ninf", "nsz", "arcp", "contract", "afn",
                "reassoc", "samesign", "volatile", "atomic", "weak"};
            while (flags.contains(w.peek()) || (w.peek() == "inrange")) { const bool range = w.next() == "inrange"; if (range && w.take("(")) w.skip_brackets(); }
        };
        const auto finish = [&](const Type* result) {
            const auto other = [](const Type* t) { return t && t->kind == Type::Kind::Other; };
            if (in.op != "unsupported" && (other(result) || std::ranges::any_of(in.args, [&](const Value& v) { return other(v.type); }))) {
                in.name = in.op + " on a type of the processor"; // long double
                in.op = "unsupported";
                in.args.clear();
            }
            in.type = result;
            if (in.result >= 0) f_->locals[static_cast<size_t>(in.result)] = result;
            to.insts.push_back(std::move(in));
        };
        const auto alignment = [&] {
            while (!w.done()) if (w.next() == "align") in.align = static_cast<unsigned>(std::stoul(w.next()));
        };
        static const std::set<std::string, std::less<>> two = {"add", "sub", "mul", "udiv", "sdiv", "urem", "srem", "shl", "lshr", "ashr", "and", "or", "xor",
            "fadd", "fsub", "fmul", "fdiv", "frem"};
        static const std::set<std::string, std::less<>> casts = {"trunc", "zext", "sext", "ptrtoint", "inttoptr", "bitcast", "fptrunc", "fpext", "fptoui", "fptosi", "uitofp", "sitofp", "addrspacecast"};
        if (two.contains(op) || op == "icmp" || op == "fcmp") {
            skip_flags();
            if (op.ends_with("cmp")) { in.name = w.next(); skip_flags(); }
            const Type* t = read_type(w);
            in.args.push_back(operand(w, t));
            w.expect(",");
            in.args.push_back(operand(w, t));
            if (!op.ends_with("cmp")) return finish(t);
            return finish(t->kind == Type::Kind::Vector ? make({.kind = Type::Kind::Vector, .count = t->count, .parts = {integer(1)}}) : integer(1));
        }
        if (op == "fneg" || op == "freeze") {
            skip_flags();
            in.args.push_back(typed(w));
            return finish(in.args[0].type);
        }
        if (casts.contains(op)) {
            skip_flags();
            in.args.push_back(typed(w));
            w.expect("to");
            return finish(read_type(w));
        }
        if (op == "load") {
            skip_flags();
            const Type* t = read_type(w);
            w.expect(",");
            in.args.push_back(typed(w));
            alignment();
            return finish(t);
        }
        if (op == "store") {
            skip_flags();
            in.args.push_back(typed(w));
            w.expect(",");
            in.args.push_back(typed(w));
            alignment();
            return finish(in.args[0].type);
        }
        if (op == "atomicrmw") {
            skip_flags();
            in.name = w.next();
            in.args.push_back(typed(w));
            w.expect(",");
            in.args.push_back(typed(w));
            return finish(in.args[1].type);
        }
        if (op == "alloca") {
            in.element = read_type(w);
            uint64_t count = 1;
            in.align = static_cast<unsigned>(align_of(*in.element));
            while (w.take(",")) {
                if (w.take("align")) in.align = static_cast<unsigned>(std::stoul(w.next()));
                else {
                    const Value n = typed(w);
                    if (n.local >= 0) {
                        in.op = "unsupported";
                        in.name = "a local array of variable size";
                        return finish(make({.kind = Type::Kind::Ptr}));
                    }
                    count = static_cast<uint64_t>(as_int(n));
                }
            }
            f_->frame = static_cast<uint32_t>(round_up(f_->frame, std::max(in.align, 8u)));
            in.frame = f_->frame;
            f_->frame = static_cast<uint32_t>(round_up(f_->frame + size_of(*in.element) * count, 8));
            return finish(make({.kind = Type::Kind::Ptr}));
        }
        if (op == "getelementptr") {
            skip_flags();
            in.element = read_type(w);
            while (w.take(",")) in.args.push_back(typed(w));
            return finish(in.args[0].type);
        }
        if (op == "phi") {
            skip_flags();
            const Type* t = read_type(w);
            do {
                w.expect("[");
                in.args.push_back(operand(w, t));
                w.expect(",");
                in.blocks.push_back(block(w.next()));
                w.expect("]");
            } while (w.take(","));
            return finish(t);
        }
        if (op == "select") {
            skip_flags();
            for (int i = 0; i < 3; ++i) { in.args.push_back(typed(w)); w.take(","); }
            return finish(in.args[1].type);
        }
        if (op == "extractvalue" || op == "insertvalue") {
            in.args.push_back(typed(w));
            if (op == "insertvalue") { w.expect(","); in.args.push_back(typed(w)); }
            while (w.take(",")) { if (w.peek().starts_with("!")) break; in.indexes.push_back(std::stoull(w.next())); }
            const Type* t = in.args[0].type;
            if (op == "insertvalue") return finish(t);
            for (const uint64_t i : in.indexes) t = t->parts.at(t->kind == Type::Kind::Struct ? i : 0);
            return finish(t);
        }
        if (op == "extractelement" || op == "insertelement") {
            in.args.push_back(typed(w));
            while (w.take(",")) { if (w.peek().starts_with("!")) break; in.args.push_back(typed(w)); }
            return finish(op == "extractelement" ? in.args[0].type->parts[0] : in.args[0].type);
        }
        if (op == "shufflevector") {
            in.args.push_back(typed(w)); w.expect(",");
            in.args.push_back(typed(w)); w.expect(",");
            const Value mask = typed(w);
            for (const auto& s : mask.scalars) in.indexes.push_back(s.empty() ? ~0ull : s[0]);
            return finish(make({.kind = Type::Kind::Vector, .count = in.indexes.size(), .parts = {in.args[0].type->parts[0]}}));
        }
        if (op == "br") {
            if (w.take("label")) in.blocks.push_back(block(w.next()));
            else {
                in.args.push_back(typed(w));
                w.expect(","); w.expect("label");
                in.blocks.push_back(block(w.next()));
                w.expect(","); w.expect("label");
                in.blocks.push_back(block(w.next()));
            }
            return finish(nullptr);
        }
        if (op == "switch") { // args: the value, then the cases. blocks: the default, then their targets
            in.args.push_back(typed(w));
            w.expect(","); w.expect("label");
            in.blocks.push_back(block(w.next()));
            w.expect("[");
            while (!w.take("]")) {
                in.args.push_back(typed(w));
                w.expect(","); w.expect("label");
                in.blocks.push_back(block(w.next()));
            }
            return finish(nullptr);
        }
        if (op == "ret") {
            const Type* t = read_type(w);
            if (t->kind != Type::Kind::Void) in.args.push_back(operand(w, t));
            return finish(nullptr);
        }
        if (op == "unreachable" || op == "resume" || op == "fence") return finish(nullptr);
        if (op == "landingpad") return finish(read_type(w));
        if (op == "call" || op == "invoke") {
            static const std::set<std::string, std::less<>> conventions = {"fastcc", "ccc", "coldcc", "tailcc", "cc", "nnan", "ninf", "nsz", "arcp", "contract", "afn", "reassoc", "fast"};
            while (conventions.contains(w.peek())) w.next();
            skip_attributes(w);
            const Type* t = read_type(w);
            const std::string callee = w.next();
            if (callee == "asm") { // Barriers have no text and no result
                while (w.peek() != "(") w.next();
                in.name = "asm";
            } else if (callee[0] == '%') {
                in.name = "";
                Value v{.type = make({.kind = Type::Kind::Ptr})};
                v.local = local(callee);
                in.args.push_back(v);
            } else in.name = aliases_.contains(callee) ? aliases_[callee] : callee;
            w.expect("(");
            while (!w.take(")")) {
                if (w.peek() == "metadata") { w.next(); while (w.peek() != "," && w.peek() != ")") { if (w.next() == "(") w.skip_brackets(); } }
                else in.args.push_back(typed(w));
                w.take(",");
            }
            if (op == "invoke") {
                while (!w.take("to")) w.next();
                w.expect("label");
                in.blocks.push_back(block(w.next()));
            }
            return finish(t);
        }
        // Nothing else is needed. It only counts if the program gets there.
        in.name = op;
        in.op = "unsupported";
        while (!w.done()) w.next();
        finish(in.result >= 0 ? integer(32) : nullptr);
    }
};

} // namespace

uint64_t align_of(const Type& t) {
    switch (t.kind) {
        case Type::Kind::Int: return t.bits <= 8 ? 1 : t.bits <= 16 ? 2 : t.bits <= 32 ? 4 : t.bits <= 64 ? 8 : 16;
        case Type::Kind::Float: return 4;
        case Type::Kind::Ptr: case Type::Kind::Double: return 8;
        case Type::Kind::Array: return align_of(*t.parts[0]);
        case Type::Kind::Vector: {
            uint64_t n = 1;
            const uint64_t bytes = t.count * ((t.parts[0]->kind == Type::Kind::Ptr ? 64 : t.parts[0]->width()) + 7) / 8;
            while (n < bytes) n *= 2;
            return n;
        }
        case Type::Kind::Struct: {
            uint64_t a = 1;
            if (!t.packed) for (const Type* p : t.parts) a = std::max(a, align_of(*p));
            return a;
        }
        default: return 16;
    }
}

uint64_t size_of(const Type& t) {
    switch (t.kind) {
        case Type::Kind::Void: return 0;
        case Type::Kind::Int: return round_up((t.bits + 7) / 8, align_of(t));
        case Type::Kind::Array: return t.count * size_of(*t.parts[0]);
        case Type::Kind::Vector: return align_of(t);
        case Type::Kind::Struct: return t.parts.empty() ? 0 : round_up(offset_of(t, t.parts.size()), align_of(t));
        case Type::Kind::Other: return 16;
        default: return align_of(t);
    }
}

uint64_t offset_of(const Type& s, size_t member) {
    uint64_t at = 0;
    for (size_t i = 0; i < s.parts.size(); ++i) {
        if (!s.packed) at = round_up(at, align_of(*s.parts[i]));
        if (i == member) return at;
        at += size_of(*s.parts[i]);
    }
    return at;
}

void flatten(const Type& t, std::vector<const Type*>& out) {
    if (t.scalar()) { out.push_back(&t); return; }
    if (t.kind == Type::Kind::Struct) for (const Type* p : t.parts) flatten(*p, out);
    else if (t.kind == Type::Kind::Array || t.kind == Type::Kind::Vector) for (uint64_t i = 0; i < t.count; ++i) flatten(*t.parts[0], out);
}

Module parse(const std::string& text) { return Parser(text).run(); }

} // namespace velosim::gpu::ir
