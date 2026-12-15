// Qualification adapter for externally produced packed VFE graphs.
// No source parser or elaborator fallback is linked into the call path.
#include "cpp_codegen.hpp"
#include "vfe/uhdm/uhdm_graph.hpp"
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    using namespace vfe::uhdm;
    if (argc != 3) {
        std::cerr << "usage: velosim_csharp_uhdm graph.uhdm fresh-output.h\n";
        return 2;
    }
    try {
        auto db=UhdmDatabase::load(std::string(argv[1]));
        if (db.designs().size() != 1 || !db.elaboration_errors().empty() ||
            !db.designs().front()->get_field_bool("VpiElaborated") ||
            db.designs().front()->get_field_list("TopModules").size() != 1) {
            std::cerr << "VSIM_INVALID_INPUT_GRAPH expected one elaborated design with one top and no errors\n";
            return 3;
        }
        std::cerr << "classes=" << db.get_factory(UhdmObjectType::ClassDefn).size()
                  << " calls=" << db.get_factory(UhdmObjectType::MethodFuncCall).size()
                  << " tasks=" << db.get_factory(UhdmObjectType::MethodTaskCall).size() << '\n';
        velosim::compiler::EmitOptions opts;
        opts.class_name="Vt";
        opts.verilator_compat=true;
        opts.require_executable_timing=true;
        opts.threads=1;
        auto model=velosim::compiler::emit_cpp26_model(db,opts);
        for (const auto& e:model.errors) std::cerr<<e<<'\n';
        if (!model.ok()) return 4;
        // A previous model must never satisfy a new generation request.
        std::ofstream out(argv[2], std::ios::binary | std::ios::noreplace);
        if (!out) {
            std::cerr << "VSIM_OUTPUT_REQUIRES_NEW_FILE " << argv[2] << '\n';
            return 5;
        }
        out<<model.header_source;
        out.close();
        return out ? 0 : 5;
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 6;
    }
}
