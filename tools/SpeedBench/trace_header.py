"""Create an instrumented copy of the runtime for one-model trace capture."""
from pathlib import Path
import sys

source, output = map(Path, sys.argv[1:])
if output.resolve() == source.resolve() or output.exists():
    raise SystemExit("Choose a new output header in a scratch directory")
text = source.read_text()
start = text.index("struct VTimedCalls {")
end = text.index("private:", start)
body = text[start:end]
hooks = r"""
    static void record(bool push, uint64_t deadline, uint64_t turn, Call fn, uint8_t touches) {
        static std::vector<Call> kinds;
        static size_t fired = 0;
        if (fired >= 200000) return;
        static auto* file = std::fopen("calls.trace", "w");
        if (!file) std::abort();
        size_t i = 0;
        while (i < kinds.size() && kinds[i] != fn) ++i;
        if (i == kinds.size()) kinds.push_back(fn);
        std::fprintf(file, "%c %llu %llu %zu %u\n", push ? '+' : '-',
                     static_cast<unsigned long long>(deadline), static_cast<unsigned long long>(turn),
                     i, unsigned(touches));
        if (!push) ++fired;
    }
"""
for anchor, code in [
    ("using Call = void (*)(void*);", hooks),
    ("if (free == NONE)", "record(true, deadline, turn, call, touches);"),
    ("first.at = at = NEVER;", "record(false, at, first.turn, call, touches);"),
]:
    if body.count(anchor) != 1:
        raise SystemExit(f"Check runtime changes near {anchor}")
    if code == hooks:
        body = body.replace(anchor, anchor + code)
    else:
        body = body.replace(anchor, code + "\n        " + anchor)
output.write_text(text[:start] + body + text[end:])
