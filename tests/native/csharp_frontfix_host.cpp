// Supplies the imported C function for the frontfix probe.
#include "csharp_host.cpp"
#include "svdpi.h"

extern "C" int frontfix_sum(const svOpenArrayHandle h) {
    int sum = 0;
    for (int i = svLow(h, 1); i <= svHigh(h, 1); ++i) sum += *static_cast<int*>(svGetArrElemPtr1(h, i));
    return sum;
}
