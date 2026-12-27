// Writes down which branches of a program ran, for `generator explore`: a byte for each, in the file that COVER_FILE names. Link it to a program
// built with -fsanitize-coverage=inline-8bit-counters. This file itself has to be built without that.
#include <cstdint>
#include <cstdio>
#include <cstdlib>

static uint8_t *first = nullptr, *last = nullptr;

extern "C" void __sanitizer_cov_8bit_counters_init(uint8_t* from, uint8_t* to) {   // called by each source file, always with all counters
    if (first) return;
    first = from, last = to;
    atexit([] {
        const char* name = getenv("COVER_FILE");
        FILE* f = name ? fopen(name, "wb") : nullptr;
        if (!f) return;
        fwrite(first, 1, last - first, f);
        fclose(f);
    });
}
