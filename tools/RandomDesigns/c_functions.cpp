// The C functions that random designs import. The generator declares them (CFunctions). None keeps a state.
#include "svdpi.h"
#include <cstdint>
#include <cstring>

extern "C" {
int c_mix(int a, int b) { return int(uint32_t(a) * 31u ^ uint32_t(b)); }
signed char c_byte(signed char a) { return static_cast<signed char>(a ^ 0x55); }
short c_short(short a, unsigned char b) { return static_cast<short>(a - b); }
long long c_long(long long a, int b) { return static_cast<long long>(uint64_t(a) + uint64_t(int64_t(b))); }
svBit c_parity(const svBitVecVal* a) { return svBit(__builtin_parity(a[0] ^ a[1] ^ (a[2] & 0x3f))); }
double c_half(double a) { return a / 2; }
int c_text(const char* a) { unsigned h = 7; for (; *a; ++a) h = h * 31 + static_cast<unsigned char>(*a); return int(h); }

// z = a + 1, 100 bits
void c_next(const svBitVecVal* a, svBitVecVal* z) {
    uint64_t carry = 1;
    for (int i = 0; i < 4; ++i) { carry += a[i]; z[i] = svBitVecVal(carry); carry >>= 32; }
    z[3] &= 0xf;
}
// z = ~a, 40 bits that can be x
void c_not(const svLogicVecVal* a, svLogicVecVal* z) {
    for (int i = 0; i < 2; ++i) { z[i].aval = ~a[i].aval | a[i].bval; z[i].bval = a[i].bval; }
    z[1].aval &= 0xff; z[1].bval &= 0xff;
}
// The elements of a in the reverse order.
void c_reverse(const svOpenArrayHandle a, const svOpenArrayHandle z) {
    int lo = svLow(a, 1), hi = svHigh(a, 1), to = svHigh(z, 1);
    for (int i = lo; i <= hi; ++i) *static_cast<int*>(svGetArrElemPtr1(z, to - (i - lo))) = *static_cast<int*>(svGetArrElemPtr1(a, i));
}
void c_turn(int* a, int b) { *a = int((uint32_t(*a) << 7 | uint32_t(*a) >> 25) + uint32_t(b)); }
// Exchanges a and b and turns the bits of b around. Returns whether they were the same.
int c_swap(svBitVecVal* a, svBitVecVal* b) {
    int same = 1;
    for (int i = 0; i < 4; ++i) { const svBitVecVal x = a[i]; same &= x == b[i]; a[i] = b[i]; b[i] = ~x; }
    return same;
}
}
