// Tests of the divider that moves function bodies out of a header (native/compiler/cpp_pieces.cpp).
#include "cpp_pieces.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

using namespace velosim::compiler;

static int failures = 0;

static void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL: %s\n", what);
}

static Pieces divide(const std::string& source, bool namespaces = true) {
    PieceOptions options;
    options.min_tokens = 1;
    options.namespace_functions = namespaces;
    return divide_header(source, options);
}

static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static std::string all(const Pieces& p) {
    std::string out;
    for (const auto& m : p.moved) out += m.text;
    return out;
}

int main(int argc, char** argv) {
    {
        const auto p = divide("#pragma once\nstruct M {\n  struct R { int x; };\n"
                              "  M(int a = f(1, 2), std::map<int, int> b = std::map<int, int>{}) : a_(a), b_{b} { go(); }\n"
                              "  static inline R* make(const char* s = \"){;\", char c = '}') { return nullptr; }\n"
                              "  [[nodiscard]] virtual bool ok() const noexcept override { return true; }\n"
                              "  ~M() { go(); }\n"
                              "  int a_ = [] { return 1; }(); std::function<void(int)> call;\n};\n");
        const std::string moved = all(p);
        check(p.error.empty() && p.moved.size() == 4, "constructor, destructor, static and virtual functions move");
        check(has(moved, "M::M(int a , std::map<int, int> b ) : a_(a), b_{b}{ go(); }"), "constructor definition");
        check(has(moved, "auto M::make(const char* s , char c )") && has(moved, "->  R* {"), "result type in class scope");
        check(has(moved, "auto M::ok() const noexcept") && has(moved, "M::~M()"), "const member and destructor");
        check(has(p.header, "M(int a = f(1, 2), std::map<int, int> b = std::map<int, int>{});"), "declaration keeps the defaults");
        check(has(p.header, "static  R* make(const char* s = \"){;\", char c = '}');"), "declaration isn't inline");
        check(has(p.header, "int a_ = [] { return 1; }(); std::function<void(int)> call;"), "members stay");
    }
    {
        // Setting many members costs the optimizer minutes, also when the constructor itself is short.
        std::string source = "struct M {\n  M() { go(); }\n  ~M() { go(); }\n  void go() { }\n  struct In { In() { } };\n";
        for (int i = 0; i < 100; ++i) source += "  int a" + std::to_string(i) + "{};\n";
        PieceOptions options;
        options.plain_constructor_class = 500;
        auto p = divide_header(source + "};\n", options);
        check(p.error.empty() && p.moved.size() == 1 && has(all(p), "__attribute__((noinline, optnone)) M::M() { go(); }"),
              "a short constructor of a large class moves");
        std::string marked = source;
        marked.replace(marked.find("M() {"), 0, "VSIM_START_VALUES ");
        p = divide_header(marked + "};\n", options);
        check(p.error.empty() && p.moved.size() == 1 && p.moved[0].plain && has(all(p), "__attribute__((noinline, optnone)) M::M() { go(); }"),
              "a constructor for start values moves without its mark");
        options.plain_constructor_class = 50'000;
        p = divide_header(source + "};\n", options);
        check(p.error.empty() && p.moved.empty(), "a short constructor of a small class stays");
    }
    {
        const auto p = divide("struct M {\n  template <class T> void a(T t) { t(); }\n  constexpr int b() { return 1; }\n"
                              "  bool operator==(const M& o) const { return true; }\n  friend void c(M&) { }\n"
                              "  auto d() { return 1; }\n  std::array<int, 3> e{1, 2, 3};\n  enum { X, Y };\n  union { int u; };\n};\n"
                              "template <class T> struct G { void g() { } };\nint plain() { return 1; }\nstatic void s() { }\n");
        check(p.error.empty() && p.moved.empty(), "templates, constexpr, operators, friends and internal functions stay");
    }
    {
        const auto p = divide("namespace a::b {\n#ifdef X\ninline int f(int v = 3) { return v; }\n#else\ninline int g() { return 1; }\n#endif\n}\n"
                              "extern \"C\" {\ninline API int h() { return 1; }\n}\ninline void a::K::m() { }\n");
        check(p.moved.size() == 4, "functions of namespaces move");
        if (p.moved.size() == 4) {
            check(has(p.moved[0].text, "#ifdef X\nnamespace a::b {") && has(p.moved[0].text, "f(int v )") && has(p.moved[0].text, "}\n#endif"),
                  "condition and namespace around a definition");
            check(has(p.moved[1].text, "#ifdef X\n#else\n"), "other branch");
            check(has(p.moved[2].text, "extern \"C\" {") && has(p.moved[2].text, "API int h()"), "C linkage and attributes");
            check(has(p.moved[3].text, "void a::K:: m()") && !has(p.header, "K::m"), "member defined outside of its class");
        }
    }
    {
        const auto p = divide("#ifndef GUARD_H\n#define GUARD_H\ninline int late();\ninline int late() { return 1; }\n#endif\n");
        check(p.moved.size() == 1 && !has(all(p), "GUARD_H") && !has(p.header, "inline"), "include guard and forward declaration");
    }
    {
        const auto p = divide("struct M { void f() { a = 1'000'000; b = R\"x(})\")x\"; /* } */ c = 0xe+1; // {\n } };\n");
        check(p.error.empty() && p.moved.size() == 1, "literals and comments");
        check(!divide("struct M {\n#if A\n void f() {\n#else\n void g() {\n#endif\n } };\n").error.empty(), "refuses crossed conditions");
        check(!divide("struct M { void f() { ").error.empty(), "refuses unbalanced brackets");
        check(divide("inline void f() { }\nstruct M { void g() { } };\n", false).moved.size() == 1, "members only");
    }
    {
        std::string s = "a\n#ifdef OFF\nb\n#if 1\n#endif\n#endif\nc\n#ifdef OFF\nd\n#else\ne\n#endif\n";
        drop_blocks(s, "OFF");
        check(s == "a\n\n\n\n\n\nc\n#ifdef OFF\nd\n#else\ne\n#endif\n", "drops a block and keeps the line numbers");
    }
    {
        std::vector<MovedFunction> f(5);
        for (size_t i = 0; i < 5; ++i) f[i].tokens = 5 - i;
        const auto g = balance(f, 2);
        check(g.size() == 2 && g[0].size() + g[1].size() == 5, "every function lands in a group");
        check(balance(f, 9).size() == 5 && balance({}, 3).size() == 1, "no empty groups");
        const auto o = in_order(f, 2);
        check(o.size() == 2 && o[0] == std::vector<size_t>{0, 1} && o[1] == std::vector<size_t>{2, 3, 4}, "neighbors stay together");
        size_t placed = 0;
        for (const auto& group : in_order(f, 9)) {
            check(!group.empty(), "no empty groups in order");
            placed += group.size();
        }
        check(placed == 5 && in_order({}, 3).empty(), "every function lands in a group in order");
    }
    {
        PieceOptions options;
        options.min_nested_tokens = 1;
        const auto p = divide_header("struct M { int a() { return 1; } struct C { virtual int b() { return 2; } }; };", options);
        check(p.error.empty() && p.moved.size() == 1 && has(all(p), "M::C::b"), "only functions of nested classes move");
    }
    if (argc > 1) {
        std::ifstream in(argv[1], std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        PieceOptions options;
        options.min_tokens = 200;
        options.namespace_functions = true;
        const auto p = divide_header(text.str(), options);
        check(p.error.empty() && p.moved.size() > 30, "the runtime can be divided");
    }
    if (!failures) std::puts("pieces: all passed");
    return failures != 0;
}
