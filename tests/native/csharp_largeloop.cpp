#include "svdpi.h"
extern "C" int largeloop_sum(const svOpenArrayHandle x) {
    int total = 0;
    for (int i = svLow(x, 1); i <= svHigh(x, 1); ++i) total += *static_cast<const int*>(svGetArrElemPtr1(x, i));
    return total;
}
