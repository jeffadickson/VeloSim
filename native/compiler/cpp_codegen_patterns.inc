// Text of a whole structure, array or object, as %p shows it (IEEE 1800-2023 21.2.1.7).
// Part of the generator class in cpp_codegen.cpp.

    // Appends the statements that write one value of a flat unpacked type. The generated code
    // reads the words or four-state value at `_bits`; `_at` is the position just above the bits still to be read.
    bool flat_pattern(Node* type, std::string& code, bool four, int depth = 0) {
        type = unwrap_ts(type);
        if (!type || too_deep(depth)) return false;
        const auto kind = type->object_type();
        if (kind == OT::StructTypespec && !type->get_field_bool("VpiPacked")) {
            const auto members = lst(type, "Members");
            if (members.empty()) return false;
            for (size_t i = 0; i < members.size(); ++i) {
                code += "_out += \"" + std::string(i ? ", " : "'{") + cstr(members[i]->name()) + ":\"; ";
                if (!flat_pattern(ref1(members[i], "Typespec"), code, four, depth + 1)) return false;
            }
            code += "_out += \"}\"; ";
            return true;
        }
        if (kind == OT::ArrayTypespec) {
            if (type->get_field_int("VpiArrayType") != V::VpiStaticArray) return false;
            const auto ranges = lst(type, "Ranges");
            if (ranges.empty()) return false;
            for (size_t i = 0; i < ranges.size(); ++i) {
                const ConstVal left = parse_const(ref1(ranges[i], "Left_expr")), right = parse_const(ref1(ranges[i], "Right_expr"));
                if (!left.ok || !right.ok || left.fill || right.fill) return false;
                code += pattern_loop("_i" + std::to_string(depth) + "_" + std::to_string(i),
                                     std::llabs(const_s64(left) - const_s64(right)) + 1);
            }
            if (!flat_pattern(ref1(type, "Elem_typespec"), code, four, depth + 1)) return false;
            for (size_t i = 0; i < ranges.size(); ++i) code += "} _out += \"}\"; ";
            return true;
        }
        const int64_t width = ts_width(type);
        if (width < 1 || width > kMaxWidth) return false;
        const std::string w = std::to_string(width);
        code += "_at -= " + w + "; _out += ";
        if (four) code += "vsim_rt::pattern_hex(vsim_rt::fmt_logic(_bits.template slice<" + w + ">(_at), false)); ";
        else code += "vsim_rt::pattern_bits(_bits, _at, " + w + "); ";
        return true;
    }

    static std::string pattern_loop(const std::string& index, int64_t count) {
        return "_out += \"'{\"; for (int64_t " + index + " = 0; " + index + " < " + std::to_string(count) + "; ++" + index +
               ") { if (" + index + ") _out += \", \"; ";
    }

    // The text of an unpacked type stored as plain bits. Empty for any other type.
    std::string flat_record_text(Node* type, const std::string& value, uint32_t width, bool four = false) {
        type = unwrap_ts(type);
        if (!type || (type->object_type() != OT::StructTypespec && type->object_type() != OT::ArrayTypespec) ||
            type->get_field_bool("VpiPacked") || ts_width(type) != width) return {};
        std::string body;
        if (!flat_pattern(type, body, four)) return {};
        return "[&]() -> std::string { " +
               (four ? "const auto& _bits = " + value + "; " :
                width > 64 ? "const auto _word = " + value + "; const uint64_t* _bits = _word.w; "
                           : "const uint64_t _word = static_cast<uint64_t>(" + value + "); const uint64_t* _bits = &_word; ") +
               "uint32_t _at = " + std::to_string(width) + "; std::string _out; " + body + "return _out; }()";
    }

    std::string packed_text(Node* type, const std::string& value, uint32_t width) {
        if (auto text = flat_record_text(type, value, width); !text.empty()) return text;
        return "vsim_rt::pattern_hex(vsim_rt::FmtArg::" +
               (width > 64 ? "wide((" + value + ").w, " : "u64(static_cast<uint64_t>(" + value + "), ") +
               std::to_string(width) + ", false))";
    }

    static std::string real_text(const std::string& value, bool is_shortreal) {
        return "vsim_rt::fmt_real(" + (is_shortreal
            ? "static_cast<double>(vsim_rt::sv_bits_to_shortreal(static_cast<uint32_t>(" + value + ")))"
            : "std::bit_cast<double>(static_cast<uint64_t>(" + value + "))") + ", 'g', 0, -1)";
    }

    // An object inside a larger value shows its class, not its contents, so that cyclic
    // structures end.
    std::string handle_text(Cls* cls, const std::string& value) {
        const std::string null = "std::string(\"null\")";
        if (cls->is_interface) return "((" + value + ") ? std::string(\"@obj\") : " + null + ")";
        type_label_roots_.insert(family_root(cls));
        return "((" + value + ") ? std::string((" + value + ")->__sv_type_label()) : " + null + ")";
    }

    std::string record_member_text(const MixedRecMember& member, const std::string& value, int depth) {
        if (member.is_str) return "vsim_rt::pattern_string(" + value + ")";
        if (member.cls) return handle_text(member.cls, value);
        if (member.nested_rec) return mixed_record_format_body(value, member.nested_rec, depth + 1);
        if (member.is_real) return real_text(value, member.is_shortreal);
        if (opts_.four_state) return "vsim_rt::pattern_hex(vsim_rt::fmt_logic(" + value + ", false))";
        const bool element = member.seq_akind != 0 || !member.arr_dims.empty() || !member.row_kinds.empty();
        return packed_text(element ? member.elem_ts : member.ts, value, member.w);
    }

    // Containers in a record hold their elements in declaration order.
    std::string nested_text(const std::string& container, size_t rank, const std::function<std::string(const std::string&)>& element) {
        std::string open, close, source = container;
        for (size_t i = 0; i < rank; ++i) {
            const std::string item = "_e" + std::to_string(i), first = "_f" + std::to_string(i);
            open += "_out += \"'{\"; bool " + first + " = true; for (const auto& " + item + " : " + source + ") { if (!" + first +
                    ") _out += \", \"; " + first + " = false; ";
            close += "} _out += \"}\"; ";
            source = item;
        }
        return "[&]() -> std::string { std::string _out; " + open + "_out += " + element(source) + "; " + close + "return _out; }()";
    }

    std::string mixed_record_format_body(const std::string& value, Node* type, int depth = 0) {
        const auto found = too_deep(depth) ? mixed_rec_defs_.end() : mixed_rec_defs_.find(unwrap_ts(type));
        if (found == mixed_rec_defs_.end()) return "std::string(\"'{}\")";
        const auto members = found->second.members;
        std::string code = "std::string(\"'{\")";
        for (size_t i = 0; i < members.size(); ++i) {
            const auto& member = members[i];
            const std::string field = value + "." + member.cpp_field;
            const size_t rank = member.seq_akind != 0 ? 1 : member.arr_dims.size() + member.row_kinds.size();
            code += " + \"" + std::string(i ? ", " : "") + cstr(member.sv_name) + ":\" + ";
            code += member.map ? nested_array_text(member_array(member, 0), "(" + field + ")")
                : rank == 0 ? record_member_text(member, field, depth)
                : nested_text("(" + field + ")", rank, [&](const std::string& e) { return record_member_text(member, e, depth); });
        }
        return code + " + \"}\"";
    }

    std::string mixed_record_format_expr(const std::string& value, Node* type, const Sig* root) {
        if (root && !root->local && cur_rw_) cur_rw_->reads.insert(root->id);
        return "vsim_rt::FmtArg::raw_str([&]() { const auto& _mr = " + value + "; return " +
               mixed_record_format_body("_mr", type) + "; }())";
    }

    std::string record_sequence_format(const MixedRecAccess& sequence) {
        if (sequence.root_sig && !sequence.root_sig->local && cur_rw_) cur_rw_->reads.insert(sequence.root_sig->id);
        return "vsim_rt::FmtArg::raw_str(" + nested_text("(" + sequence.expr + ")", std::max<size_t>(sequence.seq_mf.row_kinds.size(), 1),
            [&](const std::string& e) { return record_member_text(sequence.seq_mf, e, 0); }) + ")";
    }

    std::string array_element_text(Arr* array, const std::string& value) {
        if (array->string_record) {
            const auto fields = lst(array->string_record, "Members");
            std::string code = "\"'{";
            for (size_t i = 0; i < fields.size(); ++i)
                code += std::string(i ? ", " : "") + cstr(fields[i]->name()) + ":\" + vsim_rt::pattern_string(" + value + "[" + std::to_string(i) + "]) + \"";
            return "std::string(" + code + "}\")";
        }
        if (array->elem_is_str) return "vsim_rt::pattern_string(" + value + ")";
        if (!array->elem_vif_def.empty()) return "std::string((" + value + ")._path)";
        if (array->elem_cls) return handle_text(array->elem_cls, value);
        if (array->elem_mixed_rec) return mixed_record_format_body(value, array->elem_mixed_rec);
        if (array->elem_is_real) return real_text(value, array->elem_is_shortreal);
        return packed_text(array->ets, value, array->ew);
    }

    // Elements whose text is not that of a plain number.
    bool own_element_text(Arr* array) {
        return array->elem_is_str || array->elem_is_real || array->elem_cls || array->elem_mixed_rec ||
               !array->elem_vif_def.empty() || !flat_record_text(array->ets, "0", array->ew).empty();
    }

    static bool has_array_text(const Arr* array) { return array->akind != 3 && !array->elem_is_event; }

    // An array variable or property, from the left bound to the right bound of each dimension.
    std::string array_text(Arr* array, const std::string& access) {
        const auto element = [&](const std::string& e) { return array_element_text(array, e); };
        if (array->akind != 0 || !array->axes.empty()) return nested_text(access, std::max<size_t>(array->axes.size(), 1), element);
        auto bounds = array->fixed_bounds;
        if (bounds.empty() && array->fixed_axes.size() > 1)
            for (const auto& [low, count] : array->fixed_axes) bounds.emplace_back(low, low + static_cast<int64_t>(count) - 1);
        if (bounds.empty()) bounds.emplace_back(array->left, array->right);
        std::string code = "[&]() -> std::string { const auto& _a = " + access + "; std::string _out; ", offset = "0";
        for (size_t i = 0; i < bounds.size(); ++i) {
            const int64_t count = i || bounds.size() > 1 ? std::llabs(bounds[i].first - bounds[i].second) + 1 : array->depth;
            const std::string index = "_i" + std::to_string(i), n = std::to_string(count);
            code += pattern_loop(index, count);
            offset = "(" + offset + ") * " + n + " + " +
                     (bounds[i].first > bounds[i].second ? "(" + std::to_string(count - 1) + " - " + index + ")" : index);
        }
        code += "_out += " + element("_a[static_cast<size_t>(" + offset + ")]") + "; ";
        for (size_t i = 0; i < bounds.size(); ++i) code += "} _out += \"}\"; ";
        return code + "return _out; }()";
    }

    // Elements that are not plain bits, or that have members of their own.
    bool needs_array_text(Arr* array) {
        return has_array_text(array) && (array->elem_is_real || array->elem_cls || array->elem_mixed_rec ||
                                         !array->elem_vif_def.empty() || !flat_record_text(array->ets, "0", array->ew).empty());
    }

    // The declared type of an operand that names a variable, a member or an element.
    Node* pattern_type(Node* value) {
        switch (value->object_type()) {
            case OT::RefObj:
                if (Ref r = resolve_ref(value); r.sig && r.sig->node) return ref1(r.sig->node, "Typespec");
                if (Node* const named = ref1(value, "Actual_group"); named && named->object_type() == OT::Parameter) return ref1(named, "Typespec");
                return nullptr;
            case OT::BitSelect:
                if (MixedRecAccess ma = resolve_mixed_rec_access(value); ma.ok) return ma.is_packed_slice ? nullptr : ma.leaf_ts;
                if (Ref b = base_of(value); b.arr && b.arr->axes.empty()) return b.arr->ets;
                return nullptr;
            case OT::HierPath: {
                if (MixedRecAccess ma = resolve_mixed_rec_access(value); ma.ok) return ma.is_packed_slice ? nullptr : ma.leaf_ts;
                if (ClsAccess ca = resolve_cls_hier(value); ca.ok && ca.field_sig && !ca.is_slice && ca.field_sig->node)
                    return ref1(ca.field_sig->node, "Typespec");
                const auto elements = path_elems(value);
                size_t next = 0;
                Ref root = hierarchy_root(elements, next);
                Node* type = root.sig && root.sig->node ? ref1(root.sig->node, "Typespec") : nullptr;
                for (; type && next < elements.size(); ++next) {
                    Node* record = unwrap_ts(type);
                    type = nullptr;
                    if (!record || elements[next]->object_type() != OT::RefObj) break;
                    for (Node* member : lst(record, "Members"))
                        if (member->name() == elements[next]->name()) type = ref1(member, "Typespec");
                }
                return type;
            }
            case OT::PartSelect:
            case OT::Operation: // Variable index into a constant array of records
            case OT::Constant: // A record parameter, folded to its bits
                return ref1(value, "Typespec");
            default:
                return nullptr;
        }
    }

    // Numeric conversions still see the bits. Only %p uses the text.
    std::string flat_record_format(Node* value) {
        Node* type = pattern_type(value);
        if (!type) return {};
        const SW sw = self(value);
        const std::string text = flat_record_text(type, "_value", sw.w);
        if (text.empty()) return {};
        const std::string w = std::to_string(sw.w), sign = sw.s ? "true" : "false";
        return "[&]{ const auto _value = " + gen(value, sw.w, sw.s) + "; auto _arg = vsim_rt::FmtArg::" +
               (sw.w > 64 ? "wide_own(_value.w, " : "u64(static_cast<uint64_t>(_value), ") + w + ", " + sign + "); _arg.r = " + text +
               "; return _arg; }()";
    }
