#include "Vt.h"
#include <cstdio>

int main() {
    Vt model;
    // Change only the source in the inner loop. A stale binding hidden by
    // an unrelated input transition would otherwise escape detection.
    for (unsigned driver = 0; driver < 256; ++driver) {
        model.driver = driver;
        for (unsigned source = 0; source < 256; ++source) {
            model.src = source;
            model.eval();
            if (model.forced_var != source || model.forced_net != source || model.consumer != driver) {
                std::fprintf(stderr, "src=%u driver=%u net=%u var=%u consumer=%u\n", source, driver,
                             unsigned(model.forced_net), unsigned(model.forced_var), unsigned(model.consumer));
                return 1;
            }
        }
    }
    model.final();
}
