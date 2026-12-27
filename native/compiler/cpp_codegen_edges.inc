// Tests a clock edge only when a signal behind the clock was written. Part of class Gen.
// Designs have up to thousands of gated clocks, and few of them move in a step. Each edge has a bit in _run, which the
// writers of its signals set as they do for combinational logic. A round reads the marked clocks only, 64 to a
// word, and the processes test the edges they wait for by mask.

    static constexpr size_t kLookFrom = 16; // Edges from which on this pays

    std::vector<std::set<int>> edge_reads_; // What each edge depends on
    std::vector<uint64_t> edge_always_;     // Those to read in every round, by word

    // The edges that start a process, by word: rising and falling
    using EdgeMasks = std::map<size_t, std::pair<uint64_t, uint64_t>>;

    bool looks_at_edges(size_t k) const {
        return k == 0 && parts_.size() == 1 && opts_.threads == 1 && compat() && parts_[k].edge_code.size() >= kLookFrom && !host_forces() && !timed_masks_ && !cov_active_ && !wait_processes_ &&
               !has_seq_udp_ && !startup_edges_ && !delayed_edges_ && !(has_delay_ && !oscillators_.empty()) && !opts_.savable && !opts_.root_access;
    }

    void plan_edges(const std::unordered_map<std::string_view, int>& ids, std::set<int>& used) {
        edge_reads_.clear();
        edge_always_.clear();
        if (!looks_at_edges(0)) return;
        std::set<int> inputs;
        for (const auto& s : sigs_)
            if (s->top_port) inputs.insert(s->id);
        const auto& code = parts_[0].edge_code;
        edge_always_.resize(edge_words(0));
        for (size_t i = 0; i < code.size(); ++i) {
            std::set<int> reads;
            named_storage(code[i], ids, reads);
            // The host stores into an input without a mark.
            if (!only_computes(code[i]) || reads.empty() || intersects(reads, inputs)) {
                edge_always_[i / 64] |= uint64_t{1} << (i % 64);
                reads.clear();
            }
            used.insert(reads.begin(), reads.end());
            edge_reads_.push_back(std::move(reads));
        }
    }

    size_t edge_run_word(size_t w) const { return watch_word_ + watch_words() + w; }
    size_t edge_run_words() const { return edge_always_.size(); }

    static EdgeMasks edge_masks(const Item& it) {
        EdgeMasks masks;
        for (const auto& [id, rising] : it.edge_use) {
            auto& at = masks[static_cast<size_t>(id) / 64];
            (rising ? at.first : at.second) |= uint64_t{1} << (id % 64);
        }
        return masks;
    }
    static void add_edges(EdgeMasks& to, const EdgeMasks& from) {
        for (const auto& [w, m] : from) {
            to[w].first |= m.first;
            to[w].second |= m.second;
        }
    }
    static std::string word_moved(size_t w, const std::pair<uint64_t, uint64_t>& masks) {
        const std::string at = "[" + std::to_string(w) + "] & ";
        return (masks.first ? "(_rose0" + at + lit(masks.first) + ")" : std::string()) + (masks.first && masks.second ? " | " : "") +
               (masks.second ? "(_fell0" + at + lit(masks.second) + ")" : std::string());
    }
    static std::string edges_moved(const EdgeMasks& masks) {
        std::string t;
        for (const auto& [w, m] : masks) t += (t.empty() ? "" : " | ") + word_moved(w, m);
        return "((" + t + ") != 0)";
    }

    // `waited`: the edges that start something. `moves`: what is due (first) and changed (second) after them.
    std::string edge_members(const EdgeMasks& waited, const std::map<std::pair<uint64_t, uint64_t>, EdgeMasks>& moves) const {
        const auto& code = parts_[0].edge_code;
        const size_t words = edge_words(0);
        const std::string count = std::to_string(words);
        std::vector<std::string> notes(words);
        for (const auto& [move, masks] : moves)
            for (const auto& [w, m] : masks)
                notes[w] += "    if (" + word_moved(w, m) + ") { _due |= " + lit(move.first) + ";" + (move.second ? " _changed |= " + lit(move.second) + ";" : std::string()) + " }\n";
        // In the version of the model that doesn't check for changes, nothing is marked.
        const std::string all = !skips_settle_ ? "true" : two_versions_ ? "!_checks" : "";
        std::string look, check;
        std::string calls = "  bool _look_at_edges() {\n    uint64_t _any = 0;\n    _rose0.fill(0);\n    _fell0.fill(0);\n";
        for (size_t w = 0; w < words; ++w) {
            const std::string W = std::to_string(w), prev = edge_word("prev_e0", w), run = "_run[" + std::to_string(edge_run_word(w)) + "]";
            const uint64_t always = w < edge_always_.size() ? edge_always_[w] : ~uint64_t{0};
            look += "  uint64_t _look_at_edges" + W + "(const uint64_t _marked) {\n    uint64_t _now = " + prev + ";\n";
            // Eight at a time, since a wrong guess about one costs more than reading the others.
            for (size_t from = w * 64; from < std::min(code.size(), w * 64 + 64); from += 8) {
                const size_t to = std::min(code.size(), from + 8);
                const uint64_t mask = ((uint64_t{1} << (to - from)) - 1) << (from % 64);
                std::string now;
                for (size_t i = from; i < to; ++i) {
                    now += (now.empty() ? "" : " | ") + std::string("static_cast<uint64_t>(static_cast<uint8_t>(") + code[i] + "))" + (i % 64 ? " << " + std::to_string(i % 64) : "");
                    check += "    if (static_cast<uint64_t>(static_cast<uint8_t>(" + code[i] + ")) != ((" + prev + " >> " + std::to_string(i % 64) + ") & 1ULL)) { vsim_log::message(vsim_log::Level::error, \"VELOSIM_CHECK_SETTLE edge " +
                             std::to_string(i) + "\\n\"); std::abort(); }\n";
                }
                look += "    " + (always & mask ? std::string() : "if (_marked & " + lit(mask) + ") ") + "_now = (_now & " + lit(~mask) + ") | " + now + ";\n";
            }
            look += "    _rose0[" + W + "] = _now & ~" + prev + ";\n    _fell0[" + W + "] = " + prev + " & ~_now;\n    " + prev + " = _now;\n" + notes[w];
            const auto m = waited.find(w);
            look += "    return " + (m == waited.end() ? std::string("0") : word_moved(w, m->second)) + ";\n  }\n";
            if (!skips_settle_) calls += "    _any |= _look_at_edges" + W + "(~0ULL);\n";
            else {
                const std::string marked = all.empty() ? run : "(" + all + " ? ~0ULL : " + run + ")";
                if (always) calls += "    _any |= _look_at_edges" + W + "(" + marked + ");\n";
                else calls += "    if (const uint64_t _marked = " + marked + ") _any |= _look_at_edges" + W + "(_marked);\n";
                calls += "    " + run + " = 0;\n";
            }
        }
        return "  std::array<uint64_t, " + count + "> _rose0{}, _fell0{}; // The edges of this round\n" + look + calls +
               "#ifdef VELOSIM_CHECK_SETTLE\n" + check + "#endif\n    return _any != 0;\n  }\n";
    }
