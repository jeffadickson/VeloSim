// Exercise actual VPI lookup and writeback into generated logic.
// The test must not depend on the names of C++ storage members.
#include "Vt.h"
#include <cstdio>

int main() {
    VerilatedContext context;
    Vt model(&context);
    model.eval();
    char source[]="t.internal_byte", sink[]="t.changed";
    const auto in=vpi_handle_by_name(source,nullptr);
    const auto out=vpi_handle_by_name(sink,nullptr);
    if (!in || !out || vpi_get(vpiSize,in)!=8 || vpi_get(vpiSize,out)!=8) return 2;
    for (unsigned i=0;i<256;++i) {
        s_vpi_value v{};
        v.format=vpiIntVal;
        v.value.integer=i;
        vpi_put_value(in,&v,nullptr,vpiNoDelay);
        if (vpi_chk_error(nullptr)) return 3;
        model.eval();
        vpi_get_value(out,&v);
        if (vpi_chk_error(nullptr) || unsigned(v.value.integer)!=((i+1)&255)) return 4;
    }
    model.final();
    std::puts("FLAT_OK");
}
