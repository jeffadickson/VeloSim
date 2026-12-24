// VSIM-M10-QUAL-241. Exercise the emitted class entry point directly.
// No generated domain, graph or interval helper computes the expected result.
#include "Vt.h"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>

int main() {
    VerilatedContext context;
    Vt model(&context);
    // These zero-time models execute the original initial block in
    // their constructor. Distinguish startup errors from oracle failures.
    if (!context.gotFinish() || context.gotError() || model._aborted) return 2;
    Vt::_Owner owner(&model);
    constexpr auto low=std::numeric_limits<int32_t>::min();
    constexpr auto high=std::numeric_limits<int32_t>::max();
    constexpr std::array<int32_t,8> states{low,low+1,-4,-2,0,high-2,high-1,high};
    constexpr std::array<int32_t,7> values{low,low+1,-1,0,1,2,high};
    const auto signed_int=[](uint32_t bits){ return std::bit_cast<int32_t>(bits); };
    unsigned attempts=0,success=0;
    for (auto st:states) for (auto stored:values)
    for (unsigned count:{0u,2u,3u,5u,8u}) for (unsigned width:{1u,2u,4u,5u})
    for (unsigned mask=0;mask<16;++mask) {
        Vt::cls_1_Bundle b;
        b.__sv_new();
        b._rng.seed(407002+attempts);
        b.f_st=uint32_t(st);
        b.f_i=uint32_t(stored);
        b.f_child->f_x=3;
        b.f_top=2;
        b.f_table_by_name["extra"]=321;
        b.f_rows.resize(count);
        if (count>0) b.f_rows[0]={123,456};
        if (count>1) b.f_rows[1].resize(width,42);
        if (count>2) b.f_rows[2]={987};
        const auto before=b.f_rows;
        b._rand_enabled_f_i=mask&1;
        b._rand_enabled_f_rows=mask&2;
        b._rand_enabled_f_child=mask&4;
        b._rand_enabled_f_top=mask&8;

        // Compute signed wrap in wider arithmetic. An enabled i can
        // witness the strict inequality exactly when INT_MIN can.
        int64_t endpoint=int64_t(st)+2;
        if (endpoint>high) endpoint-=(int64_t{1}<<32);
        const bool expected=((mask&1 ? low : stored)<endpoint) &&
            ((mask&2) || (count>=3 && count<=7 && width>=2 && width<=4)) &&
            (mask&12); // Two frozen endpoints require 3 < 2.
        const bool ok=b._randomize();
        const auto x=signed_int(b.f_child->f_x),top=signed_int(b.f_top),i=signed_int(b.f_i);
        const auto& rows=b.f_rows;
        const auto& map=b.f_table_by_name;
        const bool stable=signed_int(b.f_st)==st && map.size()==2 && map.contains("aa") &&
            map.contains("extra") && b.f_q.size()==1;
        const bool valid=ok ?
            i<endpoint && x<top && rows.size()>=3 && rows.size()<=7 &&
            rows[0].size()==(count ? 2u : 0u) && rows[1].size()>=2 && rows[1].size()<=4 &&
            rows[2].size()==1 && ((mask&1) || i==stored) && ((mask&2) || rows==before) &&
            ((mask&4) || x==3) && ((mask&8) || top==2) :
            rows==before && x==3 && top==2 && i==stored && stable &&
            map.at("aa")==77 && map.at("extra")==321 && b.f_q.front()==42;
        if (ok!=expected || !stable || !valid || context.gotError() || model._aborted) {
            std::fprintf(stderr,"row counterexample seed=%u st=%d i=%d count=%u width=%u mask=%u expected=%d ok=%d\n",
                407002+attempts,st,stored,count,width,mask,int(expected),int(ok));
            return 1;
        }
        ++attempts;
        success+=ok;
    }
    std::printf("ROW_ORACLE_OK feasible=%u infeasible=%u\n",success,attempts-success);
}
