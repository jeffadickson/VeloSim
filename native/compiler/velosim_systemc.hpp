// SystemC host for VeloSim models: the part of a generated SystemC module that does not depend on the design.
// `velosim_csharp_uhdm --systemc` writes a module that derives from vsim_sc::Module. Needs SystemC 2.3.1 or newer.
#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <systemc>
#include <type_traits>

#include "velosim_verilated.hpp"

namespace vsim_sc {

[[noreturn]] inline void fail(const char* message) {
    std::printf("%%Error: %s\nAborting...\n", message);
    std::fflush(nullptr);
    std::_Exit(1);
}

// Copies a pin into the model's storage for the same port. Returns whether the stored value changed.
template <unsigned W, class Value, class Store> bool load(const Value& v, Store& store) {
    Store next{};
    if constexpr (W > 64) {
        const sc_dt::sc_bv<W> bits(v);
        for (unsigned i = 0; i < (W + 31) / 32; ++i) next.w[i / 2] |= static_cast<uint64_t>(bits.get_word(static_cast<int>(i))) << (i % 2 * 32);
    } else if constexpr (std::is_same_v<Value, double>) {
        if constexpr (W == 32) next = std::bit_cast<uint32_t>(static_cast<float>(v));
        else next = std::bit_cast<uint64_t>(v);
    } else {
        uint64_t bits;
        if constexpr (std::is_integral_v<Value>) bits = v;
        else bits = v.to_uint64();
        // A C++ integer can be wider than the port.
        next = static_cast<Store>(bits & (~uint64_t{0} >> (64 - W)));
    }
    if (next == store) return false;
    store = next;
    return true;
}

template <unsigned W, class Value, class Store> Value value_of(const Store& store) {
    if constexpr (std::is_same_v<Value, double>) {
        if constexpr (W == 32) return std::bit_cast<float>(static_cast<uint32_t>(store));
        else return std::bit_cast<double>(static_cast<uint64_t>(store));
    } else if constexpr (std::is_integral_v<Value>) {
        return static_cast<Value>(store);
    } else {
        sc_dt::sc_bv<W> bits;
        for (unsigned i = 0; i < (W + 31) / 32; ++i) {
            uint64_t word;
            if constexpr (W > 64) word = store.w[i / 2];
            else word = store;
            bits.set_word(static_cast<int>(i), static_cast<sc_dt::sc_digit>(word >> (i % 2 * 32)));
        }
        Value v;
        v = bits;
        return v;
    }
}

template <unsigned W, class Pin, class Store> void store(Pin& pin, const Store& from) {
    pin.write(value_of<W, typename Pin::data_type>(from));
}

// A waveform file and the time step that still has to be written to it. The kernel can evaluate a model several times
// in one step, so a step is written once the next one begins or the file closes.
struct TraceLink {
    VerilatedVcdC* file = nullptr;
    uint64_t due = 0;
    bool pending = false;
    void flush() {
        if (file && pending) file->dump(due);
        pending = false;
    }
    void reach(uint64_t now) {
        if (now != due) flush();
        due = now;
    }
};

} // namespace vsim_sc

// Waveforms of SystemC models. The model writes them as simulated time passes; the program only opens and closes the file.
class VerilatedVcdSc : public VerilatedVcdC {
public:
    VerilatedVcdSc() { link_->file = this; }
    ~VerilatedVcdSc() {
        close();
        link_->file = nullptr;
    }
    void close() {
        link_->flush();
        VerilatedVcdC::close();
    }
    const std::shared_ptr<vsim_sc::TraceLink>& link() const { return link_; }
private:
    std::shared_ptr<vsim_sc::TraceLink> link_ = std::make_shared<vsim_sc::TraceLink>();
};

namespace vsim_sc {

template <class Model> class Module : public ::sc_core::sc_module {
public:
    ~Module() override {
        if (trace_) trace_->flush(); // The file reads the model's storage.
    }
    VerilatedContext* contextp() const { return context_; }
    /// The model starts with the simulation, so this is null before sc_start().
    Model* modelp() const { return model_.get(); }
    bool eventsPending() const { return model_ && model_->eventsPending(); }
    uint64_t nextTimeSlot() const { return model_ ? model_->nextTimeSlot() : ~uint64_t{0}; }
    void final() {
        if (!model_) return;
        context_->time(::sc_core::sc_time_stamp().value());
        model_->final();
        // sc_main() does not ask whether a check failed.
        if (model_->_aborted) stop();
    }
    void trace(VerilatedVcdSc* file, int levels = 99, int = 0) {
        attach(file, levels);
        trace_ = file->link();
        trace_->due = ::sc_core::sc_time_stamp().value();
        trace_->pending = true;
    }
    /// The program calls dump() itself.
    void trace(VerilatedVcdC* file, int levels = 99, int = 0) { attach(file, levels); }
    void trace(::sc_core::sc_trace_file* file) const override { ::sc_core::sc_module::trace(file); }

protected:
    typedef Module SC_CURRENT_USER_MODULE;
    explicit Module(const ::sc_core::sc_module_name& name) : ::sc_core::sc_module(name), context_(Verilated::threadContextp()) {
        SC_METHOD(evaluate);
        sensitive << wake_;
    }
    /// Copies every input into the model and every output out of it.
    virtual void load(Model& model) = 0;
    virtual void store(Model& model) = 0;

private:
    void attach(VerilatedVcdC* file, int levels) {
        if (!model_) fail("trace() is called before sc_start(). Run sc_start(SC_ZERO_TIME) first to complete elaboration.");
        if constexpr (requires { model_->trace(file, levels); }) model_->trace(file, levels);
        else fail("trace() is called on a model that was generated without --trace.");
    }
    [[noreturn]] void stop() {
        if (trace_ && trace_->file) {
            trace_->flush();
            trace_->file->close();
        }
        std::fflush(nullptr);
        std::_Exit(1);
    }
    void start() {
        model_ = std::make_unique<Model>(context_, name());
        // Model time counts ticks of the design's precision and kernel time counts ticks of its own resolution.
        const int resolution = static_cast<int>(std::lround(std::log10(::sc_core::sc_get_time_resolution().to_seconds())));
        if (resolution != context_->timeprecision()) {
            char text[160];
            std::snprintf(text, sizeof text, "SystemC's time resolution is 10^%d s, but the Verilog time precision is 10^%d s. Suggest sc_set_time_resolution() with the precision",
                          resolution, context_->timeprecision());
            fail(text);
        }
    }
    void evaluate() {
        const uint64_t now = ::sc_core::sc_time_stamp().value();
        if (trace_) trace_->reach(now);
        context_->time(now);
        if (!model_) start();
        load(*model_);
        model_->eval();
        store(*model_);
        if (trace_) trace_->pending = true;
        if (model_->_aborted && model_->_finished) stop();
        wake_.cancel();
        if (context_->gotFinish() || !model_->eventsPending()) return;
        const uint64_t next = model_->nextTimeSlot();
        if (next <= now) fail("NONADVANCING_DEADLINE");
        wake_.notify(::sc_core::sc_time::from_value(next - now));
    }

    VerilatedContext* const context_;
    std::unique_ptr<Model> model_;
    std::shared_ptr<TraceLink> trace_;
    ::sc_core::sc_event wake_;
};

} // namespace vsim_sc
