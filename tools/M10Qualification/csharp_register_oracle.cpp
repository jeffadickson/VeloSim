// VSIM-M10-QUAL-242. Two Verilator v5.050 drivers leave return values
// or postconditions unchecked. Compile twice against each C# model's
// build0 and parent directories. Define REGISTER_PAIR for the subobj model.
#include "Vt.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <memory>

int main() {
    VerilatedContext context;
    Vt model(&context);
    if (!context.gotFinish() || context.gotError() || model._aborted) return 2;
    Vt::_Owner owner(&model);
#ifdef REGISTER_PAIR
    auto reg=std::make_shared<Vt::cls_3_regA>();
    reg->__sv_new();
    reg->m_build();
    reg->_rng.seed(408004);
    std::array fields{reg->f_fA1,reg->f_fA2};
    if (!fields[0] || !fields[1] || fields[0]==fields[1]) return 1;
    for (auto field:fields)
        if (field->f_m_size!=16) return 1;
    unsigned draws=0;
    for (unsigned active:{0u,1u}) {
        auto moving=fields[active],fixed=fields[1-active];
        fixed->m_set_rand_mode(0);
        fixed->f_value=0xabcdef13;
        moving->m_set_rand_mode(1);
        if (!moving->m_get_rand_mode() || fixed->m_get_rand_mode()) return 1;
        for (unsigned width:{0u,1u,8u,16u,31u,32u,63u,64u}) {
            moving->m_configure(width);
            uint32_t ones=0,zeros=0;
            const uint32_t mask=width>=32 ? UINT32_MAX : (uint32_t{1}<<width)-1;
            for (unsigned trial=0;trial<128;++trial) {
                const bool ok=reg->_randomize();
                const auto value=moving->m_get();
                if (!ok || value>mask || value!=moving->f_value ||
                    fixed->m_get()!=0xabcdef13 || fixed->f_value!=0xabcdef13) {
                    std::fprintf(stderr,"register draw %u failed, active=%u size=%u ok=%d\n",
                                 draws,active,width,int(ok));
                    return 1;
                }
                ones|=uint32_t(value);
                zeros|=~uint32_t(value);
                ++draws;
            }
            // This fixed seed should exercise both polarities of every
            // free bit. It does not establish a probability distribution.
            if ((ones&zeros)!=mask) return 1;
        }
    }
    std::printf("REGISTER_PAIR_OK draws=%u\n",draws);
#else
    auto reg=std::make_shared<Vt::cls_8_t_constraint_global_randMode__reg_r>();
    reg->__sv_new();
    reg->_rng.seed(408005);
    if (!reg->f__dummy) return 1;
    unsigned ok_count=0;
    for (unsigned trial=0;trial<1024;++trial) {
        const auto a=uint32_t(17+trial),b=uint32_t(4000+trial);
        for (unsigned mask=0;mask<4;++mask) {
            reg->f_value=a;
            reg->f__dummy->f_value=b;
            reg->_rand_enabled_f_value=mask&1;
            reg->f__dummy->_rand_enabled_f_value=mask&2;
            const bool ok=reg->_randomize();
            if (ok!=(mask!=0) || (ok && reg->f_value!=reg->f__dummy->f_value) ||
                (!(mask&1) && reg->f_value!=a) || (!(mask&2) && reg->f__dummy->f_value!=b)) {
                std::fprintf(stderr,"equality trial=%u mask=%u ok=%d\n",trial,mask,int(ok));
                return 1;
            }
            ok_count+=ok;
        }
    }
    std::printf("REGISTER_EQUAL_OK feasible=%u infeasible=%u\n",ok_count,4096-ok_count);
#endif
    return context.gotError() || model._aborted ? 1 : 0;
}
