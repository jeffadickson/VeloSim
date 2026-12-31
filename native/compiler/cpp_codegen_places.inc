    // General selections. The statement generators know many exact shapes of operand and refuse
    // the rest. When one of them refuses a statement, its operands are named again here: each
    // selection through objects, structures and arrays becomes a reference to one synthetic
    // variable whose C++ text is the selected storage. The generators then only see variables.
    struct Place {
        Sig* sig = nullptr; // Describes a scalar, handle, string or structure.
        Arr* arr = nullptr; // Describes an array.
        std::string expr;
        std::string grown; // If a store can append to a queue on the way here: that queue and the indexes, as arguments
        // Keep the original collection and selectors for ordinary ref calls.
        // The synthetic scalar alone would hide that the row can move.
        std::string ref_root, ref_indices;
        bool ok() const { return sig || arr; }
    };

    std::unordered_map<const Sig*, std::pair<std::string, std::string>> element_places_, map_places_;
    std::vector<std::unique_ptr<Sig>> place_sigs_;
    std::vector<std::unique_ptr<Arr>> place_arrs_;

    Sig* place_sig(Sig value) {
        place_sigs_.push_back(std::make_unique<Sig>(std::move(value)));
        place_sigs_.back()->place = true;
        return place_sigs_.back().get();
    }

    // A variable of the given type. It has no storage of its own.
    Sig* typed_place(Node* ts, uint32_t w, bool sgn) {
        ts = unwrap_ts(ts);
        OT kind = OT::LogicVar;
        if (ts) switch (ts->object_type()) {
            case OT::StringTypespec: kind = OT::StringVar; break;
            case OT::ClassTypespec: kind = OT::ClassVar; break;
            case OT::StructTypespec: kind = OT::StructVar; break;
            case OT::UnionTypespec: kind = OT::UnionVar; break;
            case OT::EnumTypespec: kind = OT::EnumVar; break;
            default: break;
        }
        Node* var = synth_db_.create(kind);
        var->set_int("VpiSize", w);
        var->set_bool("VpiSigned", sgn);
        if (ts) var->set_ref("Typespec", ts);
        Sig s;
        s.id = next_id_++;
        s.node = var;
        s.w = w;
        s.sgn = sgn;
        s.local = true;
        if (ts && ts->object_type() == OT::EnumTypespec)
            for (Node* member : lst(ts, "Enum_consts"))
                if (ConstVal value = parse_const(member); value.ok) s.enum_vals.emplace_back(value.v(), member->name());
        if (extract_range(var, s.left_range, s.right_range, &s.packed_ranges)) {
            s.has_range = true;
            if (s.packed_ranges.size() > 1) {
                s.left_range = static_cast<int32_t>(w) - 1;
                s.right_range = 0;
            }
        } else if (w > 1) {
            s.left_range = static_cast<int32_t>(w) - 1;
            s.has_range = true;
        }
        return place_sig(std::move(s));
    }

    // The type of one element of an array.
    Place element_type(const Arr* a) {
        if (a->row) return {nullptr, a->row, {}, {}};
        if (!a->axes.empty() || a->string_record || a->string_rank) return {};
        Sig* s = typed_place(a->elem_mixed_rec ? a->elem_mixed_rec : a->ets, a->ew, a->esgn);
        s->cls = a->elem_cls;
        s->mixed_record = a->elem_mixed_rec;
        s->is_shortreal = a->elem_is_shortreal;
        s->vif_def = a->elem_vif_def;
        s->vif_modport = a->elem_vif_modport;
        s->vif_is_modport = a->elem_vif_is_modport;
        s->vkind = a->elem_cls ? 3 : a->elem_is_str ? 2 : a->elem_is_real ? 1 : a->elem_is_event ? 5 :
                   !a->elem_vif_def.empty() ? 6 : 0;
        return {s, nullptr, {}, {}};
    }

    bool any_nested_ = false;     // The design has an array whose elements are arrays.
    bool crosses_nested_ = false; // The last place went through one.
    bool nested_only_ = false;    // Name only such places.

    Place element_place(const Place& base, Node* index, Node* select, ElementUse use) {
        const Arr* a = base.arr;
        // The row bound is not known here, so a write could exceed it.
        if (!a || !index || a->bounded_queue) return {};
        crosses_nested_ |= a->row != nullptr;
        Place out = element_type(a);
        if (!out.ok()) return {};
        const std::string key = array_key(base.arr, index);
        if (a->akind == 3) {
            if (use == ElementUse::assign && out.sig) map_places_.emplace(out.sig, std::pair{base.expr, key});
            out.expr = use == ElementUse::read ? "vsim_map_ref(" + base.expr + ", " + key + ")" : base.expr + "[" + subscript(key) + "]";
        } else {
            std::string offset = a->akind ? key : "(" + arr_index_i64(base.arr, index, select) + ") - (" + std::to_string(a->lo) + "LL)";
            if (use == ElementUse::assign && (a->akind || a->row || !base.ref_root.empty())) {
                out.ref_root = base.ref_root.empty() ? base.expr : base.ref_root;
                out.ref_indices = base.ref_indices + (base.ref_indices.empty() ? "" : ", ") + "static_cast<size_t>(" + offset + ")";
            }
            const bool append = a->akind == 2 && use == ElementUse::assign;
            if (append || !base.grown.empty()) out.grown = (base.grown.empty() ? base.expr : base.grown) + ", " + offset;
            out.expr = base.grown.empty() ? record_element_ref(base.expr, offset, append) : "vsim_rt::grown_element(" + out.grown + ")";
        }
        return out;
    }

    // An array that is a member of a structure. Structures keep fixed dimensions in
    // declaration order, which is only the order of an array variable when it ascends.
    Arr* member_array(const MixedRecMember& member, size_t dimension) {
        const size_t fixed = member.arr_dims.size();
        const size_t resizable = member.row_kinds.empty() ? (member.seq_akind ? 1 : 0) : member.row_kinds.size();
        if (dimension >= fixed + resizable) return nullptr;
        auto a = member.map ? std::make_unique<Arr>(*member.map) : std::make_unique<Arr>();
        a->id = next_id_++;
        a->function_local = true;
        if (dimension < fixed) {
            const auto [left, right] = member.arr_dims[dimension];
            if (left > right) return nullptr;
            a->left = a->lo = left;
            a->right = right;
            a->depth = right - left + 1;
            a->fixed_bounds.emplace_back(left, right);
        } else {
            a->akind = member.row_kinds.empty() ? member.seq_akind : member.row_kinds[dimension - fixed];
        }
        if (dimension + 1 < fixed + resizable) {
            a->row = member_array(member, dimension + 1);
            if (!a->row) return nullptr;
        } else {
            a->ew = member.w;
            a->esgn = member.sgn;
            a->ets = unwrap_ts(member.elem_ts);
            a->elem_cls = member.cls;
            a->elem_is_str = member.is_str;
            a->elem_is_real = member.is_real;
            a->elem_is_shortreal = member.is_shortreal;
            a->elem_mixed_rec = member.nested_rec;
        }
        place_arrs_.push_back(std::move(a));
        return place_arrs_.back().get();
    }

    // One named member of an object or of an unpacked structure.
    Place member_place(const Place& base, const std::string& name, Node* where, bool super) {
        if (!base.sig) return {};
        if (base.sig->vkind == 3 && base.sig->cls) {
            Cls* c = base.sig->cls;
            Sig* field = c->find_field(name);
            Arr* array = field ? nullptr : c->find_arr_field(name);
            if (!field && !array) return {};
            if (field ? field->static_prop : array->static_prop)
                return {field, array, field ? rd_raw(field) : acc_arr(array)};
            const std::string object = super ? c->cpp + "::" : checked_instance(where, base.expr) + "->";
            return {field, array, object + (field ? field->cpp : array->cpp)};
        }
        if (!base.sig->mixed_record) return {};
        for (const auto& member : mixed_rec_defs_.at(base.sig->mixed_record).members) {
            if (member.sv_name != name) continue;
            const std::string expr = "(" + base.expr + ")." + member.cpp_field;
            if (!member.arr_dims.empty() || member.seq_akind || !member.row_kinds.empty()) {
                Arr* array = member_array(member, 0);
                return array ? Place{nullptr, array, expr} : Place{};
            }
            if (member.is_unsupported_arr) return {};
            Sig* s = typed_place(member.nested_rec ? member.nested_rec : member.ts, member.w, member.sgn);
            s->cls = member.cls;
            s->mixed_record = member.nested_rec;
            s->is_shortreal = member.is_shortreal;
            s->vkind = member.is_str ? 2 : member.cls ? 3 : member.is_real ? 1 : 0;
            return {s, nullptr, expr};
        }
        return {};
    }

    Place named_place(const Ref& ref) {
        if (ref.sig && !ref.sig->is_scalar_ref && !ref.sig->string_record) {
            if (ref.sig->parr) return {nullptr, ref.sig->parr, rd_raw(ref.sig)};
            return {ref.sig, nullptr, rd_raw(ref.sig)};
        }
        if (ref.arr) {
            if (cur_rw_) cur_rw_->reads.insert(ref.arr->id);
            return {nullptr, ref.arr, acc_arr(ref.arr)};
        }
        return {};
    }

    // The variable that a path reaches through a virtual interface. `at` becomes the number of elements up to it.
    Place interface_place(Node* n, const std::vector<Node*>& elems, ElementUse use, size_t& at) {
        const VifRoot root = resolve_vif_root(elems);
        if (!root.ok || root.next_idx >= elems.size()) return {};
        for (size_t end = root.next_idx + 1; end <= elems.size(); ++end) {
            Node* path = n;
            if (end < elems.size()) {
                path = synth_db_.create(OT::HierPath);
                path->parent = n->parent;
                path->file = n->file;
                path->line_no = n->line_no;
                path->column_no = n->column_no;
                for (size_t i = 0; i < end; ++i) path->add_list_ref("Path_elems", elems[i]);
            }
            const VifAccess member = resolve_vif_member(path, use != ElementUse::read);
            if (!member.ok || member.is_slice || member.param_node || member.vkind == 5 || (member.all_sigs.empty() && !member.proto_arr)) continue;
            at = end;
            std::vector<Node*> selects;
            Node* name = elems[end - 1];
            for (; name && name->object_type() == OT::BitSelect && ref1(name, "Actual_group"); name = ref1(name, "Actual_group")) selects.push_back(name);
            // A clocking block drives its outputs later.
            if (use != ElementUse::read && (!name || name->name() != member.member || !vif_member_writable(member, n))) return {};
            if (cur_rw_) {
                for (const Sig* s : member.all_sigs) cur_rw_->reads.insert(s->id);
                for (const Arr* a : member.all_arrs) cur_rw_->reads.insert(a->id);
                if (use != ElementUse::read) {
                    for (const Sig* s : member.all_sigs) cur_rw_->writes.insert(s->id);
                    for (const Arr* a : member.all_arrs) cur_rw_->writes.insert(a->id);
                }
            }
            Place place = member.proto_arr ? Place{nullptr, member.proto_arr, vif_arr_expr(member, n)}
                                           : Place{member.all_sigs[0], nullptr, vif_ptr_expr(member, false, n)};
            for (auto select = selects.rbegin(); place.ok() && select != selects.rend(); ++select)
                place = element_place(place, ref1(*select, "VpiIndex"), *select, use);
            return place;
        }
        return {};
    }

    // Resolves a selection. For a path, `consumed` is the number of leading elements that were
    // resolved: the rest are packed fields or methods, which work on any variable.
    Place find_place(Node* n, ElementUse use, size_t* consumed = nullptr) {
        if (!n) return {};
        switch (n->object_type()) {
            case OT::RefObj:
                if (n->name() == "this" || n->name() == "super") {
                    if (!cur_cls_) return {};
                    Sig* s = typed_place(nullptr, 64, false);
                    s->vkind = 3;
                    s->cls = n->name() == "this" ? cur_cls_ : cur_cls_->base;
                    return s->cls ? Place{s, nullptr, gen_cls_expr(n)} : Place{};
                }
                return named_place(resolve_ref(n));
            case OT::FuncCall:
            case OT::MethodFuncCall: {
                Cls* type = infer_cls(n);
                Fn* fn = type ? nullptr : resolve_any_fn_call(n);
                Node* record = fn && fn->ret ? fn->ret->mixed_record : nullptr;
                if (!type && !record) return {};
                Sig* s = typed_place(record, 64, false);
                s->cls = type;
                s->vkind = type ? 3 : 0;
                s->mixed_record = record;
                return {s, nullptr, type ? gen_cls_expr(n) : "(" + gen_self(n, self(n)) + ")"};
            }
            case OT::BitSelect: {
                Node* base = ref1(n, "Actual_group");
                const bool selection = base && (base->object_type() == OT::HierPath || base->object_type() == OT::BitSelect ||
                                                base->object_type() == OT::RefObj);
                Place from = selection ? find_place(base, use) : named_place(base_of(n));
                return element_place(from, ref1(n, "VpiIndex"), n, use);
            }
            case OT::HierPath: {
                const auto elems = path_elems(n);
                if (elems.empty() || !elems[0]) return {};
                size_t at = 1;
                const OT head = elems[0]->object_type();
                Place place = interface_place(n, elems, use, at);
                if (at > 1 && !place.ok()) return {};
                if (!place.ok()) place = head == OT::RefObj && elems[0]->name() != "this" && elems[0]->name() != "super"
                    ? named_place(hierarchy_root(elems, at, true)) : find_place(elems[0], use);
                bool super = elems[0]->name() == "super";
                for (; place.ok() && at < elems.size(); ++at, super = false) {
                    std::vector<Node*> selects;
                    Node* name = elems[at];
                    while (name && name->object_type() == OT::BitSelect && ref1(name, "Actual_group")) {
                        selects.push_back(name);
                        name = ref1(name, "Actual_group");
                    }
                    Place next = member_place(place, name ? name->name() : "", n, super);
                    for (auto select = selects.rbegin(); next.ok() && select != selects.rend(); ++select)
                        next = element_place(next, ref1(*select, "VpiIndex"), *select, use);
                    if (!next.ok()) break;
                    place = next;
                }
                if (consumed) *consumed = at;
                else if (at != elems.size()) return {};
                return place;
            }
            default:
                return {};
        }
    }

    // A place whose text contains a refused expression, such as an index of the wrong type, is no place.
    // The generator then reports the refusal for the original selection.
    Place accepted_place(Node* n, ElementUse use, size_t* consumed = nullptr) {
        const size_t errors = res_.errors.size(), repeats = repeated_errors_;
        Place place = find_place(n, use, consumed);
        return res_.errors.size() == errors && repeats == repeated_errors_ ? place : Place{};
    }

    // What a path selects inside a structure stored as plain bits: a type, or an array of it.
    struct WordPart {
        Node* type = nullptr;
        std::vector<std::pair<int64_t, int64_t>> bounds;
    };

    // `type` is the structure, `rest` are the remaining elements of the path, and `selects` is the
    // number of indices that follow it.
    WordPart word_part(Node* type, std::span<Node* const> rest, size_t selects = 0) {
        WordPart part;
        const auto enter = [&](Node* t) { // Collects the dimensions of an array, and leaves the element type.
            part.bounds.clear();
            part.type = nullptr;
            t = unwrap_ts(t);
            while (t && t->object_type() == OT::ArrayTypespec) {
                if (const int64_t kind = t->get_field_int("VpiArrayType"); kind && kind != V::VpiStaticArray) return;
                const auto ranges = lst(t, "Ranges");
                if (ranges.empty()) return;
                for (Node* range : ranges) {
                    const ConstVal l = parse_const(ref1(range, "Left_expr")), r = parse_const(ref1(range, "Right_expr"));
                    if (!l.ok || !r.ok || l.fill || r.fill) return;
                    part.bounds.emplace_back(const_s64(l), const_s64(r));
                }
                t = unwrap_ts(ref1(t, "Elem_typespec"));
            }
            part.type = t;
        };
        const auto select = [&](size_t count) {
            if (count > part.bounds.size()) part.type = nullptr; // Bits of an element.
            else part.bounds.erase(part.bounds.begin(), part.bounds.begin() + static_cast<std::ptrdiff_t>(count));
        };
        enter(type);
        for (Node* element : rest) {
            if (!part.type || part.type->object_type() != OT::StructTypespec || !part.bounds.empty()) return {};
            size_t count = 0;
            for (; element && element->object_type() == OT::BitSelect; ++count) {
                Node* base = ref1(element, "Actual_group");
                if (!base || base->name() != element->name()) { ++count; break; }
                element = base;
            }
            if (!element) return {};
            Node* found = nullptr;
            for (Node* member : lst(part.type, "Members"))
                if (member->name() == element->name()) found = ref1(member, "Typespec");
            enter(found);
            select(count);
        }
        select(selects);
        return part.type ? part : WordPart{};
    }

    // The same for a whole selection. An index into an array of such a structure is a selection of
    // bits, and so is a member after it, which then has a type.
    WordPart word_part(Node* n) {
        size_t selects = 0, used = 0;
        Node* path = n;
        for (; path; path = ref1(path, "Actual_group"), ++selects) {
            const OT kind = path->object_type();
            if (kind != OT::BitSelect && kind != OT::PartSelect && kind != OT::IndexedPartSelect) break;
            if (kind != OT::BitSelect && ref1(path, "Typespec")) break;
        }
        if (!path) return {};
        WordPart part;
        if (path->object_type() == OT::HierPath) {
            const auto elems = path_elems(path);
            const Place place = accepted_place(path, ElementUse::read, &used);
            if (!place.sig || place.sig->mixed_record || place.sig->vkind || !place.sig->node) return {};
            part = word_part(ref1(place.sig->node, "Typespec"), std::span<Node* const>(elems).subspan(used), selects);
        } else if (Node* type = ref1(path, "Typespec"); type && path->object_type() != OT::RefObj) {
            part = word_part(type, {}, selects);
        }
        // A range of elements has another width than one element.
        int64_t width = part.type ? ts_width(part.type) : 0;
        for (const auto& [l, r] : part.bounds) width *= std::llabs(l - r) + 1;
        return width > 0 && width == self(n).w ? part : WordPart{};
    }

    // The array that such a part is, as a variable without storage.
    Arr* word_array(WordPart part) {
        auto& [type, bounds] = part;
        if (!type || bounds.empty()) return nullptr;
        const int64_t width = ts_width(type);
        if (width < 1 || width > kMaxWidth) return nullptr;
        auto a = std::make_unique<Arr>();
        a->id = next_id_++;
        a->function_local = true;
        a->ew = static_cast<uint32_t>(width);
        a->esgn = signed_type(type);
        a->ets = type;
        a->depth = 1;
        for (const auto& [l, r] : bounds) {
            a->depth *= std::llabs(l - r) + 1;
            if (a->depth * width > kMaxWidth) return nullptr;
            if (bounds.size() > 1) a->fixed_axes.emplace_back(std::min(l, r), static_cast<uint64_t>(std::llabs(l - r) + 1));
        }
        a->left = bounds.size() > 1 ? 0 : bounds[0].first;
        a->right = bounds.size() > 1 ? a->depth - 1 : bounds[0].second;
        a->lo = std::min(a->left, a->right);
        a->fixed_bounds = std::move(bounds);
        place_arrs_.push_back(std::move(a));
        return place_arrs_.back().get();
    }

    bool naming_bits_ = false; // The left side of an assignment or the base of a selection. Their generators use the bits themselves.
    bool naming_comb_ = false; // The statement belongs to combinational logic.

    // An array inside a structure stored as plain bits, as an array of its own. An output is
    // written back when the call ends. Returns null, without a message, when that is not possible.
    Node* unpacked_word_array(Node* path, Arr* a, ElementUse use, Node* from) {
        const size_t errors = res_.errors.size(), repeats = repeated_errors_;
        const uint32_t total = static_cast<uint32_t>(a->depth * a->ew);
        const std::string type = local_storage(a);
        std::string axes;
        for (const auto& [l, r] : a->fixed_bounds)
            axes += (axes.empty() ? "{" : ", {") + std::to_string(std::llabs(l - r) + 1) + (l > r ? ", true}" : ", false}");
        if (self(path).w != total) return nullptr;
        std::string text = "vsim_rt::array_from_bits<" + type + ">(" + gen(path, total, false) + ", " + std::to_string(a->ew) + "u, {" + axes + "})";
        if (use == ElementUse::assign) {
            const LV lv = parse_lv(path);
            if (lv.w != total) return nullptr;
            std::string store;
            emit_store(lv, fixed_array_bits(a, "_v"), false, naming_comb_, store, 0);
            text = "vsim_rt::word_array_arg(" + text + ", [&](const " + type + "& _v) {\n" + store + "}).ref()";
        }
        if (res_.errors.size() != errors || repeats != repeated_errors_) return nullptr;
        return place_ref({nullptr, a, text}, from);
    }

    // A structure stored as plain bits, as the value of one that is stored field by field. Empty
    // for anything else.
    std::string record_from_word(Node* n, Node* record) {
        if (opts_.four_state || !n || n->object_type() == OT::Operation) return {};
        record = unwrap_ts(record);
        Node* type = nullptr;
        if (n->object_type() == OT::RefObj) {
            if (const Ref r = resolve_ref(n); r.sig && !r.sig->mixed_record && !r.sig->vkind && r.sig->node) type = ref1(r.sig->node, "Typespec");
        } else if (const Ref b = n->object_type() == OT::BitSelect && !named_member(n) ? base_of(n) : Ref{}; b.arr) {
            if (b.arr->axes.empty() && !b.arr->row && !b.arr->elem_mixed_rec) type = b.arr->ets;
        } else if (const WordPart part = word_part(n); part.bounds.empty()) {
            type = part.type;
        }
        type = unwrap_ts(type);
        if (!type || type->object_type() != OT::StructTypespec || type->get_field_bool("VpiPacked")) return {};
        const SW sw = self(n);
        if (sw.w != static_cast<uint32_t>(ts_width(type)) || record_bits(record) != sw.w) return {};
        return record_value(record, gen(n, sw.w, sw.s));
    }

    // The width of a structure that is stored field by field although all of its members are plain
    // bits, because the structure around it needs that. Zero for any other.
    uint32_t record_bits(Node* record, int depth = 0) const {
        const auto found = mixed_rec_defs_.find(unwrap_ts(record));
        if (too_deep(depth) || found == mixed_rec_defs_.end()) return 0;
        int64_t total = 0;
        for (const auto& member : found->second.members) {
            if (member.is_unsupported_arr || member.cls || member.is_str || member.is_real || member.seq_akind) return 0;
            int64_t width = member.nested_rec ? record_bits(member.nested_rec, depth + 1) : member.w;
            if (!width) return 0;
            for (const auto& [l, r] : member.arr_dims) width *= std::llabs(l - r) + 1;
            total += width;
            if (total > kMaxWidth) return 0;
        }
        return static_cast<uint32_t>(total);
    }

    // The value of such a structure, made from its bits.
    std::string record_value(Node* record, const std::string& bits) {
        record = unwrap_ts(record);
        const uint32_t width = record_bits(record);
        std::string body;
        record_members("_record", record, width > 64 ? "_word.w" : "&_word", true, body, "  ");
        return "[&]{ const " + ty(width) + " _word = " + bits + "; uint32_t _at = " + std::to_string(width) + "; " +
               mixed_rec_defs_.at(record).cpp_name + " _record{};\n" + body + "  return _record; }()";
    }

    // The bits of such a structure, from the place where it is stored.
    std::string record_word(Node* record, const std::string& place) {
        record = unwrap_ts(record);
        const uint32_t width = record_bits(record);
        if (width > 64) any_wide_ = true;
        std::string body;
        record_members("_record", record, width > 64 ? "_word.w" : "&_word", false, body, "  ");
        return "[&]{ const auto& _record = " + place + "; " + ty(width) + " _word{}; uint32_t _at = " + std::to_string(width) + ";\n" +
               body + "  return _word; }()";
    }

    // Copies the members of a structure from or to a word. `_at` is the position just above the
    // bits that are left.
    void record_members(const std::string& target, Node* record, const std::string& words, bool from_word, std::string& o, const std::string& I) {
        for (const auto& member : mixed_rec_defs_.at(unwrap_ts(record)).members) {
            std::string place = target + "." + member.cpp_field, pad = I;
            for (const auto& [l, r] : member.arr_dims) {
                const std::string i = tmp();
                o += pad + "for (size_t " + i + " = 0; " + i + " < " + std::to_string(std::llabs(l - r) + 1) + "; ++" + i + ") {\n";
                place += "[" + i + "]";
                pad += "  ";
            }
            if (member.nested_rec) record_members(place, member.nested_rec, words, from_word, o, pad);
            else
                o += pad + "_at -= " + std::to_string(member.w) + "; vsim_rt::" + (from_word ? "read" : "write") + "_bits(" + place + ", " +
                     words + ", _at, " + std::to_string(member.w) + "u);\n";
            for (size_t i = member.arr_dims.size(); i-- > 0;) o += I + std::string(2 * i, ' ') + "}\n";
        }
    }

    // Whether the base of a selection is a member of something.
    static bool named_member(Node* n) {
        while (n && n->object_type() == OT::BitSelect) n = ref1(n, "Actual_group");
        return n && n->object_type() == OT::HierPath;
    }

    // A reference to a new variable that stands for the place.
    Node* place_ref(const Place& place, Node* from) {
        Node* ref = synth_db_.create(OT::RefObj);
        Node* var = nullptr;
        if (place.sig) {
            Sig copy = *place.sig;
            copy.cpp = place.expr;
            copy.local = true;
            copy.nba = copy.static_prop = copy.is_scalar_ref = false;
            copy.init = nullptr;
            Node* type = copy.node;
            var = synth_db_.create(type ? type->object_type() : OT::LogicVar);
            if (type && type->object_type() != OT::NamedEvent) {
                var->set_int("VpiSize", copy.w);
                if (Node* ts = ref1(type, "Typespec")) var->set_ref("Typespec", ts);
            }
            Sig* sig = sig_by_node_[var] = place_sig(std::move(copy));
            if (const auto it = map_places_.find(place.sig); it != map_places_.end()) map_places_.emplace(sig, it->second);
            if (!place.ref_root.empty()) element_places_.emplace(sig, std::pair{place.ref_root, place.ref_indices});
        } else {
            place_arrs_.push_back(std::make_unique<Arr>(*place.arr));
            Arr* copy = place_arrs_.back().get();
            copy->cpp = place.expr;
            copy->function_local = true;
            copy->static_prop = copy->nba = false;
            copy->init = nullptr;
            var = synth_db_.create(OT::ArrayVar);
            arr_by_node_[var] = copy;
        }
        const std::string name = "$place" + std::to_string(next_name_++);
        for (Node* node : {ref, var}) {
            node->set_string("VpiName", name);
            node->parent = from->parent;
            node->file = from->file;
            node->line_no = from->line_no;
            node->column_no = from->column_no;
        }
        ref->set_ref("Actual_group", var);
        return ref;
    }

    // The design outlives this generator, and another attempt may read it again. Its nodes must not keep
    // references to the synthetic ones.
    std::vector<std::function<void()>> replaced_;
    void restore_design(size_t keep = 0) {
        while (replaced_.size() > keep) {
            replaced_.back()();
            replaced_.pop_back();
        }
    }
    // The new variables have the names that the model's variables had then. Code that is generated again
    // starts from the design itself, so that it finds their present names and notes what it reads.
    void forget_places() {
        if (replaced_.empty()) return;
        restore_design();
        self_memo_.clear();
    }
    void replace_ref(Node* owner, const char* field, Node* value) {
        replaced_.push_back([owner, field, old = ref1(owner, field)] { owner->set_ref(field, old); });
        owner->set_ref(field, value);
    }

    // The formal directions of a call, when its target is known.
    const std::vector<int>* call_directions(Node* call) {
        Fn* fn = resolve_any_fn_call(call);
        if (!fn && call->object_type() == OT::TaskCall) fn = resolve_fn(call);
        if (!fn)
            if (Cls* type = infer_cls(ref1(call, "Prefix"))) fn = call->name() == "new" ? type->ctor : type->find_method(call->name());
        return fn ? &fn->param_dirs : nullptr;
    }

    // Replaces the selections below n, and n itself. Returns the node to use in its place.
    Node* name_places(Node* n, ElementUse use, int depth, bool& changed) {
        if (!n || depth > 200) return n;
        const auto child = [&](const char* field, ElementUse how) {
            Node* old = ref1(n, field);
            if (Node* now = name_places(old, how, depth + 1, changed); now != old) replace_ref(n, field, now);
        };
        const auto children = [&](const char* field, auto how) {
            for (size_t i = 0; i < lst(n, field).size(); ++i) {
                Node* old = lst(n, field)[i];
                if (Node* now = name_places(old, how(i), depth + 1, changed); now != old) {
                    replaced_.push_back([n, name = std::string(field), i, old] { n->replace_list_ref(name, i, old); });
                    n->replace_list_ref(field, i, now);
                }
            }
        };
        const auto read = [](size_t) { return ElementUse::read; };
        // The indices come first, because the text of a place contains them.
        const std::function<void(Node*)> indices = [&](Node* select) {
            for (; select; select = ref1(select, "Actual_group")) {
                if (select->object_type() == OT::HierPath) {
                    for (Node* element : lst(select, "Path_elems")) indices(element);
                    return;
                }
                if (select->object_type() == OT::FuncCall || select->object_type() == OT::MethodFuncCall) {
                    name_places(select, ElementUse::read, depth + 1, changed);
                    return;
                }
                if (select->object_type() != OT::BitSelect) return;
                Node* old = ref1(select, "VpiIndex");
                if (Node* now = name_places(old, ElementUse::read, depth + 1, changed); now != old) replace_ref(select, "VpiIndex", now);
            }
        };
        switch (n->object_type()) {
            case OT::RefObj: {
                // A formal array is described by its parameter.
                Ref ref = n->name() == "this" || n->name() == "super" ? Ref{} : resolve_ref(n);
                if (!ref.sig || !ref.sig->parr || nested_only_) return n;
                changed = true;
                return place_ref(named_place(ref), n);
            }
            case OT::HierPath: {
                const auto elems = path_elems(n);
                if (elems.empty() || elems.back()->name() == "rand_mode" || elems.back()->name() == "constraint_mode") return n;
                indices(n);
                size_t used = 0;
                crosses_nested_ = false;
                Place place = accepted_place(n, use, &used);
                Arr* bits = place.sig && !place.sig->mixed_record && !place.sig->vkind && place.sig->node && !naming_bits_ && !nested_only_
                    ? word_array(word_part(ref1(place.sig->node, "Typespec"), std::span<Node* const>(elems).subspan(used))) : nullptr;
                if (bits)
                    if (Node* array = unpacked_word_array(n, bits, use, n)) {
                        changed = true;
                        return array;
                    }
                if (!place.ok() || (nested_only_ && !crosses_nested_) || (used <= 1 && elems[0]->object_type() == OT::RefObj)) return n;
                changed = true;
                Node* ref = place_ref(place, n);
                if (used == elems.size()) return ref;
                Node* path = synth_db_.create(OT::HierPath);
                path->set_string("VpiName", n->name());
                path->parent = n->parent;
                path->file = n->file;
                path->line_no = n->line_no;
                path->column_no = n->column_no;
                if (Node* ts = ref1(n, "Typespec")) path->set_ref("Typespec", ts);
                path->add_list_ref("Path_elems", ref);
                for (size_t i = used; i < elems.size(); ++i) path->add_list_ref("Path_elems", elems[i]);
                if (bits)
                    if (Node* array = unpacked_word_array(path, bits, use, n)) return array;
                return path;
            }
            case OT::BitSelect: {
                indices(n);
                // A row of an array with several fixed dimensions isn't one element of it.
                if (resolve_fixed_subarray(n)) return n;
                crosses_nested_ = false;
                if (Place place = accepted_place(n, use); place.ok() && (!nested_only_ || crosses_nested_)) {
                    changed = true;
                    return place_ref(place, n);
                }
                if (!naming_bits_ && !nested_only_)
                    if (Arr* bits = word_array(word_part(n)))
                        if (Node* array = unpacked_word_array(n, bits, use, n)) {
                            changed = true;
                            return array;
                        }
                // What remains selects bits.
                const bool outer = std::exchange(naming_bits_, true);
                child("Actual_group", use);
                naming_bits_ = outer;
                return n;
            }
            case OT::PartSelect:
            case OT::IndexedPartSelect:
                if (!naming_bits_ && !nested_only_)
                    if (Arr* bits = word_array(word_part(n)))
                        if (Node* array = unpacked_word_array(n, bits, use, n)) {
                            changed = true;
                            return array;
                        }
                for (const char* field : {"Left_range", "Right_range", "Base_expr", "Width_expr"}) child(field, ElementUse::read);
                if (Node* base = ref1(n, "Actual_group"); base && base->object_type() != OT::RefObj) {
                    const bool outer = std::exchange(naming_bits_, true);
                    child("Actual_group", use);
                    naming_bits_ = outer;
                }
                return n;
            case OT::Operation: {
                const int64_t op = n->get_field_int("VpiOpType");
                const bool writes = op == V::VpiAssignmentOp || op == V::VpiPostIncOp || op == V::VpiPostDecOp ||
                                    op == V::VpiPreIncOp || op == V::VpiPreDecOp;
                children("Operands", [&](size_t i) { return writes && i == 0 ? ElementUse::assign : use; });
                return n;
            }
            case OT::TaggedPattern:
                child("Pattern", ElementUse::read);
                return n;
            case OT::FuncCall:
            case OT::MethodFuncCall:
            case OT::TaskCall:
            case OT::MethodTaskCall:
            case OT::SysFuncCall:
            case OT::SysTaskCall: {
                const std::string method = n->name();
                if (method == "rand_mode" || method == "constraint_mode" || method == "randomize") return n;
                static const std::set<std::string, std::less<>> modifies{"push_back", "push_front", "pop_back", "pop_front", "insert",
                    "delete", "sort", "rsort", "reverse", "shuffle", "putc", "itoa", "hextoa", "octtoa", "bintoa", "realtoa"};
                child("Prefix", modifies.contains(method) ? ElementUse::receiver : ElementUse::read);
                const auto* directions = call_directions(n);
                children("Tf_call_args", [&](size_t i) {
                    const bool output = directions ? i < directions->size() && (*directions)[i] != 1
                        : method == "first" || method == "last" || method == "next" || method == "prev" ||
                          (i == 0 && (method == "$cast" || method == "$sformat" || method == "$swrite")) ||
                          (method == "$value$plusargs" && i == 1);
                    return output ? ElementUse::assign : ElementUse::read;
                });
                if (has_projection(n) && bind_projection(n)) child("With", ElementUse::read);
                return n;
            }
            case OT::ContAssign:
                child("Rhs", ElementUse::read);
                return n;
            case OT::Assignment:
                // A nonblocking store happens later, when the text of the place means something else.
                if (n->get_field_bool("VpiBlocking")) {
                    naming_bits_ = true;
                    child("Lhs", ElementUse::assign);
                    naming_bits_ = false;
                }
                child("Rhs", ElementUse::read);
                return n;
            case OT::CaseItem:
                children("VpiExprs", read);
                return n;
            case OT::CaseStmt:
                child("VpiCondition", ElementUse::read);
                for (Node* item : lst(n, "Case_items")) name_places(item, ElementUse::read, depth + 1, changed);
                return n;
            case OT::Begin:
            case OT::NamedBegin:
            case OT::ForkStmt:
            case OT::NamedFork:
                for (Node* v : lst(n, "Variables")) {
                    Node* old = ref1(v, "Expr");
                    if (Node* now = name_places(old, ElementUse::read, depth + 1, changed); now != old) replace_ref(v, "Expr", now);
                }
                return n;
            case OT::ForStmt:
                for (const char* list : {"VpiForInitStmts", "VpiForIncStmts"})
                    for (Node* item : lst(n, list)) name_places(item, ElementUse::read, depth + 1, changed);
                for (const char* one : {"VpiForInitStmt", "VpiForIncStmt"}) name_places(ref1(n, one), ElementUse::read, depth + 1, changed);
                child("VpiCondition", ElementUse::read);
                return n;
            case OT::IfStmt:
            case OT::IfElse:
            case OT::WhileStmt:
            case OT::DoWhile:
            case OT::Repeat:
            case OT::WaitStmt:
            case OT::ReturnStmt:
            case OT::EventStmt:
                child("VpiCondition", ElementUse::read);
                return n;
            default:
                return n;
        }
    }

    // Names the elements of arrays of arrays in a start value.
    void name_initial(Sig* s) {
        if (!s->init || !any_nested_ || opts_.four_state) return;
        const size_t errors = res_.errors.size();
        bool changed = false;
        nested_only_ = true;
        if (Node* value = name_places(s->init, ElementUse::read, 0, changed); value != s->init)
            replaced_.push_back([s, old = std::exchange(s->init, value)] { s->init = old; });
        nested_only_ = false;
        while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
        if (changed) self_memo_.clear();
    }

    // Generates a statement, and generates it again with its places named if that was refused.
    template <class Emit> void with_places(Node* s, std::string& o, bool comb, Emit&& emit) {
        const size_t errors = res_.errors.size(), text = o.size(), repeats = repeated_errors_;
        const auto forget = [&] {
            while (res_.errors.size() > errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
        };
        // The exact shapes predate arrays of arrays, and could take such a selection for a bit.
        if (any_nested_ && !opts_.four_state) {
            bool named = false;
            nested_only_ = true;
            name_places(s, ElementUse::read, 0, named);
            nested_only_ = false;
            // Whatever could not be resolved here is reported by the generator itself.
            forget();
        }
        emit();
        if ((res_.errors.size() == errors && (!errors || repeats == repeated_errors_)) || opts_.four_state) return;
        // A refusal inside the attempt must not be reported if the second one succeeds.
        std::vector<std::string> first(res_.errors.begin() + static_cast<std::ptrdiff_t>(errors), res_.errors.end());
        forget();
        bool changed = false;
        naming_comb_ = comb;
        name_places(s, ElementUse::read, 0, changed);
        self_memo_.clear();
        if (changed) {
            forget();
            o.resize(text);
            emit();
            if (res_.errors.size() == errors) return;
        }
        // Neither attempt covers the statement. The first one names what the source says.
        forget();
        for (const auto& message : first) err(message);
    }

    // The iterator variables of a with clause that the front end lowered as an ordinary
    // expression. The value has the element's own type, whatever that is.
    bool bind_projection(Node* call) {
        if (!call || (call->object_type() != OT::MethodFuncCall && call->object_type() != OT::MethodTaskCall)) return false;
        Node* with = ref1(call, "With");
        if (!with || !has_projection(call)) return false;
        Arr* a = resolve_arr_expr(ref1(call, "Prefix"));
        if (!a) return false;
        const std::string id = std::to_string(projection_id(call));
        std::unordered_set<Node*> seen;
        const std::function<void(Node*)> visit = [&](Node* n) {
            if (!n || !seen.insert(n).second) return;
            if (Node* var = ref1(n, "Actual_group"); var && var->parent == call && !sig_by_node_.contains(var)) {
                Sig copy;
                if (var->name().ends_with(".index")) {
                    if (a->key_cls || a->assoc_str_key || (a->akind == 3 && a->key_width > 64)) {
                        copy.vkind = a->key_cls ? 3 : a->assoc_str_key ? 2 : 0;
                        copy.cls = a->key_cls;
                        copy.w = a->key_width ? a->key_width : 64;
                    } else {
                        copy.w = a->akind == 3 && a->key_width ? a->key_width : 32;
                        copy.sgn = a->akind != 3 || a->key_signed;
                    }
                    copy.id = next_id_++;
                    copy.node = var;
                    copy.cpp = "_wp" + id;
                } else {
                    const Place element = element_type(a);
                    if (!element.sig) return;
                    copy = *element.sig;
                    copy.cpp = "_wi" + id;
                }
                copy.local = true;
                sig_by_node_[var] = place_sig(std::move(copy));
            }
            for (const char* list : {"Operands", "Path_elems", "Tf_call_args"})
                for (Node* item : lst(n, list)) visit(item);
            for (const char* one : {"Actual_group", "VpiIndex", "Left_range", "Right_range", "Base_expr", "Width_expr", "Prefix", "With"}) {
                Node* next = ref1(n, one);
                if (next && (std::string_view(one) != "Actual_group" || next->object_type() == OT::HierPath ||
                             next->object_type() == OT::BitSelect || next->object_type() == OT::PartSelect ||
                             next->object_type() == OT::RefObj)) visit(next);
            }
        };
        visit(with);
        return true;
    }

    std::unordered_map<Node*, int> projections_;
    int projection_id(Node* call) {
        return projections_.try_emplace(call, static_cast<int>(projections_.size())).first->second;
    }

    // Whether the front end tagged this call as one with a general clause.
    std::optional<std::unordered_set<Node*>> projection_calls_;
    bool has_projection(Node* call) {
        if (!call || (call->object_type() != OT::MethodFuncCall && call->object_type() != OT::MethodTaskCall)) return false;
        if (!projection_calls_) {
            projection_calls_.emplace();
            for (Node* tag : db_.get_factory(OT::Attribute))
                if (tag->name() == "vfe.projection.1" && tag->parent) projection_calls_->insert(tag->parent->parent);
        }
        return projection_calls_->contains(call);
    }

    // A value that can be compared and ordered, with its C++ type.
    std::string ordered_value(Node* n) {
        if (infer_cls(n)) return gen_cls_expr(n);
        if (is_str_expr(n)) return "std::string(" + gen_str_expr(n) + ")";
        if (is_real_expr(n)) return "static_cast<double>(" + gen_real(n) + ")";
        const SW sw = self(n);
        if (sw.w > 64) {
            return ty(sw.w) + "(" + gen(n, sw.w, sw.s) + ")" + (sw.s ? ".ordered()" : "");
        }
        const std::string bits = "static_cast<uint64_t>(" + gen(n, sw.w, sw.s) + ")";
        return sw.s ? "vsim_sext(" + bits + ", " + std::to_string(sw.w) + ")" : bits;
    }

    // The queue that find, unique, min and max return, or the effect of an ordering method.
    std::string projection_value(Node* call, const Arr* target) {
        Node* prefix = ref1(call, "Prefix");
        Node* with = ref1(call, "With");
        if (!bind_projection(call)) {
            unsupported(call, "array method " + call->name() + " on an unresolved array");
            return "{}";
        }
        Arr* a = resolve_arr_expr(prefix);
        if (cur_rw_) cur_rw_->reads.insert(a->id);
        const std::string id = std::to_string(projection_id(call)), method = call->name();
        const std::string item = "_wi" + id, at = "_wp" + id;
        const bool back = stored_backwards(a);
        const std::string step = back ? "--" : "++";
        const std::string each = a->akind == 3 ? "for (auto& [" + at + ", " + item + "] : _array) { (void)" + at + "; (void)" + item + "; "
            : "int64_t " + at + " = " + first_index(a) + (back ? " + 1" : " - 1") + "; for (auto& " + item + " : " + from_left(a, "_array") + ") { " + step + at + "; ";
        static const std::map<std::string, std::string> folds{{"sum", "+"}, {"product", "*"}, {"and", "&"}, {"or", "|"}, {"xor", "^"}};
        if (const auto fold = folds.find(method); fold != folds.end()) {
            const SW sw = self(with);
            const bool real = is_real_expr(with);
            if (target || is_str_expr(with) || infer_cls(with) || (real && fold->second != "+" && fold->second != "*")) {
                unsupported(call, "array method " + method + " with this clause");
                return "{}";
            }
            const std::string type = real ? "double" : sw.w > 64 ? ty(sw.w) : "uint64_t";
            const std::string value = type + "(" + (real ? gen_real(with) : gen(with, sw.w, sw.s)) + ")";
            const std::string total = "[&]() -> " + type + " { auto&& _array = " + arr_expr_cpp(prefix) + "; " + type + " _total{}; bool _any = false; " +
                each + "const " + type + " _now = " + value + "; _total = _any ? " + type + "(_total " + fold->second + " _now) : _now; _any = true; } return " +
                (real || sw.w >= 64 ? "_total" : "_total & " + lit(maskv(sw.w))) + "; }()";
            return real ? "std::bit_cast<uint64_t>(" + total + ")" : total;
        }
        const std::string key = ordered_value(with);
        const std::string condition = [&] {
            const SW sw = self(with);
            return is_real_expr(with) ? "(" + gen_real(with) + ") != 0.0" : infer_cls(with) ? "static_cast<bool>(" + key + ")"
                                                                        : nz(gen(with, sw.w, sw.s), sw.w);
        }();
        if (method == "sort" || method == "rsort") {
            if (a->akind == 3) {
                unsupported(call, "ordering an associative array");
                return "0ULL";
            }
            if (cur_rw_) cur_rw_->writes.insert(a->id);
            const std::string turn = back ? "std::reverse(_array.begin(), _array.end()); " : "";
            return "[&]() -> uint64_t { auto& _array = " + arr_expr_cpp(prefix) + "; " + turn + "int64_t " + at + " = " + first_index(a) + (back ? " + 1" : " - 1") + "; auto _key = [&](auto& " + item + ") { " + step + at + "; return " + key +
                   "; }; vsim_order_by<" + (method == "sort" ? "false" : "true") + ">(_array, _key); " + turn + "return 0ULL; }()";
        }
        const bool index = method.ends_with("index");
        const std::string type = target ? local_storage(target) : "std::deque<" + (index ? std::string(a->akind == 3 ? map_key_type(a) : "uint32_t")
                                                                                        : arr_elem_cpp_type(a)) + ">";
        if (target && !index && arr_elem_cpp_type(target) != arr_elem_cpp_type(a)) unsupported(call, "element type of an array method result");
        const std::string selected = !index ? item : target && !target->assoc_str_key && !target->elem_is_str && !target->elem_cls
            ? "static_cast<" + arr_elem_cpp_type(target) + ">(" + at + ")" : at;
        std::string code = "[&]() -> " + type + " { auto _array = " + arr_expr_cpp(prefix) + "; " + type + " _found; ";
        if (method == "find" || method == "find_index")
            code += each + "if (" + condition + ") _found.push_back(" + selected + "); } ";
        else if (method == "find_first" || method == "find_first_index")
            code += each + "if (" + condition + ") { _found.push_back(" + selected + "); break; } } ";
        else if (method == "find_last" || method == "find_last_index")
            code += each + "if (" + condition + ") { _found.clear(); _found.push_back(" + selected + "); } } ";
        else if (method == "unique" || method == "unique_index")
            code += "auto _seen = vsim_key_set([&](auto& " + item + ") { return " + key + "; }, _array); " + each +
                    "if (_seen.insert(" + key + ").second) _found.push_back(" + selected + "); } ";
        else if (method == "min" || method == "max")
            code += "bool _any = false; auto _best = vsim_key_of([&](auto& " + item + ") { return " + key + "; }, _array); " + each +
                    "auto _now = " + key + "; if (!_any || " + (method == "min" ? "_now < _best" : "_best < _now") +
                    ") { _any = true; _best = _now; _found.clear(); _found.push_back(" + selected + "); } } ";
        else unsupported(call, "array method " + method + " with this clause");
        return code + "return _found; }()";
    }

    // One value of the element type of an array.
    std::string element_value(const Arr* a, Node* n) {
        if (a->row) return array_value(a->row, n);
        if (a->elem_cls) return gen_cls_expr(n, a->elem_cls);
        if (a->elem_is_str) return "std::string(" + gen_str_expr(n) + ")";
        if (a->elem_mixed_rec) return mixed_record_value(a->elem_mixed_rec, n);
        const std::string type = arr_elem_cpp_type(a);
        if (a->elem_is_real) return "static_cast<" + type + ">(" + real_store_expr(a->elem_is_shortreal, gen_real(n)) + ")";
        if (a->elem_is_event || !a->elem_vif_def.empty()) {
            unsupported(n, "event or interface element of a nested array");
            return type + "{}";
        }
        const SW sw = self(n);
        const uint32_t w = std::max(a->ew, sw.w);
        const std::string value = fit(gen(n, w, sw.s), w, false, a->ew);
        return a->ew > 64 ? value : "static_cast<" + type + ">(" + value + ")";
    }

    // Whether the storage of one array is a value of the other: the same C++ type, with every
    // fixed dimension in the same direction.
    bool same_storage(const Arr* a, const Arr* b) const {
        if (!a || !b || local_storage(a) != local_storage(b)) return false;
        for (; a && b; a = a->row, b = b->row)
            if (!a->akind && a->depth > 1 && (a->left > a->right) != (b->left > b->right)) return false;
        return !a && !b;
    }

    // Whether a call takes an array out of a queue of arrays.
    bool takes_row(Node* n) {
        if (!n || n->object_type() != OT::MethodFuncCall || (n->name() != "pop_front" && n->name() != "pop_back")) return false;
        const Arr* from = resolve_arr_expr(ref1(n, "Prefix"));
        return from && from->row;
    }

    // The value of an expression as a whole array of the given type.
    std::string array_value(const Arr* type, Node* n) {
        const std::string storage = local_storage(type);
        if (!n) return storage + "{}";
        if (has_projection(n)) return projection_value(n, type);
        if (Arr* from = resolve_arr_expr(n)) {
            if (cur_rw_) cur_rw_->reads.insert(from->id);
            const std::string value = arr_expr_cpp(n);
            if (same_storage(type, from) || (!from->axes.empty() && same_rows(from, 0, type))) return value;
            const bool lists = type->akind && type->akind != 3 && from->akind != 3 && (from->akind || from->left <= from->right);
            if (lists && !type->queue_limit && arr_elem_cpp_type(type) == arr_elem_cpp_type(from) &&
                (!type->row || same_storage(type->row, from->row)))
                return "[&]{ const auto& _from = " + value + "; return " + storage + "(_from.begin(), _from.end()); }()";
            unsupported(n, "incompatible array value");
            return storage + "{}";
        }
        if (!type->row && type->akind != 3 && is_row(n))
            if (const auto row = row_copy(n); row->shape->fixed_axes.empty() && row->shape->ew == type->ew &&
                                              arr_elem_cpp_type(row->shape) == arr_elem_cpp_type(type) && (type->akind || type->depth == row->shape->depth)) {
                const Arr* from = row->shape;
                const bool turned = type->akind ? stored_backwards(from) : stored_backwards(from) != stored_backwards(type);
                const std::string ends = turned ? "_from.rbegin(), _from.rend()" : "_from.begin(), _from.end()";
                if (type->akind) return "[&]{ const auto _from = " + row->value + "; return " + storage + "(" + ends + "); }()";
                return "[&]{ const auto _from = " + row->value + "; " + storage + " _fixed{}; std::copy(" + ends + ", _fixed.begin()); return _fixed; }()";
            }
        const std::string name = n->name();
        const OT kind = n->object_type();
        if (kind == OT::FuncCall && name == "__empty_queue__") return storage + "{}";
        if (kind == OT::FuncCall && name == "__new_array__" && type->akind == 1) {
            const auto args = lst(n, "Tf_call_args");
            const std::string size = args.empty() ? "0" : "static_cast<size_t>(std::max<int64_t>(0, " + as_i64(args[0]) + "))";
            if (args.size() == 1) return storage + "(" + size + ")";
            if (args.size() == 2)
                return "[&]{ " + storage + " _grown = " + array_value(type, args[1]) + "; _grown.resize(" + size +
                       (fills_new_array(args[1]) ? ", std::remove_cvref_t<decltype(_grown.front())>(_grown.front())" : "") + "); return _grown; }()";
        }
        if (kind == OT::MethodFuncCall && (name == "pop_front" || name == "pop_back"))
            if (Arr* from = resolve_arr_expr(ref1(n, "Prefix")); from && from->row && same_storage(type, from->row)) {
                if (cur_rw_) cur_rw_->writes.insert(from->id);
                return "vsim_q_" + name + "(" + arr_expr_cpp(ref1(n, "Prefix")) + ")";
            }
        const int64_t op = kind == OT::Operation ? n->get_field_int("VpiOpType") : 0;
        if (kind == OT::Operation && (op == V::VpiConcatOp || op == V::VpiAssignmentPatternOp) && type->akind != 3) {
            std::string code = "[&]{ std::vector<" + arr_elem_cpp_type(type) + "> _items; ";
            for (Node* item : lst(n, "Operands")) {
                if (item->object_type() == OT::TaggedPattern) {
                    unsupported(item, "keyed pattern for a nested array");
                    return storage + "{}";
                }
                Arr* part = op == V::VpiConcatOp ? resolve_arr_expr(item) : nullptr;
                if (part && (!type->row || !same_storage(type->row, part))) {
                    if (part->akind == 3 || arr_elem_cpp_type(part) != arr_elem_cpp_type(type)) {
                        unsupported(item, "incompatible array in a concatenation");
                        return storage + "{}";
                    }
                    const std::string order = !part->akind && part->left > part->right ? "r" : "";
                    code += "{ const auto& _part = " + arr_expr_cpp(item) + "; _items.insert(_items.end(), _part." + order + "begin(), _part." +
                            order + "end()); } ";
                } else code += "_items.push_back(" + element_value(type, item) + "); ";
            }
            if (type->akind) return code + "return " + storage + "(_items.begin(), _items.end()); }()";
            return code + storage + " _fixed{}; for (size_t _i = 0; _i < _items.size() && _i < _fixed.size(); ++_i) _fixed[" +
                   (type->left > type->right ? "_fixed.size() - 1 - _i" : "_i") + "] = _items[_i]; return _fixed; }()";
        }
        if (kind == OT::Operation && op == V::VpiAssignmentPatternOp && type->akind == 3) {
            // A key and its value in turns, and the default last.
            std::string code = "[&]{ " + storage + " _map; ";
            const auto parts = lst(n, "Operands");
            for (size_t i = 0; i < parts.size();) {
                Node* key = parts[i++];
                const bool rest = key->object_type() == OT::TaggedPattern;
                if (rest ? i != parts.size() : i == parts.size()) {
                    unsupported(n, "malformed associative assignment pattern");
                    return storage + "{}";
                }
                Node* value = rest ? ref1(key, "Pattern") : parts[i++];
                code += "_map" + (rest ? ".fallback" : "[" + subscript_key(const_cast<Arr*>(type), key) + "]") + " = " + element_value(type, value) + "; ";
            }
            return code + "return _map; }()";
        }
        if (kind == OT::Operation && op == V::VpiMultiConcatOp && type->akind != 3 && has_attr(n, "vfe.pattern.repeat_one")) {
            const auto parts = lst(n, "Operands");
            if (const ConstVal count = parts.size() == 2 ? parse_const(parts[0]) : ConstVal{}; count.ok && count.v() >= 1 && count.v() <= 0x7fffffff) {
                const std::string item = arr_elem_cpp_type(type) + "(" + element_value(type, parts[1]) + ")";
                if (type->akind) return storage + "(" + std::to_string(count.v()) + ", " + item + ")";
                return "[&]{ " + storage + " _fixed{}; _fixed.fill(" + item + "); return _fixed; }()";
            }
        }
        if (kind == OT::Operation && op == V::VpiConditionOp) {
            const auto parts = lst(n, "Operands");
            if (parts.size() == 3) {
                const SW sw = self(parts[0]);
                return "(" + nz(gen(parts[0], sw.w, sw.s), sw.w) + " ? " + storage + "(" + array_value(type, parts[1]) + ") : " +
                       storage + "(" + array_value(type, parts[2]) + "))";
            }
        }
        if (is_stream(n)) {
            std::string body = "[&]() { " + storage + " _a{};\n";
            if (emit_stream_to_arr(const_cast<Arr*>(type), "_a", n, body, "  ")) return body + "  return _a; }()";
        }
        if (Fn* source = resolve_any_fn_call(n); source && source->ret_akind && type->akind && type->akind <= 2 && !type->row) {
            std::string body = "[&]() { " + storage + " _a{};\n";
            if (emit_array_call(const_cast<Arr*>(type), n, "_a", body, "  ")) return body + "  return _a; }()";
        }
        unsupported(n, "expression as a whole array");
        return storage + "{}";
    }

    // The %p text of an array whose elements are arrays, or of a map.
    std::string nested_array_text(Arr* a, const std::string& access) {
        if (a->key_cls) {
            unsupported(top_node_, "pattern text of a map with class handles as keys");
            return "std::string()";
        }
        const bool map = a->akind == 3;
        const bool down = !a->akind && a->left > a->right;
        if (!a->row && !map && needs_array_text(a)) return array_text(a, access);
        if (!a->row && !map && !down) return "vsim_rt::sequence_pattern(" + access + ", " + std::to_string(a->ew) + ")";
        const std::string width = std::to_string(a->ew), value = map ? "_e.second" : "_e";
        const std::string key = !map ? "" : a->assoc_str_key ? "vsim_rt::pattern_string(_e.first) + \":\" + "
            : a->key_width > 64 ? "vsim_rt::pattern_hex(vsim_rt::FmtArg::wide(_e.first.w, " + std::to_string(a->key_width) + ", false)) + \":\" + "
                                : "vsim_rt::pattern_hex(vsim_rt::FmtArg::u64(static_cast<uint64_t>(_e.first), " +
                                  std::to_string(a->key_width ? a->key_width : 64) + ", false)) + \":\" + ";
        return "[&]() { std::string _s = \"'{\"; bool _f = true; const auto& _all = " + access + "; for (" +
               (down ? "size_t _i = _all.size(); _i-- > 0;" : "const auto& _e : _all") + ") { " + (down ? "const auto& _e = _all[_i]; " : "") +
               "if (!_f) _s += \", \"; _f = false; _s += " + key +
               (a->row ? nested_array_text(a->row, value) : own_element_text(a) && a->axes.empty() ? array_element_text(a, value) : "vsim_rt::sequence_pattern(" + value + ", " + width + ")") + "; } return _s + \"}\"; }()";
    }

    // Methods of an array whose elements are arrays. Empty for the ones that need no element.
    std::string row_method(Arr* a, Node* call, const std::string& array) {
        const std::string method = call->name();
        const auto args = lst(call, "Tf_call_args");
        if (method == "size" || method == "num" || method == "exists" || method == "delete" || method == "first" ||
            method == "last" || method == "next" || method == "prev" || method == "reverse") return {};
        if (cur_rw_) cur_rw_->writes.insert(a->id);
        if ((method == "push_back" || method == "push_front") && args.size() == 1 && a->akind == 2)
            return "(" + array + "." + method + "(" + array_value(a->row, args[0]) + "), 0ULL)";
        if (method == "insert" && args.size() == 2 && a->akind == 2)
            return "(vsim_seq_insert(" + array + ", " + as_i64(args[0]) + ", " + array_value(a->row, args[1]) + "), 0ULL)";
        if (method == "pop_front" || method == "pop_back") return "((void)vsim_q_" + method + "(" + array + "), 0ULL)";
        unsupported(call, "method " + method + " of an array of arrays");
        return "0ULL";
    }
