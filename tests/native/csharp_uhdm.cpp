// Qualification adapter for externally produced packed VFE graphs.
// No source parser or elaborator fallback is linked into the call path.
#include "cpp_codegen.hpp"
#include "vfe/uhdm/uhdm_graph.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    using namespace vfe::uhdm;
    const bool split=argc==6 && std::string(argv[3])=="--no-inline" && argv[4][0];
    const bool public_flat=argc==4 && std::string(argv[3])=="--public-flat-rw";
    const bool four_state=argc==4 && std::string(argv[3])=="--four-state";
    const bool startup=argc==6 && std::string(argv[3])=="--split-initial" && argv[4][0];
    if (argc != 3 && !split && !public_flat && !four_state && !startup) {
        std::cerr << "usage: velosim_csharp_uhdm graph.uhdm fresh-output.h [--no-inline prefix existing-class-dir | --public-flat-rw | --four-state | --split-initial basename existing-dir]\n";
        return 2;
    }
    try {
        auto db=UhdmDatabase::load(std::string(argv[1]));
        if (db.designs().size() != 1 || !db.elaboration_errors().empty() ||
            !db.designs().front()->get_field_bool("VpiElaborated") ||
            db.designs().front()->get_field_list("TopModules").empty()) {
            std::cerr << "VSIM_INVALID_INPUT_GRAPH expected one elaborated design with at least one top and no errors\n";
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
        // Keep module data live and register its original SV names for
        // flat VPI access. This is independent of process inlining.
        opts.emit_vpi=public_flat;
        opts.four_state=four_state;
        opts.enable_coroutines=!four_state;
        if (startup) {
            if (!std::filesystem::is_directory(argv[5])) return 2;
            opts.initial_source_filename=argv[4];
        }
        if (split) {
            opts.inline_processes=false;
            opts.class_source_prefix=argv[4];
            if (!std::filesystem::is_directory(argv[5])) return 2;
        }
        auto model=velosim::compiler::emit_cpp26_model(db,opts);
        for (const auto& e:model.errors) std::cerr<<e<<'\n';
        if (!model.ok()) return 4;
        // A previous model must never satisfy a new generation request.
        if (startup && !model.initial_source.empty()) {
            if (std::filesystem::exists(argv[2])) return 5;
            auto path=std::filesystem::path(argv[5])/opts.initial_source_filename;
            std::ofstream part(path,std::ios::binary | std::ios::noreplace);
            if (!part) {
                std::cerr<<"VSIM_OUTPUT_REQUIRES_NEW_FILE "<<path<<'\n';
                return 5;
            }
            part<<model.initial_source;
            part.close();
            if (!part) return 5;
        }
        if (split) {
            if (std::filesystem::exists(argv[2])) return 5;
            for (const auto& file:model.class_sources) {
                auto path=std::filesystem::path(argv[5])/file.filename;
                std::ofstream part(path,std::ios::binary | std::ios::noreplace);
                if (!part) {
                    std::cerr<<"VSIM_OUTPUT_REQUIRES_NEW_FILE "<<path<<'\n';
                    return 5;
                }
                part<<file.source;
                part.close();
                if (!part) return 5;
            }
        }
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
