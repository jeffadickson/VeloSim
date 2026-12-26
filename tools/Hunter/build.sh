#!/bin/bash
# Builds one program of VeloSim, for hunter.sh and Blame.cs.
#     build.sh front|reader|generator SOURCES BUILD JOBS     SOURCES has VeloSim and velosim-frontend
export MSBUILDDISABLENODEREUSE=1   # nothing stays behind that keeps the output open
case $1 in
front) cd "$2/velosim-frontend/csharp" && exec dotnet build src/Vfe.Cli/Vfe.Cli.csproj -c Release --disable-build-servers ;;
generator) cd "$2/VeloSim/tools/RandomDesigns/generator" && exec dotnet build -c Release --disable-build-servers ;;
reader)   # at -O1, because one of its files takes a quarter of an hour at -O3
    cmake -S "$2/VeloSim" -B "$3" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG" -DCMAKE_C_COMPILER=clang-19 -DCMAKE_CXX_COMPILER=clang++-19 \
        -DCMAKE_CXX_FLAGS=-march=x86-64-v3 -DVFE_ENABLE_NATIVE_SIMD=OFF -DVELOSIM_BUILD_COMPILER=ON -DVELOSIM_BUILD_UHDM=OFF -DBUILD_TESTING=ON \
        -DVELOSIM_VFE_CPP_DIR="$2/velosim-frontend/cpp" && exec cmake --build "$3" --target velosim_csharp_uhdm -j "$4" ;;
*) echo "front, reader or generator"; exit 2 ;;
esac
