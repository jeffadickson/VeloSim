# generator explore

Looks for designs that reach new code of VeloSim's generator. It didn't beat plain random designs: see CONTINUE.md.

    clang++-19 -O1 -c tools/RandomDesigns/cover.cpp -o cover.o
    cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang-19 -DCMAKE_CXX_COMPILER=clang++-19 -DCMAKE_EXE_LINKER_FLAGS=$PWD/cover.o \
        -DCMAKE_CXX_FLAGS="-march=x86-64-v3 -O1 -fsanitize-coverage=inline-8bit-counters" -DVELOSIM_BUILD_COMPILER=ON -DVELOSIM_VFE_CPP_DIR=.../velosim-frontend/cpp
    cmake --build build --target velosim_csharp_uhdm
    VFE=.../vfe-cs READER=build/bin/velosim_csharp_uhdm generator explore 1 --minutes 15 --jobs 6 --how blind --out start

`--how` is `blind` (plain random designs), `mix` or `vary`. A copy of the folder `start` is a start for further runs.
