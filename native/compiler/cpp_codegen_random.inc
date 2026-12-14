// Included inside Gen. Validate and emit two-state object randomization.
    // Validate the complete dynamic family before emitting any draws.
    // A base handle may designate a constrained derived object. Old packed
    // databases cannot distinguish lost qualifiers from a plain class.
    std::unordered_set<Cls*> random_classes_;
    bool prepare_random(Cls* type, Node* call) {
        if (!compat() || opts_.four_state || opts_.threads != 1 || !type || type->is_interface) {
            unsupported(call, "object randomization requires a concrete single-thread two-state model");
            return false;
        }
        while (type->base) type = type->base;
        if (random_classes_.contains(type)) return true;
        std::vector<Cls*> family;
        for (auto& entry : classes_) {
            auto* c = entry.get();
            if (!class_assignable(c, type)) continue;
            family.push_back(c);
            bool marked = false;
            for (auto* tag : lst(c->node, "Attributes"))
                if (tag->name() == "vfe.random_fields" && tag->get_field_string("VpiValue") == "1")
                    marked = true;
            if (!marked || !lst(c->node, "Constraints").empty()) {
                unsupported(call, marked ? "class randomization requires constraint solving" :
                                           "random field metadata missing, rebuild with VFE-M10-RAND-029");
                return false;
            }
            for (auto* v : lst(c->node, "Variables")) {
                const auto kind = v->get_field_int("VpiRandType");
                if (kind == 1) continue;
                const auto field = c->field_map.find(v->name());
                const auto t = v->object_type();
                const bool integral = t == OT::ByteVar || t == OT::ShortIntVar || t == OT::IntVar ||
                    t == OT::LongIntVar || t == OT::IntegerVar || t == OT::BitVar || t == OT::LogicVar;
                if (kind != 2 || !integral || field == c->field_map.end() || field->second->node != v ||
                    field->second->static_prop || field->second->w > 64 || !v->get_field_bool("VpiIsRandomized")) {
                    unsupported(call, "object randomization needs nonstatic rand integral fields up to 64 bits: " + v->name());
                    return false;
                }
            }
        }
        random_classes_.insert(family.begin(), family.end());
        return true;
    }

    static bool random_builtin(const std::string& name) {
        return name == "randomize" || name == "srandom" || name == "get_randstate" ||
               name == "set_randstate" || name == "rand_mode";
    }

    std::string random_call(Node* call, Cls* cls, const std::string& receiver) {
        auto args = lst(call, "Tf_call_args");
        const auto name = call->name();
        if (!prepare_random(cls, call)) return "0ULL";
        if (args.empty() && name == "randomize") return receiver + "_randomize()";
        // Setter tasks cannot be used to fabricate a numeric result.
        const bool task = call->object_type() == OT::MethodTaskCall || call->object_type() == OT::TaskCall;
        if (!task && (name == "srandom" || name == "set_randstate" || name == "rand_mode")) {
            unsupported(call, "random state setter used as a value");
            return "0ULL";
        }
        if (args.empty() && name == "get_randstate") return receiver + "_save_random()";
        if (args.size() == 1 && name == "set_randstate" &&
            (is_str_expr(args[0]) || (args[0]->object_type() == OT::Constant &&
             args[0]->get_field_string("VpiValue").starts_with("STRING:"))))
            return receiver + "_restore_random(" + gen_str_expr(args[0]) + ")";
        if (args.size() == 1 && (name == "srandom" || name == "rand_mode")) {
            auto seed = gen(args[0], 32, false);
            if (name == "rand_mode") return receiver + "_set_all_random(((" + seed + ") & 1ULL) != 0)";
            return receiver + "_rng.seed(static_cast<uint32_t>(" + seed + "))";
        }
        unsupported(call, "unsupported object randomization arguments to " + name);
        return "0ULL";
    }

    // Emit only for referenced class families. One generator belongs to
    // the root subobject, including when accessed through a base handle.
    std::string random_members(Cls* c) const {
        if (!random_classes_.contains(c)) return {};
        std::string code;
        // Save and restore use the standard engine stream format within
        // one toolchain. Parse into a temporary before replacing live state.
        if (!c->base) code = R"CPP(    std::mt19937_64 _rng{_g_top->_object_seeds()};
    std::string _save_random() const {
      std::ostringstream out;
      out.imbue(std::locale::classic());
      out << _rng;
      return out.str();
    }
    void _restore_random(const std::string& state) {
      std::istringstream in(state);
      in.imbue(std::locale::classic());
      std::mt19937_64 next;
      if (!(in >> next) || in.peek() != std::char_traits<char>::eof()) {
        std::fputs("VSIM_INVALID_RANDOM_STATE\n", stderr);
        _g_top->_record_task(true, true);
      }
      _rng = next;
    }
    virtual int _randomize() {
      m_pre_randomize();
      _draw_fields();
      m_post_randomize();
      return 1;
    }
)CPP";
        std::string draw, mode;
        if (c->base) {
            draw = "      " + c->base->cpp + "::_draw_fields();\n";
            mode = "      " + c->base->cpp + "::_set_all_random(on);\n";
        }
        for (auto* f : c->fields) {
            if (f->node->get_field_int("VpiRandType") != 2) continue;
            const auto enabled = "_rand_enabled_" + f->cpp;
            code += "    bool " + enabled + " = true;\n";
            mode += "      " + enabled + " = on;\n";
            draw += "      if (" + enabled + ") " + f->cpp + " = static_cast<" + stype(f->w) +
                    ">(_rng() & " + lit(maskv(f->w)) + ");\n";
        }
        return code + "    virtual void _draw_fields() {\n" + draw + "    }\n" +
               "    virtual void _set_all_random(bool on) {\n" + mode + "    }\n";
    }
