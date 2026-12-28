// See cpp_pieces.hpp. This reads just enough C++ to find function definitions. Whatever it doesn't recognize stays in
// the header, which is always correct, only slower to compile.
#include "cpp_pieces.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstdint>
#include <initializer_list>
#include <queue>
#include <set>
#include <unordered_map>

namespace velosim::compiler {
namespace {

enum class Kind : uint8_t { Word, Number, Text, Mark, Directive };

struct Token {
    uint32_t begin, end;
    uint32_t partner = 0;  // For brackets: the index of the other one.
    Kind kind;
};

struct Failure { std::string what; };

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$'; }

class Divider {
public:
    Divider(std::string_view source, const PieceOptions& options) : s(source), opt(options) {}

    Pieces run() {
        scan();
        match();
        scope(0, tokens.size(), {}, {}, false);
        // A function that is `inline` in one declaration has to be defined in every file that uses it.
        for (const auto& [name, at] : forward)
            if (moved_names.count(name)) edits.push_back({tokens[at].begin, tokens[at].end, ""});
        std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) { return a.begin < b.begin; });
        Pieces out;
        size_t at = 0;
        for (const Edit& e : edits) {
            out.header.append(s.substr(at, e.begin - at)).append(e.text);
            at = e.end;
        }
        out.header.append(s.substr(at));
        out.moved = std::move(moved);
        return out;
    }

private:
    struct Edit { size_t begin, end; std::string text; };

    std::string_view s;
    const PieceOptions& opt;
    std::vector<Token> tokens;
    std::vector<uint32_t> lines;  // Offsets of the line starts.
    std::vector<Edit> edits;
    std::vector<MovedFunction> moved;
    std::vector<std::vector<std::string>> conditions;  // Open #if blocks: the directives of each so far.
    std::set<std::string_view> moved_names;  // Of namespaces
    std::unordered_map<std::string_view, size_t> kept;  // Functions that stay in the header, and their tokens
    std::vector<std::pair<std::string_view, size_t>> forward;  // Their `inline` declarations: the name and the word

    std::string_view text(size_t i) const { return s.substr(tokens[i].begin, tokens[i].end - tokens[i].begin); }
    bool is(size_t i, std::string_view what) const { return i < tokens.size() && text(i) == what; }
    bool one_of(size_t i, std::initializer_list<std::string_view> list) const {
        return i < tokens.size() && std::find(list.begin(), list.end(), text(i)) != list.end();
    }
    bool word(size_t i) const { return tokens[i].kind == Kind::Word; }

    void add(size_t begin, size_t end, Kind kind) {
        tokens.push_back({static_cast<uint32_t>(begin), static_cast<uint32_t>(end), 0, kind});
    }

    void scan() {
        if (s.size() >= UINT32_MAX) throw Failure{"the model is larger than 4 GB"};
        lines.push_back(0);
        for (size_t i = 0; i < s.size(); ++i)
            if (s[i] == '\n') lines.push_back(static_cast<uint32_t>(i + 1));
        bool line_start = true;
        for (size_t i = 0; i < s.size();) {
            const char c = s[i];
            if (c == '\n') { line_start = true; ++i; continue; }
            if (c == ' ' || c == '\t' || c == '\r' || c == '\\') { ++i; continue; }
            if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') {
                i = std::min(s.find('\n', i), s.size());
                continue;
            }
            if (c == '/' && i + 1 < s.size() && s[i + 1] == '*') {
                const size_t end = s.find("*/", i + 2);
                if (end == s.npos) throw Failure{"unterminated comment"};
                i = end + 2;
                continue;
            }
            const size_t begin = i;
            if (c == '#' && line_start) {
                for (;; ++i) {
                    i = std::min(s.find('\n', i), s.size());
                    size_t last = i;
                    if (last > begin && s[last - 1] == '\r') --last;
                    if (i == s.size() || s[last - 1] != '\\') break;
                }
                add(begin, i, Kind::Directive);
                continue;
            }
            line_start = false;
            if (std::isdigit(static_cast<unsigned char>(c)) ||
                (c == '.' && i + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 1])))) {
                for (++i; i < s.size(); ++i) {
                    if (word_char(s[i]) || s[i] == '.') continue;
                    if (s[i] == '\'' && i + 1 < s.size() && word_char(s[i + 1])) continue;
                    if ((s[i] == '+' || s[i] == '-') && std::string_view("eEpP").find(s[i - 1]) != std::string_view::npos &&
                        !(s[begin] == '0' && begin + 1 < s.size() && (s[begin + 1] | 32) == 'x' && (s[i - 1] | 32) == 'e'))
                        continue;
                    break;
                }
                add(begin, i, Kind::Number);
                continue;
            }
            if (word_char(c) || static_cast<unsigned char>(c) >= 0x80) {
                while (i < s.size() && (word_char(s[i]) || static_cast<unsigned char>(s[i]) >= 0x80)) ++i;
                const std::string_view name = s.substr(begin, i - begin);
                if (i < s.size() && s[i] == '"' && (name == "R" || name == "LR" || name == "u8R" || name == "uR" || name == "UR")) {
                    const size_t open = s.find('(', i);
                    if (open == s.npos) throw Failure{"unterminated raw string"};
                    const std::string close = ")" + std::string(s.substr(i + 1, open - i - 1)) + "\"";
                    const size_t end = s.find(close, open);
                    if (end == s.npos) throw Failure{"unterminated raw string"};
                    i = end + close.size();
                    add(begin, i, Kind::Text);
                    continue;
                }
                add(begin, i, Kind::Word);
                continue;
            }
            if (c == '"' || c == '\'') {
                for (++i; i < s.size() && s[i] != c; ++i) {
                    if (s[i] == '\\') ++i;
                    else if (s[i] == '\n') throw Failure{"unterminated literal"};
                }
                if (i >= s.size()) throw Failure{"unterminated literal"};
                add(begin, ++i, Kind::Text);
                continue;
            }
            const bool pair = i + 1 < s.size() && ((c == ':' && s[i + 1] == ':') || (c == '-' && s[i + 1] == '>'));
            i += pair ? 2 : 1;
            add(begin, i, Kind::Mark);
        }
    }

    static std::string_view directive(std::string_view line) {
        size_t i = 1;
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
        size_t e = i;
        while (e < line.size() && word_char(line[e])) ++e;
        return line.substr(i, e - i);
    }

    // Finds the partners of brackets.
    void match() {
        std::vector<uint32_t> open;
        std::vector<size_t> blocks;  // How many brackets were open at each #if
        for (size_t i = 0; i < tokens.size(); ++i) {
            Token& t = tokens[i];
            if (t.kind == Kind::Directive) {
                const std::string_view name = directive(text(i));
                if (name == "if" || name == "ifdef" || name == "ifndef") {
                    blocks.push_back(open.size());
                } else if (name == "else" || name == "elif" || name == "endif") {
                    if (blocks.empty()) throw Failure{"stray #" + std::string(name)};
                    // Each branch has to close its own brackets, or the partners found here are wrong.
                    if (blocks.back() != open.size()) throw Failure{"brackets cross a preprocessor condition"};
                    if (name == "endif") blocks.pop_back();
                }
            } else if (t.kind == Kind::Mark) {
                const char c = s[t.begin];
                if (c == '(' || c == '[' || c == '{') open.push_back(static_cast<uint32_t>(i));
                else if (c == ')' || c == ']' || c == '}') {
                    if (open.empty()) throw Failure{"unbalanced brackets"};
                    const char o = s[tokens[open.back()].begin];
                    if ((c == ')' && o != '(') || (c == ']' && o != '[') || (c == '}' && o != '{'))
                        throw Failure{"unbalanced brackets"};
                    t.partner = open.back();
                    tokens[open.back()].partner = static_cast<uint32_t>(i);
                    open.pop_back();
                }
            }
        }
        if (!open.empty() || !blocks.empty()) throw Failure{"unbalanced brackets"};
    }

    bool opens(size_t i) const {
        return tokens[i].kind == Kind::Mark && (s[tokens[i].begin] == '(' || s[tokens[i].begin] == '[' || s[tokens[i].begin] == '{');
    }

    void condition(size_t i) {
        const std::string line(text(i));
        const std::string_view name = directive(line);
        if (name == "if" || name == "ifdef" || name == "ifndef") {
            conditions.emplace_back();
            // An include guard is always off by the time a moved function is compiled.
            const bool guard = name == "ifndef" && i + 1 < tokens.size() && tokens[i + 1].kind == Kind::Directive &&
                               directive(text(i + 1)) == "define" && text(i + 1).substr(8) == text(i).substr(8);
            if (!guard) conditions.back().push_back(line);
        }
        else if (name == "else" || name == "elif") conditions.back().push_back(line);
        else if (name == "endif") conditions.pop_back();
    }

    // The index after the next ';' outside of brackets.
    size_t past_semicolon(size_t i, size_t end) {
        for (; i < end; ++i) {
            if (tokens[i].kind == Kind::Directive) condition(i);
            else if (opens(i)) i = tokens[i].partner;
            else if (is(i, ";")) return i + 1;
        }
        return end;
    }

    struct Function {
        size_t name = 0, open = 0;  // The name and the '(' of the parameters.
        size_t body = 0;            // The '{', or 0 for a declaration.
        bool plain = true;          // False for forms that stay where they are.
    };

    // Looks for a function in the declaration that starts at `i`. Sets `stop` to the token that ended the search.
    bool function(size_t i, size_t end, Function& f, size_t& stop) const {
        for (; i < end; ++i) {
            if (tokens[i].kind == Kind::Directive) { stop = i; return false; }
            if (is(i, "operator")) {
                f.plain = false;
                f.name = i++;
                if (is(i, "(") && is(i + 1, ")")) i += 2;
                while (i < end && !is(i, "(")) ++i;
                if (i >= end) return false;
                f.open = i;
                return rest(i, end, f);
            }
            if (one_of(i, {";", "=", "{"})) break;
            if (!opens(i)) continue;
            const size_t close = tokens[i].partner;
            if (is(i, "(") && i > 0 && word(i - 1) && close + 1 < end &&
                !one_of(i - 1, {"alignas", "decltype", "noexcept", "explicit", "requires", "void", "bool", "int", "__attribute__",
                                "__declspec", "sizeof"}) &&
                one_of(close + 1, {"{", ";", "const", "noexcept", "override", "final", "->", ":", "&", "requires", "try", "=",
                                   "volatile"})) {
                f.name = i - 1;
                f.open = i;
                return rest(i, end, f);
            }
            i = close;
        }
        stop = i;
        return false;
    }

    // Finds the body behind the parameters.
    bool rest(size_t open, size_t end, Function& f) const {
        size_t i = tokens[open].partner + 1;
        for (; i < end; ++i) {
            if (is(i, "{")) { f.body = i; return true; }
            if (one_of(i, {";", "="})) return true;
            if (one_of(i, {"requires", "try", "volatile"}) || tokens[i].kind == Kind::Directive) f.plain = false;
            if (is(i, ":")) {  // Member initializers
                for (++i; i < end;) {
                    while (i < end && !one_of(i, {"(", "{", "<"})) ++i;
                    if (i < end && is(i, "<")) {
                        f.plain = false;
                        while (i < end && !one_of(i, {"(", "{"})) ++i;
                    }
                    if (i >= end) return false;
                    i = tokens[i].partner + 1;
                    if (is(i, ",")) { ++i; continue; }
                    if (is(i, ".")) return false;
                    break;
                }
                if (!is(i, "{")) return false;
                f.body = i;
                return true;
            }
            if (opens(i)) i = tokens[i].partner;
        }
        return false;
    }

    size_t line_of(size_t offset) const {
        return static_cast<size_t>(std::upper_bound(lines.begin(), lines.end(), offset) - lines.begin());
    }
    std::string line_mark(size_t line) const {
        if (opt.line_file.empty()) return "\n";
        std::string file;
        for (const char c : opt.line_file) {
            if (c == '\\' || c == '"') file += '\\';
            file += c;
        }
        return "\n#line " + std::to_string(line) + " \"" + file + "\"\n";
    }

    // The source of tokens [begin, end) without the words in `drop`.
    std::string without(size_t begin, size_t end, std::initializer_list<std::string_view> drop) const {
        if (begin >= end) return {};
        std::string out;
        size_t at = tokens[begin].begin;
        for (size_t i = begin; i < end; ++i) {
            if (!word(i) || !one_of(i, drop)) continue;
            out.append(s.substr(at, tokens[i].begin - at));
            at = tokens[i].end;
        }
        return out.append(s.substr(at, tokens[end - 1].end - at));
    }

    // Parameters without their default values.
    std::string parameters(size_t open) const {
        const size_t close = tokens[open].partner;
        std::string out;
        size_t at = tokens[open].begin;
        for (size_t i = open + 1; i < close; ++i) {
            if (opens(i)) { i = tokens[i].partner; continue; }
            if (!is(i, "=")) continue;
            out.append(s.substr(at, tokens[i].begin - at));
            int angles = 0;
            for (++i; i < close; ++i) {
                if (opens(i)) { i = tokens[i].partner; continue; }
                if (is(i, "<")) ++angles;
                else if (is(i, ">")) --angles;
                else if (is(i, ",") && angles <= 0) break;
            }
            at = tokens[i].begin;
        }
        return out.append(s.substr(at, tokens[close].end - at));
    }

    struct Place { std::vector<std::string> opened; std::string owner; size_t size = 0; };

    void move(size_t first, const Function& f, const Place& place, bool in_class) {
        const size_t close = tokens[f.body].partner;
        size_t start = first;
        while (in_class && is(start, "[") && is(start + 1, "[")) start = tokens[start].partner + 1;
        size_t name = f.name;
        if (name > start && is(name - 1, "~")) --name;
        const bool qualified = name > start && is(name - 1, "::");
        std::string def;
        for (const auto& block : conditions)
            for (const std::string& line : block) def += line + "\n";
        for (const std::string& o : place.opened) def += o + " {";
        def += line_mark(line_of(tokens[first].begin));
        const size_t after = tokens[f.open].partner + 1;
        if (in_class) {
            const std::string result = without(start, name, {"static", "inline", "virtual", "explicit", "VSIM_NOINLINE", "VSIM_START_VALUES"});
            const bool typed = std::any_of(result.begin(), result.end(), word_char);
            if (plain_constructor(f, place, in_class))
                def += "__attribute__((noinline, optnone)) ";
            def += (typed ? "auto " : "") + place.owner + "::" + std::string(s.substr(tokens[name].begin, tokens[f.open].begin - tokens[name].begin)) +
                   parameters(f.open) + " " + without(after, f.body, {"override", "final"});
            if (typed) def += " ->" + result + " ";
        } else {
            def += without(start, name, {"inline"}) + " " + std::string(s.substr(tokens[name].begin, tokens[f.open].begin - tokens[name].begin)) +
                   parameters(f.open) + " " + without(after, f.body, {});
        }
        def.append(s.substr(tokens[f.body].begin, tokens[close].end - tokens[f.body].begin)).append("\n");
        def.append(place.opened.size(), '}').append("\n");
        for (const auto& block : conditions) def += block.empty() ? "" : "#endif\n";
        // Small functions that this one calls are likely to be inlined into it.
        size_t size = close - f.body;
        std::set<std::string_view> seen;
        for (size_t i = f.body; i < close; ++i) {
            if (!word(i) || !is(i + 1, "(")) continue;
            const auto small = kept.find(text(i));
            if (small != kept.end() && seen.insert(text(i)).second) size += small->second;
        }
        moved.push_back({std::move(def), size, plain_constructor(f, place, in_class)});

        std::string decl;
        if (!qualified) {
            decl = without(first, name, {"inline"}) + " ";
            // Member initializers belong to the definition.
            size_t stop = after;
            while (stop < f.body && !is(stop, ":")) stop = opens(stop) ? tokens[stop].partner + 1 : stop + 1;
            decl.append(s.substr(tokens[name].begin, tokens[stop - 1].end - tokens[name].begin)).append(";");
        }
        const size_t next = close + 1 < tokens.size() ? tokens[close + 1].begin : tokens[close].end;
        edits.push_back({tokens[first].begin, next, decl + line_mark(line_of(next))});
        if (!in_class) moved_names.insert(text(f.name));
    }

    // A constructor that sets the members of a large class. That is its cost, however short its own body is.
    bool plain_constructor(const Function& f, const Place& place, bool in_class) const {
        if (!in_class || !opt.plain_constructor_class || place.size < opt.plain_constructor_class || (f.name && is(f.name - 1, "~"))) return false;
        const size_t outer = place.owner.rfind("::");
        return text(f.name) == std::string_view(place.owner).substr(outer == place.owner.npos ? 0 : outer + 2);
    }

    bool movable(size_t first, const Function& f, const Place& place, bool in_class, const std::string& owner) const {
        const bool nested = owner.find("::") != owner.npos;
        if (!f.plain || !f.body) return false;
        if (tokens[f.body].partner - f.body < (nested ? opt.min_nested_tokens : opt.min_tokens) && !plain_constructor(f, place, in_class)) return false;
        if (!in_class && !opt.namespace_functions) return false;
        for (size_t i = first; i < f.name; ++i) {
            if (one_of(i, {"template", "constexpr", "consteval", "friend", "typedef", "using", "auto", "decltype"})) return false;
            if (!in_class && is(i, "static")) return false;
            if (in_class && word(i) && text(i).ends_with("_EXPORT")) return false;
        }
        for (size_t i = tokens[f.open].partner + 1; i < f.body; ++i)
            if (is(i, "->")) return false;
        return in_class || is(first, "inline");  // Functions without `inline` are defined once already.
    }

    void scope(size_t i, size_t end, const Place& place, const std::string& owner, bool in_class) {
        while (i < end) {
            if (tokens[i].kind == Kind::Directive) { condition(i++); continue; }
            if (is(i, ";")) { ++i; continue; }
            if (one_of(i, {"public", "private", "protected"}) && is(i + 1, ":")) { i += 2; continue; }
            const size_t first = i;
            if (is(i, "namespace")) {
                size_t open = i + 1;
                while (open < end && !one_of(open, {"{", ";", "="})) ++open;
                if (is(open, "{") && open > i + 1) {
                    Place inner = place;
                    inner.opened.emplace_back(s.substr(tokens[i].begin, tokens[open - 1].end - tokens[i].begin));
                    scope(open + 1, tokens[open].partner, inner, {}, false);
                    i = tokens[open].partner + 1;
                } else {
                    i = is(open, "{") ? tokens[open].partner + 1 : past_semicolon(open, end);
                }
                continue;
            }
            if (is(i, "extern") && is(i + 2, "{")) {
                Place inner = place;
                inner.opened.push_back("extern \"C\"");
                scope(i + 3, tokens[i + 2].partner, inner, {}, false);
                i = tokens[i + 2].partner + 1;
                continue;
            }
            const bool is_template = is(i, "template");
            if (is_template && is(i + 1, "<")) {
                int depth = 0;
                for (++i; i < end; ++i) {
                    if (opens(i)) i = tokens[i].partner;
                    else if (is(i, "<")) ++depth;
                    else if (is(i, ">") && --depth == 0) { ++i; break; }
                }
            }
            if (one_of(i, {"struct", "class", "union", "enum"})) {
                // A type, unless it only names the type of a function or variable.
                size_t open = i + 1;
                while (open < end && !one_of(open, {"{", ";", "(", "="})) ++open;
                if (is(open, "{")) {
                    size_t name = i + 1;
                    while (name < open && (is(name, "[") || is(name, "alignas"))) name = is(name, "[") ? tokens[name].partner + 1 : name + 1;
                    bool simple = !is_template && !one_of(i, {"union", "enum"}) && name < open && word(name) &&
                                  (name + 1 == open || is(name + 1, ":") || is(name + 1, "final"));
                    if (simple) {
                        Place inner = place;
                        inner.owner = in_class ? owner + "::" + std::string(text(name)) : std::string(text(name));
                        inner.size = tokens[open].partner - open;
                        scope(open + 1, tokens[open].partner, inner, inner.owner, true);
                    }
                    i = past_semicolon(tokens[open].partner + 1, end);
                    continue;
                }
                if (!is(open, "(")) { i = past_semicolon(open, end); continue; }
            }
            Function f;
            size_t stop = i;
            if (!function(i, end, f, stop)) {
                i = past_semicolon(std::max(stop, i), end);
                continue;
            }
            if (!f.body) {
                if (!in_class && is(first, "inline")) forward.emplace_back(text(f.name), first);
                i = past_semicolon(tokens[f.open].partner + 1, end);
                continue;
            }
            if (!is_template && movable(first, f, place, in_class, owner)) move(first, f, place, in_class);
            else kept.emplace(text(f.name), tokens[f.body].partner - f.body);
            i = tokens[f.body].partner + 1;
        }
    }
};

} // namespace

void drop_blocks(std::string& source, std::string_view name) {
    const std::string open = "#ifdef " + std::string(name) + "\n";
    for (size_t at = source.find(open); at != source.npos; at = source.find(open, at + 1)) {
        size_t depth = 1, line = at + open.size();
        while (depth && line < source.size()) {
            const size_t end = std::min(source.find('\n', line), source.size());
            const std::string_view text(source.data() + line, end - line);
            if (text.rfind("#if", 0) == 0) ++depth;
            else if (text.rfind("#endif", 0) == 0) --depth;
            else if (text.rfind("#el", 0) == 0 && depth == 1) break;
            line = std::min(end + 1, source.size());
        }
        if (depth) continue;
        const auto lines = static_cast<size_t>(std::count(source.begin() + at, source.begin() + line, '\n'));
        source.replace(at, line - at, lines, '\n');
    }
}

Pieces divide_header(std::string_view source, const PieceOptions& options) {
    try {
        return Divider(source, options).run();
    } catch (const Failure& f) {
        Pieces out;
        out.error = f.what;
        return out;
    }
}

std::vector<std::vector<size_t>> balance(const std::vector<MovedFunction>& moved, size_t count) {
    count = std::max<size_t>(1, std::min(count, moved.size()));
    // Rounded to 12%, so that a small change of one function seldom sends others to a different group.
    const auto rounded = [&](size_t i) {
        const size_t n = moved[i].tokens;
        const int drop = std::max(0, static_cast<int>(std::bit_width(n)) - 4);
        return n >> drop << drop;
    };
    std::vector<size_t> order(moved.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return rounded(a) > rounded(b); });
    std::vector<std::vector<size_t>> groups(count);
    using Load = std::pair<size_t, size_t>;  // Tokens, group
    std::priority_queue<Load, std::vector<Load>, std::greater<>> loads;
    for (size_t g = 0; g < count; ++g) loads.push({0, g});
    for (const size_t i : order) {
        const auto [load, g] = loads.top();
        loads.pop();
        groups[g].push_back(i);
        loads.push({load + rounded(i), g});
    }
    for (auto& g : groups) std::sort(g.begin(), g.end());
    return groups;
}

std::vector<std::vector<size_t>> in_order(const std::vector<MovedFunction>& moved, size_t count) {
    count = std::max<size_t>(1, std::min(count, moved.size()));
    size_t total = 0, before = 0;
    for (const MovedFunction& f : moved) total += f.tokens;
    std::vector<std::vector<size_t>> groups(count);
    for (size_t i = 0; i < moved.size(); ++i) {
        groups[std::min(count - 1, before * count / std::max<size_t>(total, 1))].push_back(i);
        before += moved[i].tokens;
    }
    std::erase_if(groups, [](const auto& g) { return g.empty(); });
    return groups;
}

} // namespace velosim::compiler
