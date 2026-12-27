// velosim_coverage: merge, report and annotate coverage data files.
//
// A data file holds one point per line, C '<key>' <count>. The key is a list
// of \001<name>\002<value> fields. The options, reports and annotated source
// follow the conventions of Verilator's verilator_coverage, so either tool
// can read the files that the other's simulator wrote.
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <vector>

#include "velosim_files.hpp"

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cout.flush();
    vsim_log::error("%%Error: %s\n", message.c_str());
    std::exit(1);
}

// This tool can't go on without any of its files.
std::istringstream read_file(const std::string& name, const char* kind) {
    return vsim_log::read_file(name, {vsim_log::Level::error, std::string("Can't read ") + kind + " file: " + name})
        .match([](std::string text) { return std::istringstream(std::move(text)); },
               [](const vsim_log::Failure& failure) -> std::istringstream { fail(failure.text); });
}
void write_file(const std::string& name, const std::string& text) {
    vsim_log::write_file(name, text, {vsim_log::Level::error, "Can't write file: " + name})
        .switch_on([](const auto&) {}, [](const vsim_log::Failure& failure) { fail(failure.text); });
}

struct Point {
    std::string key;
    uint64_t count = 0;
    std::string file, type, page, comment, hier, lines, thresh, cross_bins;
    std::string fsm_var, fsm_tag;
    bool cross = false;
    int line = 0;

    explicit Point(std::string text) : key(std::move(text)) {
        std::string_view rest = key;
        std::set<std::string_view, std::less<>> seen;
        while (true) {
            const auto start = rest.find('\001');
            if (start == rest.npos) break;
            rest.remove_prefix(start + 1);
            const auto end = std::min(rest.find('\001'), rest.size());
            const auto field = rest.substr(0, end);
            rest.remove_prefix(end);
            const auto split = field.find('\002');
            if (split == field.npos) continue;
            const auto name = field.substr(0, split);
            const auto value = field.substr(split + 1);
            // The first of two fields with one name wins.
            if (!seen.insert(name).second) continue;
            if (name == "f") file = value;
            else if (name == "l") std::from_chars(value.data(), value.data() + value.size(), line);
            else if (name == "t") type = value;
            else if (name == "page") page = value;
            else if (name == "o") comment = value;
            else if (name == "h") hier = value;
            else if (name == "S") lines = value;
            else if (name == "s") thresh = value;
            else if (name == "Cb") cross_bins = value;
            else if (name == "cross") cross = !value.empty();
            else if (name == "Fv") fsm_var = value;
            else if (name == "Fg") fsm_tag = value;
        }
    }
    bool fsm_state() const { return type == "fsm_state"; }
    bool fsm_arc() const { return type == "fsm_arc"; }
    bool fsm() const { return fsm_state() || fsm_arc(); }
    bool reset_arc() const { return fsm_tag == "reset" || fsm_tag == "reset_include"; }
    std::string label() const { return type.empty() ? "point" : type; }
    // State machine points name the instance in their state variable.
    std::string scope() const { return fsm() ? fsm_var.substr(0, fsm_var.rfind('.')) : hier; }
    std::string unit() const { return page.substr(page.find('/') + 1); }
};

struct Options {
    std::set<std::string> inputs;
    std::string annotate, write, write_info, report, filter = "*";
    bool annotate_all = false, annotate_points = false, reset_arcs = false;
    bool rank = false, unlink = false, summary = false, hierarchy = false;
    uint64_t minimum = 10;
    int levels = -1;
    bool ok(uint64_t count) const { return count >= minimum; }
};

// Shell style match with * and ?.
bool glob(std::string_view text, std::string_view pattern) {
    size_t t = 0, p = 0, star = pattern.npos, mark = 0;
    while (t < text.size()) {
        if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            mark = t;
        } else if (p < pattern.size() && (pattern[p] == '?' || pattern[p] == text[t])) {
            ++p;
            ++t;
        } else if (star != pattern.npos) {
            p = star + 1;
            t = ++mark;
        } else return false;
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}

struct Input {
    std::string name;
    std::vector<size_t> covered; // Points hit, one entry per line of the file.
    uint64_t rank = 0, gained = 0;
};

class Database {
public:
    void read(const std::string& name, const Options& options) {
        auto in = read_file(name, "coverage");
        auto& input = inputs.emplace_back(Input{name, {}, 0, 0});
        std::string line;
        while (std::getline(in, line)) {
            if (!line.starts_with("C '")) continue;
            const auto end = line.find("' ", 3);
            if (end == line.npos) continue;
            uint64_t count = 0;
            std::from_chars(line.data() + end + 2, line.data() + line.size(), count);
            auto key = line.substr(3, end - 3);
            auto found = index.find(key);
            if (found == index.end()) {
                Point point(key);
                if (!glob(point.type, options.filter)) continue;
                found = index.emplace(std::move(key), points.size()).first;
                points.push_back(std::move(point));
            }
            points[found->second].count += count;
            if (count) input.covered.push_back(found->second);
        }
    }

    void write(const std::string& name) const {
        std::ostringstream out;
        out << "# SystemC::Coverage-3\n";
        for (const auto& [key, id] : index) out << "C '" << key << "' " << points[id].count << '\n';
        write_file(name, out.str());
    }

    std::vector<Point> points;
    std::map<std::string, size_t> index;
    std::vector<Input> inputs;
};

// Points on each line of each source file, in the order they were read.
using LinePoints = std::map<int, std::set<size_t>>;
using Sources = std::map<std::string, LinePoints>;

Sources map_sources(const Database& db) {
    Sources out;
    for (const auto& entry : db.index) {
        const auto id = entry.second;
        const auto& point = db.points[id];
        if (point.file.empty() || !point.line) continue;
        auto& lines = out[point.file];
        lines[point.line].insert(id);
        // Further lines as "12,14-16".
        std::string_view text = point.lines;
        while (!text.empty()) {
            const auto range = text.substr(0, text.find(','));
            text.remove_prefix(std::min(range.size() + 1, text.size()));
            int first = 0;
            const auto end = range.data() + range.size();
            auto parsed = std::from_chars(range.data(), end, first);
            int last = first;
            if (parsed.ptr != end && *parsed.ptr == '-') std::from_chars(parsed.ptr + 1, end, last);
            if (first > 0)
                for (int line = first; line <= last; ++line) lines[line].insert(id);
        }
    }
    return out;
}

struct Tally { uint64_t hit = 0, total = 0; };
using Tallies = std::map<std::string, Tally>;

constexpr const char* standard_types[] = {"line", "toggle", "branch", "expr", "fsm_state", "fsm_arc"};

void add(Tallies& tallies, const Point& point) {
    auto& tally = tallies[point.label()];
    tally.hit += point.count != 0;
    ++tally.total;
}

void print(const Tallies& tallies, int indent, bool absent) {
    size_t name_width = 0, count_width = 1;
    std::vector<std::pair<std::string, Tally>> rows;
    for (const auto* type : standard_types) {
        name_width = std::max(name_width, std::string_view(type).size());
        const auto found = tallies.find(type);
        if (found != tallies.end()) rows.push_back(*found);
        else if (absent) rows.emplace_back(type, Tally{});
    }
    for (const auto& row : tallies) {
        name_width = std::max(name_width, row.first.size());
        count_width = std::max(count_width, std::to_string(row.second.total).size());
        if (std::find(std::begin(standard_types), std::end(standard_types), row.first) == std::end(standard_types))
            rows.push_back(row);
    }
    for (const auto& [name, tally] : rows) {
        const double percent = tally.total ? 100.0 * static_cast<double>(tally.hit) / static_cast<double>(tally.total) : 0.0;
        std::printf("%*s%-*s : %.1f%% (%*llu/%*llu)\n", indent, "", static_cast<int>(name_width), name.c_str(), percent,
                    static_cast<int>(count_width), static_cast<unsigned long long>(tally.hit),
                    static_cast<int>(count_width), static_cast<unsigned long long>(tally.total));
    }
}

void report_summary(const Database& db) {
    Tallies tallies;
    for (const auto& point : db.points) add(tallies, point);
    if (tallies.empty()) return;
    std::printf("Coverage Summary:\n");
    print(tallies, 2, true);
}

void report_hierarchy(const Database& db, const Options& options) {
    std::map<std::string, Tallies> scopes, units;
    bool merged = false;
    for (const auto& point : db.points) {
        const auto scope = point.scope();
        if (scope.empty()) continue;
        merged |= scope.find_first_of("*?") != scope.npos;
        // A point counts toward its scope and every scope above it.
        for (size_t dot = 0; dot != scope.npos;) {
            dot = scope.find('.', dot + 1);
            add(scopes[scope.substr(0, dot)], point);
        }
        add(units[point.unit()], point);
    }
    if (scopes.empty()) {
        std::printf("%%Warning: --report hierarchy input has no hierarchy fields; printing flat summary instead.\n");
        report_summary(db);
        return;
    }
    if (merged)
        std::printf("Note: hierarchy report contains collapsed hierarchy paths; it is not precise per-instance coverage.\n");
    std::printf("Hierarchy Coverage Summary:\n");
    for (const auto& [name, tallies] : scopes) {
        const auto depth = std::count(name.begin(), name.end(), '.');
        if (options.levels >= 0 && depth > options.levels) continue;
        std::printf("  %s\n", name.c_str());
        print(tallies, 4, false);
    }
    std::printf("Design Unit Coverage Summary:\n");
    for (const auto& [name, tallies] : units) {
        std::printf("  %s\n", name.c_str());
        print(tallies, 4, false);
    }
}

// Pick inputs greedily until no input covers a point the others miss.
void rank(Database& db) {
    std::vector<size_t> order(db.inputs.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return db.inputs[a].covered.size() > db.inputs[b].covered.size();
    });
    std::vector<char> done(db.points.size(), 0);
    for (uint64_t next = 1;; ++next) {
        Input* best = nullptr;
        uint64_t most = 0;
        for (const auto i : order) {
            auto& input = db.inputs[i];
            if (input.rank) continue;
            std::set<size_t> gain;
            for (const auto id : input.covered)
                if (!done[id]) gain.insert(id);
            if (gain.size() > most) {
                best = &input;
                most = gain.size();
            }
        }
        if (!best) break;
        best->rank = next;
        best->gained = most;
        for (const auto id : best->covered) done[id] = 1;
    }
    std::printf("Tests:\n  Covered,     Rank,  RankPts,  Filename\n");
    for (const auto& input : db.inputs)
        std::printf("  %7zu,  %7llu,  %7llu,  \"%s\"\n", input.covered.size(), static_cast<unsigned long long>(input.rank),
                    static_cast<unsigned long long>(input.gained), input.name.c_str());
}

void write_point(std::ostream& out, const Point& point, const Options& options) {
    uint64_t need = options.minimum;
    if (!point.thresh.empty()) {
        need = 0;
        std::from_chars(point.thresh.data(), point.thresh.data() + point.thresh.size(), need);
    }
    char count[32];
    std::snprintf(count, sizeof count, "%06llu", static_cast<unsigned long long>(point.count));
    out << (point.count >= need ? '+' : '-') << count << "  point: type=" << point.type << " comment=" << point.comment
        << " hier=" << point.hier << '\n';
    if (!point.cross || point.cross_bins.empty()) return;
    out << "        //  cross: [";
    for (const char c : point.cross_bins) {
        out << c;
        if (c == ',') out << ' ';
    }
    out << "]\n";
}

void write_fsm_point(std::ostream& out, const Point& point, const Options& options) {
    char count[32];
    std::snprintf(count, sizeof count, "%06llu", static_cast<unsigned long long>(point.count));
    out << (options.ok(point.count) ? ' ' : '%') << count << "        // [";
    if (point.fsm_state()) {
        out << "fsm_state " << point.comment << ']' << (point.count ? "" : " *** UNCOVERED ***");
    } else if (point.fsm_tag == "default") {
        out << "SYNTHETIC DEFAULT ARC: " << point.comment << ']';
    } else {
        out << "fsm_arc " << point.comment << ']';
        if (point.reset_arc() && !options.reset_arcs) out << " [reset arc, excluded from %]";
    }
    out << '\n';
}

void annotate_file(const std::string& name, const LinePoints& lines, const Database& db, const Options& options) {
    auto in = read_file(name, "annotation");
    const auto target = (std::filesystem::path(options.annotate) / std::filesystem::path(name).filename()).string();
    std::ostringstream out;
    out << "//      // verilator_coverage annotation\n";
    // The text after the last newline counts as a line, even if it is empty.
    bool more = true;
    for (int number = 1; more; ++number) {
        std::string text;
        std::getline(in, text);
        more = !in.eof() && !in.fail();
        if (!text.empty() && text.back() == '\r') text.pop_back();
        const auto found = lines.find(number);
        if (found == lines.end()) {
            out << "        " << text << '\n';
            continue;
        }
        uint64_t low = ~uint64_t{0}, high = 0;
        bool fsm = false;
        for (const auto id : found->second) {
            low = std::min(low, db.points[id].count);
            high = std::max(high, db.points[id].count);
            fsm |= db.points[id].fsm();
        }
        char count[32];
        std::snprintf(count, sizeof count, "%06llu", static_cast<unsigned long long>(high));
        out << (options.ok(low) ? ' ' : options.ok(high) ? '~' : '%') << count << ' ' << text << '\n';
        if (options.annotate_points)
            for (const auto id : found->second) write_point(out, db.points[id], options);
        if (!fsm) continue;
        out << "        // [FSM coverage]\n";
        for (const auto id : found->second)
            if (db.points[id].fsm()) write_fsm_point(out, db.points[id], options);
    }
    write_file(target, out.str());
}

void annotate(const Database& db, const Options& options) {
    const auto sources = map_sources(db);
    uint64_t good = 0, total = 0;
    std::vector<const Sources::value_type*> needed;
    for (const auto& source : sources) {
        bool need = options.annotate_all;
        for (const auto& line : source.second) {
            ++total;
            const bool ok = std::all_of(line.second.begin(), line.second.end(),
                                        [&](size_t id) { return options.ok(db.points[id].count); });
            good += ok;
            need |= !ok;
        }
        if (need) needed.push_back(&source);
    }
    std::printf("Annotation Summary:\n  lines with all attached points covered : %5.2f%%  (%llu/%llu)\n",
                static_cast<double>(total ? 100 * good / total : 0), static_cast<unsigned long long>(good),
                static_cast<unsigned long long>(total));
    if (good != total) std::printf("See lines with '%%00' in %s\n", options.annotate.c_str());
    std::error_code ignored;
    std::filesystem::create_directory(options.annotate, ignored);
    for (const auto* source : needed) annotate_file(source->first, source->second, db, options);
}

// The lcov tracefile format, from the geninfo manual page.
void write_info(const Database& db, const Options& options) {
    std::ostringstream out;
    out << "TN:verilator_coverage\n";
    for (const auto& [name, lines] : map_sources(db)) {
        out << "SF:" << name << '\n';
        uint64_t found = 0, hit = 0;
        for (const auto& [line, ids] : lines) {
            uint64_t count = 0;
            std::vector<uint64_t> branches;
            for (const auto id : ids) {
                const auto& point = db.points[id];
                if (point.fsm_arc()) continue;
                count = std::max(count, point.count);
                if (!point.fsm_state()) branches.push_back(point.count);
            }
            out << "DA:" << line << ',' << count << '\n';
            if (branches.size() < 2) continue;
            for (size_t i = 0; i < branches.size(); ++i) {
                out << "BRDA:" << line << ",0," << i << ',' << branches[i] << '\n';
                hit += options.ok(branches[i]);
            }
            found += branches.size();
        }
        out << "BRF:" << found << "\nBRH:" << hit << "\nend_of_record\n";
    }
    write_file(options.write_info, out.str());
}

void usage() {
    std::puts(
        "Usage: velosim_coverage [options] <data files>\n"
        "  --annotate <dir>      write source files with counts beside each line\n"
        "  --annotate-all        annotate files that are fully covered too\n"
        "  --annotate-min <n>    hits that make a point covered (default 10)\n"
        "  --annotate-points     list each point under its line\n"
        "  --filter-type <glob>  use only points of matching types\n"
        "  --include-reset-arcs  count state machine reset arcs\n"
        "  --levels <n>          depth of the hierarchy report\n"
        "  --rank                rank the data files by what each adds\n"
        "  --report <kinds>      summary, hier or both, separated by a comma\n"
        "  --unlink              delete the data files after --write or --write-info\n"
        "  --write <file>        write one merged data file\n"
        "  --write-info <file>   write an lcov tracefile\n"
        "  --version             print the version");
}

template<class T> T number(const std::string& option, const std::string& text) {
    T value{};
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) fail("Invalid number for " + option + ": " + text);
    return value;
}

Options parse(int argc, char** argv) {
    Options out;
    const std::unordered_map<std::string, std::string*> values = {
        {"annotate", &out.annotate}, {"write", &out.write}, {"write-info", &out.write_info},
        {"report", &out.report}, {"filter-type", &out.filter}};
    const std::unordered_map<std::string, bool*> flags = {
        {"annotate-all", &out.annotate_all}, {"annotate-points", &out.annotate_points},
        {"include-reset-arcs", &out.reset_arcs}, {"rank", &out.rank}, {"unlink", &out.unlink}};
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.empty() || arg[0] != '-') {
            out.inputs.insert(arg);
            continue;
        }
        auto name = arg.substr(arg.starts_with("--") ? 2 : 1);
        auto operand = [&]() -> std::string {
            if (++i >= argc) fail("Missing value for " + arg);
            return argv[i];
        };
        // A driver may pass an option and its number as one argument.
        std::string joined;
        if (const auto space = name.find(' '); space != name.npos) {
            joined = name.substr(space + 1);
            name.resize(space);
        }
        auto next = [&] { return joined.empty() ? operand() : joined; };
        if (const auto found = values.find(name); found != values.end()) *found->second = next();
        else if (const auto flag = flags.find(name); flag != flags.end()) *flag->second = true;
        else if (name.starts_with("no-") && flags.contains(name.substr(3))) *flags.at(name.substr(3)) = false;
        else if (name == "annotate-min") out.minimum = number<uint64_t>(arg, next());
        else if (name == "levels") out.levels = number<int>(arg, next());
        else if (name == "help" || name == "h") {
            usage();
            std::exit(0);
        } else if (name == "version" || name == "V") {
            std::puts("velosim_coverage (data format SystemC::Coverage-3)");
            std::exit(0);
        } else fail("Invalid option: " + arg);
    }
    for (size_t start = 0; start < out.report.size();) {
        const auto end = std::min(out.report.find(',', start), out.report.size());
        const auto kind = out.report.substr(start, end - start);
        if (kind == "summary") out.summary = true;
        else if (kind == "hier" || kind == "hierarchy") out.hierarchy = true;
        else fail("Invalid --report option: " + out.report);
        start = end + 1;
    }
    if (out.inputs.empty()) out.inputs.insert("coverage.dat");
    return out;
}

} // namespace

int main(int argc, char** argv) {
    const auto options = parse(argc, argv);
    Database db;
    for (const auto& name : options.inputs) db.read(name, options);
    if (options.summary) report_summary(db);
    if (options.hierarchy) report_hierarchy(db, options);
    if (options.report.empty() && !options.rank && options.write.empty() && options.write_info.empty()) report_summary(db);
    if (!options.annotate.empty()) annotate(db, options);
    if (options.rank) rank(db);
    if (!options.write.empty()) db.write(options.write);
    if (!options.write_info.empty()) write_info(db, options);
    if (options.unlink && !(options.write.empty() && options.write_info.empty()))
        for (const auto& name : options.inputs) std::remove(name.c_str());
    return 0;
}
