#include "svdpi.h"
extern "C" int mix(int x, int y) {
    const unsigned z = static_cast<unsigned>(y);
    return static_cast<int>(static_cast<unsigned>(x) * 3u + (z ^ (z >> 7)));
}
extern "C" void spread(int x, svBitVecVal* w, int* kept) {
    const unsigned v = static_cast<unsigned>(x);
    w[0] = v;
    w[1] = v + 1u;
    w[2] = ~v;
    *kept = static_cast<int>(static_cast<unsigned>(*kept) + v);
}
