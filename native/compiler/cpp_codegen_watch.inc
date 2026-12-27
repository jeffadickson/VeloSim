    // ---- Processes that wait for a change ----
    // `always @(clk or en or d) if (!clk) ...`: gate-level memories have thousands of such latches, and few of their
    // inputs change at a time. Comparing all inputs in every round would cost more than the rest of the model. Such a
    // process counts as a reader of its inputs instead, like a cell of settled logic. Its bit in _run comes after those
    // of the cells and says that an input may have changed. Only then the process compares them with the values it last saw.
    struct Watch { std::vector<int> changes; std::set<int> reads; };
    static constexpr size_t kWatchFrom = 128; // Compared values from which on this pays off
    std::vector<Watch> watches_;
    std::unordered_map<int, int> watch_of_; // Of each process
    size_t watch_word_ = 0;                 // Where their bits begin in _run

    size_t watch_words() const { return (watches_.size() + 63) / 64; }
    static std::string watch_hit(int watch) { return "((_hit[" + std::to_string(watch / 64) + "] >> " + std::to_string(watch % 64) + ") & 1ULL)"; }

    bool may_watch() const {
        return parts_[0].chg_code.size() >= kWatchFrom && !host_forces() && !timed_masks_ && !cov_active_ && !wait_processes_ && !has_seq_udp_ && !startup_edges_ && !delayed_edges_ &&
               !opts_.savable && !opts_.root_access;
    }

    // A change of these inputs has to mark the processes, even if no other logic reads them.
    void pin_watched_inputs() {
        if (!may_watch()) return;
        std::set<int> known;
        for (const Sig* s : parts_[0].pins) known.insert(s->id);
        for (const auto& it : items_) known.insert(it->rw.writes.begin(), it->rw.writes.end());
        std::unordered_map<std::string_view, int> ids;
        for (const auto& s : sigs_)
            if (s->top_port && !known.contains(s->id)) ids.emplace(s->cpp, s->id);
        std::set<int> read;
        for (const std::string& code : parts_[0].chg_code) named_storage(code, ids, read);
        for (const auto& s : sigs_)
            if (read.contains(s->id)) parts_[0].pins.push_back(s.get());
    }

    void plan_watches(const std::unordered_map<std::string_view, int>& ids, std::set<int>& used) {
        watches_.clear();
        watch_of_.clear();
        const PartInfo& P = parts_[0];
        if (!may_watch()) return;
        std::map<std::vector<int>, int> known;
        std::unordered_map<int, bool> plain;                   // Compared values that only depend on signals
        std::unordered_map<int, std::set<int>> reads;
        for (int i : P.seq) {
            const Item& it = *items_[static_cast<size_t>(i)];
            if (it.chg_use.empty() || !it.edge_use.empty() || it.wait_process >= 0 || it.delayed_edge >= 0) continue;
            const bool all = std::all_of(it.chg_use.begin(), it.chg_use.end(), [&](int c) {
                const auto [at, fresh] = plain.emplace(c, false);
                if (fresh) {
                    const std::string& code = P.chg_code[static_cast<size_t>(c)];
                    named_storage(code, ids, reads[c]);
                    at->second = only_computes(code) && (!reads[c].empty() || names_nothing(code)); // The start runs those that wait for a constant
                }
                return at->second;
            });
            if (!all) continue;
            const auto [at, fresh] = known.emplace(it.chg_use, static_cast<int>(watches_.size()));
            if (fresh) {
                Watch w;
                w.changes = it.chg_use;
                for (int c : w.changes) w.reads.insert(reads[c].begin(), reads[c].end());
                used.insert(w.reads.begin(), w.reads.end());
                watches_.push_back(std::move(w));
            }
            watch_of_[i] = at->second;
        }
    }

    // Which values other processes still compare in every round.
    std::vector<bool> compared_changes(const PartInfo& P) const {
        std::vector<bool> compared(P.chg_code.size());
        for (int i : P.seq)
            if (!watch_of_.contains(i))
                for (int c : items_[static_cast<size_t>(i)]->chg_use) compared[static_cast<size_t>(c)] = true;
        return compared;
    }

    std::string watch_members() const {
        const PartInfo& P = parts_[0];
        const std::string words = std::to_string(watch_words());
        std::string seen, look, check;
        std::string calls = "  bool _look_at_watches() {\n    uint64_t _any = 0;\n    if (_first_change0) std::fill_n(_run.begin() + " + std::to_string(watch_word_) + ", " + words + ", ~0ULL);\n";
        for (size_t w = 0; w < watch_words(); ++w) {
            const std::string W = std::to_string(w), at = "_run[" + std::to_string(watch_word_ + w) + "]";
            look += "  void _look_at" + W + "() {\n    const uint64_t _marked = " + at + ";\n    " + at + " = 0;\n    uint64_t _found = 0;\n";
            for (size_t n = w * 64; n < std::min(watches_.size(), w * 64 + 64); ++n) {
                std::string now, differ, keep;
                for (int c : watches_[n].changes) {
                    const std::string C = std::to_string(c), old = "_seen" + std::to_string(n) + "_" + C;
                    seen += "  " + P.chg_types[static_cast<size_t>(c)] + " " + old + "{};\n";
                    now += "      const " + P.chg_types[static_cast<size_t>(c)] + " _now" + C + " = " + P.chg_code[static_cast<size_t>(c)] + ";\n";
                    differ += " | static_cast<uint64_t>(!(_now" + C + " == " + old + "))";
                    keep += "      " + old + " = _now" + C + ";\n";
                    check += "    if (!(static_cast<" + P.chg_types[static_cast<size_t>(c)] + ">(" + P.chg_code[static_cast<size_t>(c)] + ") == " + old + ")) { vsim_log::message(vsim_log::Level::error, \"VELOSIM_CHECK_SETTLE watch " + std::to_string(n) + "\\n\"); std::abort(); }\n";
                }
                const std::string bit = std::to_string(n % 64);
                look += "    if (_marked & " + lit(uint64_t{1} << (n % 64)) + ") {\n" + now + "      _found |= (static_cast<uint64_t>(_first_change0)" + differ + ") << " + bit + ";\n" + keep + "    }\n";
            }
            look += "    _hit[" + W + "] = _found;\n  }\n";
            calls += "    if (" + at + ") {\n      _look_at" + W + "();\n      _any |= _hit[" + W + "];\n    } else _hit[" + W + "] = 0;\n";
        }
        return "  std::array<uint64_t, " + words + "> _hit{}; // Processes to run because an input changed\n" + seen + look + calls +
               "#ifdef VELOSIM_CHECK_SETTLE\n" + check + "#endif\n    return _any != 0;\n  }\n";
    }
