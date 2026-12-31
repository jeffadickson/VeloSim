// Application side of csharp_savedmodel.sv.
#include "Vt.h"
#include <cstdio>
#include <memory>

static void run(Vt& m, int cycles) {
    for (int i = 0; i < 2 * cycles; ++i) {
        m.clk = !m.clk;
        m.eval();
        m.contextp()->timeInc(1);
    }
}

int main(int argc, char** argv) {
    const char* const path = argv[argc - 1];
    VerilatedContext context;
    uint32_t want = 0;
    {
        Vt model(&context);
        model.a = 0x9547312u;
        run(model, 20);
        VerilatedSave file;
        file.open(path);
        if (!file.isOpen()) return 2;
        file << model;
        file.close();
        run(model, 20);
        want = model.sum;
    }
    VerilatedContext fresh;
    Vt model(&fresh);
    run(model, 3); // The file replaces whatever the model did before.
    VerilatedRestore file;
    file.open(path);
    if (!file.isOpen()) return 3;
    file >> model;
    if (fresh.time() != 40 || model.a != 0x9547312u) return 4;
    run(model, 20);
    if (model.sum != want || !want) {
        std::printf("got %u, expected %u\n", model.sum, want);
        return 5;
    }
    std::puts("SAVEDMODEL_OK");
}
