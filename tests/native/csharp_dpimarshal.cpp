// C side of csharp_dpimarshal.sv. Prototypes follow IEEE 1800-2023 Annex H.
#include "svdpi.h"

#include <cstring>

namespace {
int anchor[2];
}

extern "C" {
int leaf_id(int v, int* id);

int c_scalars(unsigned char b, short s, long long l, double r, float f, const char* t) {
    return b == 200 && s == -3 && l == 0x100000002LL && r == 2.5 && f == 0.25f && !std::strcmp(t, "text");
}

void c_vectors(const svBitVecVal* h, const svLogicVecVal* w, const svBitVecVal* s,
               svLogicVecVal* inverted, svBitVecVal* swapped) {
    const bool ok = *h == 0x12ab && *s == 0x1122;
    for (int i = 0; i < 3; ++i) {
        inverted[i].aval = ok ? ~w[i].aval : 0;  // Bits above the declared width are ignored.
        inverted[i].bval = 0;
    }
    *swapped = 0xffff0000u | ((*swapped & 0xff) << 8) | ((*swapped >> 8) & 0xff);
}

void* c_handle(void* old) { return old ? &anchor[1] : &anchor[0]; }
int c_handles(const void** h) { return h[0] == &anchor[0] && h[1] == &anchor[1]; }

void c_fixed(const int* v, short* o, const char** s) {
    o[0] = static_cast<short>(v[5]);
    o[1] = static_cast<short>(-v[0]);
    s[0] = "one";
    s[1] = "two";
}

int c_open(const svOpenArrayHandle v, const svOpenArrayHandle w) {
    if (svDimensions(v) != 1 || svLow(v, 1) != 0 || svHigh(v, 1) != 3) return -1;
    if (svDimensions(w) != 2 || svLeft(w, 1) != 2 || svRight(w, 1) != 1 || svLeft(w, 2) != -1 || svRight(w, 2) != 1) return -2;
    int sum = 0;
    for (int i = 0; i < 4; ++i) sum += *static_cast<int*>(svGetArrElemPtr1(v, i));
    for (int i = 1; i <= 2; ++i)
        for (int j = -1; j <= 1; ++j) {
            int* p = static_cast<int*>(svGetArrElemPtr2(w, i, j));
            *p = -*p;
        }
    return sum;
}

int c_system(int v) { return v + 1; }

int c_call(int v) {
    int id = 0;
    const int r = leaf_id(v, &id);
    return r == id * 100 + v ? r : -1;
}
}
