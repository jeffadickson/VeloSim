    // ---------------- VPI object description (EmitOptions::vpi_objects) ----------------
    // Included inside Gen. Describes the visible scopes, types and storage to vsim_vpi::Design (velosim_vpi_objects.hpp).

    struct VpiAccess { bool read = false, write = false, force = false; };
    std::unordered_map<std::string, unsigned> vpi_marks_; // position and name -> 1 << VpiMark::Kind
    std::unordered_set<std::string> vpi_marked_modules_;
    std::unordered_map<Node*, std::string> vpi_types_; // typespecs whose layout does not depend on the variable
    int vpi_next_ = 0;

    static std::string vpi_key(const std::string& file, uint32_t line, uint32_t column, const std::string& name) {
        return file + '\n' + std::to_string(line) + '\n' + std::to_string(column) + '\n' + name;
    }
    void vpi_index_marks() {
        if (opts_.vpi_public_ignore) return;
        for (const VpiMark& m : opts_.vpi_marks) {
            if (m.kind == VpiMark::Kind::Module) vpi_marked_modules_.insert(m.name);
            else vpi_marks_[vpi_key(m.file, m.line, m.column, m.name)] |= 1u << static_cast<unsigned>(m.kind);
        }
    }
    // `*` matches any text and `?` one character, as in a control file.
    static bool vpi_glob(std::string_view pattern, std::string_view text) {
        size_t p = 0, t = 0, star = std::string_view::npos, resume = 0;
        while (t < text.size()) {
            if (p < pattern.size() && pattern[p] == '*') { star = p++; resume = t; }
            else if (p < pattern.size() && (pattern[p] == '?' || pattern[p] == text[t])) { ++p; ++t; }
            else if (star != std::string_view::npos) { p = star + 1; t = ++resume; }
            else return false;
        }
        while (p < pattern.size() && pattern[p] == '*') ++p;
        return p == pattern.size();
    }
    static std::string vpi_def(const std::string& name) {
        const auto at = name.find('@');
        return at == std::string::npos ? name : name.substr(at + 1);
    }
    // `module` is given for a port, which may carry the comment on its direction declaration instead of on the net or
    // variable declared separately under the same name.
    VpiAccess vpi_access(Node* n, const std::string& def, int depth, bool param, const Node* module = nullptr) const {
        VpiAccess a;
        if (opts_.vpi_public_flat_rw || depth <= opts_.vpi_public_depth) a.read = a.write = true;
        if (param && opts_.vpi_public_params) a.read = true;
        const auto grant = [&](unsigned kinds) {
            const auto has = [&](VpiMark::Kind k) { return (kinds >> static_cast<unsigned>(k)) & 1u; };
            if (has(VpiMark::Kind::FlatRw)) a.read = a.write = true;
            if (has(VpiMark::Kind::FlatRd)) a.read = true;
            if (has(VpiMark::Kind::Forceable)) a.force = true;
        };
        if (auto it = vpi_marks_.find(vpi_key(n->file, n->line_no, n->column_no, n->name())); it != vpi_marks_.end()) grant(it->second);
        if (module && !opts_.vpi_public_ignore)
            for (const VpiMark& m : opts_.vpi_marks)
                if (m.kind != VpiMark::Kind::Module && m.name == n->name() && m.file == module->file && m.line >= module->line_no && m.line <= module->end_line_no)
                    grant(1u << static_cast<unsigned>(m.kind));
        for (const VpiRule& r : opts_.vpi_rules)
            if (vpi_glob(r.module, def) && vpi_glob(r.name, n->name())) grant(1u << static_cast<unsigned>(r.kind));
        if (param) a.write = a.force = false;
        return a;
    }
    // The module that declares something in this scope; generate blocks belong to theirs.
    std::pair<std::string, int> vpi_module(int scope) const {
        int depth = 0;
        std::string def;
        for (int i = scope; i >= 0; i = scope_meta_[static_cast<size_t>(i)].parent) {
            Node* n = scope_meta_[static_cast<size_t>(i)].node;
            if (n && n->object_type() == OT::GenScope) continue;
            if (!depth++) def = n ? vpi_def(n->def_name()) : std::string();
        }
        return {def, depth};
    }
    // Forced bits need storage of their own, so this runs before any store is generated.
    void vpi_prepare() {
        if (!opts_.vpi_objects) return;
        vpi_index_marks();
        for (size_t i = 0; i < scope_meta_.size(); ++i) {
            Node* scope = scope_meta_[i].node;
            if (!scope) continue;
            const auto [def, depth] = vpi_module(static_cast<int>(i));
            for (const char* list : {"Variables", "Nets"})
                for (Node* n : lst(scope, list)) {
                    if (const auto arr = arr_by_node_.find(n); opts_.root_access && arr != arr_by_node_.end() && vpi_access(n, def, depth, false).force) {
                        Arr* a = arr->second;
                        if (a->akind || !a->axes.empty() || a->elem_is_str || a->elem_is_real || a->elem_is_event || a->elem_cls || a->elem_mixed_rec ||
                            !a->elem_vif_def.empty() || a->function_local || a->block_array || a->ew > 64 || a->depth > 65536) {
                            unsupported(n, "forceable declaration of this type");
                            continue;
                        }
                        a->forced = true;
                        host_forced_arrs_.insert(a);
                        any_force_ = true;
                        continue;
                    }
                    // A port may also carry its comment elsewhere in the module.
                    const VpiAccess any = vpi_access(n, def, depth, false, scope);
                    const bool shown = any.read || any.write || any.force;
                    if (const auto arr = arr_by_node_.find(n); shown && arr != arr_by_node_.end()) vpi_visible_arrs_.insert(arr->second);
                    const auto it = sig_by_node_.find(n);
                    if (it == sig_by_node_.end()) continue;
                    const VpiAccess access = vpi_access(n, def, depth, false);
                    Sig* s = it->second;
                    if (shown) {
                        const Sig* stored = s;
                        while (stored->alias_of) stored = stored->alias_of;
                        vpi_visible_.insert(stored);
                    }
                    if (opts_.root_access && access.write && !access.force && !s->local && !s->mixed_record && s->vkind <= 1) host_writes_.insert(s);
                    if (!access.force) continue;
                    if (s->local || s->mixed_record || s->vkind > 1) continue;
                    s->forced = true;
                    vpi_forceable_.insert(s);
                    any_force_ = true;
                }
        }
    }
    std::unordered_set<const Sig*> vpi_forceable_;
    std::unordered_set<const Sig*> vpi_visible_; // Need a value of their own that is always up to date
    std::unordered_set<const Arr*> vpi_visible_arrs_;

    // ---------------- Saved models (EmitOptions::savable) ----------------
    // Every data member of the finished class is archived, whatever part of the generator declared it. A declaration
    // that is not understood is refused here, and a member whose type cannot be written to a file fails to compile.
    std::string archive_code(const std::string& text, const std::string& cls) {
        if (use_coro_ || has_delay_ || !oscillators_.empty() || !inertial_.empty()) unsupported(nullptr, "saving a model with delays or suspended processes");
        if (!classes_.empty()) unsupported(nullptr, "saving a model with class objects");
        std::vector<std::string> names;
        std::string signature;
        const size_t begin = text.rfind("\nstruct " + cls + " {\n");
        std::istringstream lines(begin == std::string::npos ? std::string() : text.substr(begin + 1));
        for (std::string line; std::getline(lines, line);) {
            // Members sit two spaces deep. Bodies of functions and types are deeper.
            if (line.size() < 4 || line.compare(0, 2, "  ") || line[2] == ' ' || line[2] == '/') continue;
            line.erase(0, 2);
            // `_vlSymsp_obj` only leads back to the model, and `_nba_objs` is empty after every evaluation.
            if (line == "};" || line == "} _vlSymsp_obj;" || line == "std::vector<std::function<void()>> _nba_objs;" || line.rfind("template ", 0) == 0) continue;
            if (line.back() == ';') {
                for (const std::string& declaration : split_outside(line, ';')) archive_members(declaration, names);
                signature += line + "\n";
            } else if (line.back() != '}' && line.find('=') < line.find('(')) unsupported(nullptr, "saving member " + line);
        }
        if (names.empty()) unsupported(nullptr, "saving this model");
        uint64_t hash = 0xcbf29ce484222325ULL;
        for (const unsigned char c : signature) hash = (hash ^ c) * 0x100000001b3ULL;
        std::string o = "  static constexpr uint64_t _archive_key = " + std::to_string(hash) + "ULL;\n  template <class A> void _archive(A& a) {\n";
        for (const std::string& name : names) o += "    a.value(this->" + name + ");\n";
        return o + "  }\n";
    }
    // Splits where no bracket is open, which also passes over template arguments and initializers.
    static std::vector<std::string> split_outside(const std::string& text, char at) {
        std::vector<std::string> parts(1);
        int nesting = 0;
        for (const char c : text) {
            if (c == at && !nesting) { parts.emplace_back(); continue; }
            if (c == '<' || c == '(' || c == '{' || c == '[') ++nesting;
            if (c == '>' || c == ')' || c == '}' || c == ']') --nesting;
            if (c != ' ' || !parts.back().empty()) parts.back() += c;
        }
        if (parts.back().empty()) parts.pop_back();
        return parts;
    }
    void archive_members(std::string body, std::vector<std::string>& names) {
        const auto starts = [&](const char* word) { return body.rfind(word, 0) == 0; };
        if (starts("using ") || starts("struct ") || starts("static constexpr ") || starts("explicit ")) return;
        // These point at the model and its context.
        if (starts("VerilatedContext* _ctx") || starts("_VlSymsp* vlSymsp")) return;
        if (starts("alignas(")) body.erase(0, body.find(' ') + 1);
        for (const std::string& part : split_outside(body, ',')) {
            // What precedes the initializer ends in the name.
            std::string p = part.substr(0, part.find_first_of("={"));
            while (!p.empty() && p.back() == ' ') p.pop_back();
            const size_t before = p.find_last_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_$");
            const std::string name = p.substr(before == std::string::npos ? 0 : before + 1);
            if (name.empty() || starts("static ") || starts("inline ") || p.find_first_of("&*()") != std::string::npos)
                return unsupported(nullptr, "saving member " + body);
            names.push_back(name);
        }
    }

    // ---------------- Host access by name (EmitOptions::root_access) ----------------
    // A host may write `x__VforceEn` and `x__VforceVal` between evaluations. Those are an overlay: when the enable
    // bits fall, the declaration shows what the design stored last, so that value is kept beside the visible one.
    std::unordered_set<const Arr*> host_forced_arrs_;
    // A force or release in the design marks what it holds as changed, so logic and processes can still be skipped. The
    // host forces through plain C++ members.
    bool host_forces() const { return !vpi_forceable_.empty() || !host_forced_arrs_.empty(); }
    bool host_forced(const Sig* s) const { return opts_.root_access && !s->vkind && !s->local && vpi_forceable_.contains(s); }
    bool host_forced(const Arr* a) const { return host_forced_arrs_.contains(a); }
    template <class T> static std::string host_base(const T* x) { return "_hb" + std::to_string(x->id); }
    // A value that the host writes over a continuous assignment stays until the assignment produces another one.
    std::unordered_set<const Sig*> host_writes_, host_holds_;
    const Sig* host_held(Node* lhs, Node* scope) {
        if (host_writes_.empty()) return nullptr;
        Node* const saved = std::exchange(cur_scope_, scope ? scope : cur_scope_);
        const Sig* s = lhs && (lhs->object_type() == OT::RefObj || sig_by_node_.contains(lhs)) ? resolve_ref(lhs).sig : nullptr;
        cur_scope_ = saved;
        if (!s || !host_writes_.contains(s)) return nullptr;
        host_holds_.insert(s);
        return s;
    }
    static std::string host_driven(const Sig* s) { return "_hd" + std::to_string(s->id); }
    std::string host_unforced(const Sig* s, const std::string& owner, const std::string& value) const {
        return "static_cast<" + stype(s->w) + ">(vsim_rt::host_unforced(" + owner + value + ", " + owner + "fz" + std::to_string(s->id) + ", " + owner + host_base(s) + "))";
    }
    std::string host_storage() {
        std::string o;
        const auto fields = [&](int id, const std::string& type) {
            const std::string n = std::to_string(id);
            o += "  " + type + " _hb" + n + "{}, _he" + n + "{}, _hv" + n + "{}, _ho" + n + "{};\n";
        };
        for (const auto& s : sigs_) if (host_forced(s.get())) fields(s->id, stype(s->w));
        for (const auto& s : sigs_) if (host_holds_.contains(s.get())) o += "  std::optional<decltype(" + s->cpp + ")> " + host_driven(s.get()) + ";\n";
        for (const auto& a : arrs_) if (host_forced(a.get())) fields(a->id, "std::array<" + stype(a->ew) + ", " + std::to_string(a->depth) + ">");
        return o;
    }
    // Take over what the host wrote since the last evaluation.
    std::string host_sync() {
        std::string o = "  void _host_sync() {\n    unsigned c = 0;\n";
        for (const auto& s : sigs_)
            if (s->top_port && s->dir == 1 && !s->vkind && !s->mixed_record && s->w < 64 && s->w != 32 && s->w != 16 && s->w != 8)
                o += "    vsim_rt::host_input(this->" + s->cpp + ", " + lit(maskv(s->w)) + ", " + vpi_text(s->sv_name.empty() ? s->cpp : s->sv_name) + ");\n";
        for (const auto& s : sigs_) {
            if (!host_forced(s.get())) continue;
            const std::string n = std::to_string(s->id);
            o += "    c |= vsim_rt::host_force(this->" + s->cpp + ", fz" + n + ", fv" + n + ", _hb" + n + ", _he" + n + ", _hv" + n + ", _ho" + n + ");\n";
        }
        for (const auto& a : arrs_) {
            if (!host_forced(a.get())) continue;
            const std::string n = std::to_string(a->id);
            o += "    for (size_t i = 0; i < " + std::to_string(a->depth) + "; ++i) c |= vsim_rt::host_force(this->" + a->cpp + "[i], _afm_" + n + "[i], _afv_" + n +
                 "[i], _hb" + n + "[i], _he" + n + "[i], _hv" + n + "[i], _ho" + n + "[i]);\n";
        }
        // A plain write through a name leaves no trace, so a model with writable names always looks again.
        o += std::string("    if (") + (host_writable_ ? "true" : "c") + ") ++vsim_rt::g_host_writes;\n";
        if (any_force_) o += "    if (c & 2u) _force_settle();\n";
        return o + "  }\n";
    }
    bool host_writable_ = false;
    // The names in Verilator's root class: every scope from the top module down, joined by __DOT__.
    std::string host_names(const std::string& cls) {
        if (!opts_.root_access) return {};
        std::string o;
        std::unordered_set<std::string> seen;
        for (const auto& s : sigs_) seen.insert(s->cpp);
        const auto alias = [&](const std::string& name, const std::string& storage) {
            if (seen.insert(name).second) o += "  decltype(" + storage + ")& " + name + " = " + storage + ";\n";
        };
        const auto array = [&](const Arr* a, const std::string& name, const std::string& storage) {
            if (a->fixed_axes.size() < 2) { alias(name, storage); return; }
            std::string dims;
            for (const auto& [low, count] : a->fixed_axes) dims += ", " + std::to_string(count);
            if (seen.insert(name).second) o += "  vsim_rt::HostArray<" + arr_elem_cpp_type(a) + dims + "> " + name + "{" + storage + ".data()};\n";
        };
        std::vector<std::string> prefix(scope_meta_.size());
        for (size_t i = 0; i < scope_meta_.size(); ++i) {
            const ScopeMeta& sm = scope_meta_[i];
            if (!sm.node || sm.pkg) continue;
            const std::string own = sm.parent < 0 ? vpi_def(sm.node->def_name().empty() ? sm.node->name() : sm.node->def_name()) : vpi_def(sm.node->name());
            prefix[i] = (sm.parent < 0 ? std::string() : prefix[static_cast<size_t>(sm.parent)]) + verilated_name(own) + "__DOT__";
            const auto [def, depth] = vpi_module(static_cast<int>(i));
            for (const char* list : {"Variables", "Nets"})
                for (Node* n : lst(sm.node, list)) {
                    if (n->name().empty()) continue;
                    const VpiAccess access = vpi_access(n, def, depth, false, sm.node);
                    if (!access.read && !access.force) continue;
                    const std::string name = prefix[i] + verilated_name(n->name());
                    if (const auto it = arr_by_node_.find(n); it != arr_by_node_.end()) {
                        const Arr* a = it->second;
                        if (a->akind || !a->axes.empty() || a->elem_cls || a->elem_is_event || !a->elem_vif_def.empty() || a->function_local || a->block_array || a->string_record) continue;
                        host_writable_ |= access.write;
                        array(a, name, a->cpp);
                        if (!host_forced(a)) continue;
                        array(a, name + "__VforceEn", "_he" + std::to_string(a->id));
                        array(a, name + "__VforceVal", "_hv" + std::to_string(a->id));
                        continue;
                    }
                    const auto it = sig_by_node_.find(n);
                    if (it == sig_by_node_.end()) continue;
                    const Sig* s = it->second;
                    while (s->alias_of) s = s->alias_of;
                    if (s->local || s->vkind > 2 || s->mixed_record) continue;
                    host_writable_ |= access.write;
                    alias(name, s->cpp);
                    if (!host_forced(s)) continue;
                    alias(name + "__VforceEn", "_he" + std::to_string(s->id));
                    alias(name + "__VforceVal", "_hv" + std::to_string(s->id));
                }
        }
        if (seen.insert("rootp").second) o += "  " + cls + "* const rootp = this;\n";
        return o;
    }

    static std::string vpi_text(const std::string& s) {
        std::string o = "\"";
        for (const char c : s) {
            const auto u = static_cast<unsigned char>(c);
            if (c == '\\' || c == '"') { o += '\\'; o += c; }
            else if (u >= 0x20 && u < 0x7f) o += c;
            else {
                char b[8];
                std::snprintf(b, sizeof b, "\\%03o", u);
                o += b;
            }
        }
        return o + "\"";
    }
    using VpiRanges = std::vector<std::pair<int64_t, int64_t>>;
    bool vpi_own_ranges(Node* ts, VpiRanges& out) {
        for (Node* r : lst(ts, "Ranges")) {
            const ConstVal l = parse_const(ref1(r, "Left_expr")), rr = parse_const(ref1(r, "Right_expr"));
            if (!l.ok || !rr.ok) return false;
            out.emplace_back(array_bound(l), array_bound(rr));
        }
        return true;
    }
    // Packed dimensions, outermost first. A scalar has none.
    VpiRanges vpi_packed(Node* ts, uint32_t width, int nesting = 0) {
        VpiRanges out;
        ts = unwrap_ts(ts);
        const VpiRanges flat = width > 1 ? VpiRanges{{static_cast<int64_t>(width) - 1, 0}} : VpiRanges{};
        if (!ts || too_deep(nesting)) return flat;
        switch (ts->object_type()) {
            case OT::EnumTypespec: {
                Node* base = ref1(ts, "Base_typespec");
                return base ? vpi_packed(base, width, nesting + 1) : flat;
            }
            case OT::PackedArrayTypespec: {
                if (!vpi_own_ranges(ts, out)) return flat;
                Node* elem = ref1(ts, "Elem_typespec");
                const auto inner = vpi_packed(elem, static_cast<uint32_t>(ts_width(elem)), nesting + 1);
                out.insert(out.end(), inner.begin(), inner.end());
                break;
            }
            case OT::LogicTypespec: case OT::BitTypespec:
                if (!vpi_own_ranges(ts, out)) return flat;
                break;
            default: return flat;
        }
        uint64_t size = 1;
        for (const auto& [l, r] : out) size *= static_cast<uint64_t>(std::llabs(l - r)) + 1;
        return size == width ? out : flat;
    }
    static std::string vpi_ranges(const VpiRanges& ranges) {
        std::string o = "{";
        for (const auto& [l, r] : ranges) o += (o.size() > 1 ? ", {" : "{") + std::to_string(l) + ", " + std::to_string(r) + "}";
        return o + "}";
    }
    std::string vpi_new_type(const char* kind, uint32_t width, bool sgn, bool bit, const VpiRanges& packed, std::string& o) {
        const std::string name = "t" + std::to_string(vpi_next_++);
        o += "    auto* " + name + " = d.type(vsim_vpi::Kind::" + kind + ", " + std::to_string(width) + (sgn ? ", true" : ", false") +
             (bit ? ", true, " : ", false, ") + vpi_ranges(packed) + ");\n";
        return name;
    }
    static bool vpi_unpacked_record(Node* ts) {
        return ts && (ts->object_type() == OT::StructTypespec || ts->object_type() == OT::UnionTypespec) && !ts->get_field_bool("VpiPacked");
    }
    // The type of a value kept as one vector. Unpacked records are flattened with the first member highest.
    std::string vpi_vector_type(Node* ts, uint32_t width, bool sgn, bool is_bit, std::string& o, int nesting = 0) {
        ts = unwrap_ts(ts);
        if (ts) if (auto it = vpi_types_.find(ts); it != vpi_types_.end()) return it->second;
        const OT ot = ts ? ts->object_type() : OT::LogicTypespec;
        if (!vpi_unpacked_record(ts) || too_deep(nesting)) {
            const char* kind = ot == OT::RealTypespec ? "Real" : ot == OT::ShortRealTypespec ? "ShortReal" : "Vector";
            const std::string t = vpi_new_type(kind, width, sgn, is_bit || ot == OT::BitTypespec,
                                               kind[0] == 'V' ? vpi_packed(ts, width) : VpiRanges{}, o);
            if (ts) vpi_types_[ts] = t;
            return t;
        }
        const bool is_union = ot == OT::UnionTypespec;
        const std::string t = vpi_new_type(is_union ? "Union" : "Struct", width, false, false, {}, o);
        int64_t end = width;
        for (Node* m : lst(ts, "Members")) {
            Node* mts = unwrap_ts(ref1(m, "Typespec"));
            const int64_t mw = ts_width(mts);
            end -= is_union ? 0 : mw;
            VpiRanges dims;
            Node* leaf = mts;
            while (leaf && leaf->object_type() == OT::ArrayTypespec && vpi_own_ranges(leaf, dims)) {
                Node* elem = unwrap_ts(ref1(leaf, "Elem_typespec"));
                if (elem == leaf) break;
                leaf = elem;
            }
            const int64_t lw = ts_width(leaf);
            const std::string lt = vpi_vector_type(leaf, static_cast<uint32_t>(lw), leaf && leaf->get_field_bool("VpiSigned"), false, o, nesting + 1);
            std::vector<std::string> text;
            int64_t step = lw;
            for (auto it = dims.rbegin(); it != dims.rend(); ++it) { // The left bound is the most significant element.
                const auto [l, r] = *it;
                const int64_t n = std::llabs(l - r) + 1;
                const bool up = l < r;
                text.push_back("{{" + std::to_string(l) + ", " + std::to_string(r) + "}, " + std::to_string(up ? (n - 1) * step : 0) + ", " +
                               std::to_string(up ? -step : step) + "}");
                step *= n;
            }
            o += "    " + t + "->members.push_back({" + vpi_text(m->name()) + ", " + lt + ", {" + vpi_join(text) + "}, " + std::to_string(is_union ? 0 : end) + "});\n";
        }
        vpi_types_[ts] = t;
        return t;
    }
    static std::string vpi_join(const std::vector<std::string>& inner_first) {
        std::string o;
        for (auto it = inner_first.rbegin(); it != inner_first.rend(); ++it) o += (o.empty() ? "" : ", ") + *it;
        return o;
    }
    // The type of a record kept as a C++ struct; `at` is an lvalue of that struct.
    std::string vpi_record_type(Node* ts, const std::string& at, std::string& o, int nesting = 0) {
        const std::string t = vpi_new_type("Struct", 0, false, false, {}, o);
        const auto def = mixed_rec_defs_.find(unwrap_ts(ts));
        if (def == mixed_rec_defs_.end() || too_deep(nesting)) return t;
        for (const auto& mf : def->second.members) {
            if (mf.seq_akind || mf.cls || mf.is_unsupported_arr) continue;
            const std::string first = at + "." + mf.cpp_field;
            std::string leaf = first;
            for (size_t i = 0; i < mf.arr_dims.size(); ++i) leaf += "[0]";
            std::string lt;
            if (mf.is_str) lt = vpi_new_type("String", 64, false, false, {}, o);
            else if (mf.nested_rec) lt = vpi_record_type(mf.nested_rec, leaf, o, nesting + 1);
            else lt = vpi_vector_type(mf.elem_ts ? mf.elem_ts : mf.ts, mf.w, mf.sgn, false, o);
            std::vector<std::string> text;
            int64_t inner = 1;
            for (auto it = mf.arr_dims.rbegin(); it != mf.arr_dims.rend(); ++it) { // The left bound is element zero.
                const auto [l, r] = *it;
                const int64_t n = std::llabs(l - r) + 1;
                const std::string unit = "static_cast<int64_t>(8 * sizeof(" + leaf + "))";
                text.push_back("{{" + std::to_string(l) + ", " + std::to_string(r) + "}, " + std::to_string(l > r ? (n - 1) * inner : 0) + " * " + unit +
                               ", " + std::to_string(l > r ? -inner : inner) + " * " + unit + "}");
                inner *= n;
            }
            o += "    " + t + "->members.push_back({" + vpi_text(mf.sv_name) + ", " + lt + ", {" + vpi_join(text) + "}, vsim_vpi::distance(&" + at + ", &" + first + ")});\n";
        }
        return t;
    }

    std::string vpi_variable(Node* n, bool net, int dir, bool top_port, VpiAccess access, const std::string& scope, std::string& o,
                             const std::unordered_set<int>& driven) {
        unsigned flags = (access.write ? 1u : 0u) | (net ? 4u : 0u) | (top_port ? 32u : 0u);
        const auto add = [&](const std::string& type, const std::string& dims, const std::string& base, const std::string& tail) {
            o += "    " + std::string(tail.empty() ? "" : "{ auto& v = ") + "d.var(" + scope + ", " + vpi_text(n->name()) + ", " + type + ", {" + dims + "}, " + base + ", " +
                 std::to_string(flags) + ", " + std::to_string(dir) + ");" + (tail.empty() ? "" : " " + tail + " }") + "\n";
        };
        if (auto it = arr_by_node_.find(n); it != arr_by_node_.end()) {
            const Arr* a = it->second;
            if (attr_val(n, "vfe.net.1") == "1") flags |= 4u;
            if (a->akind || !a->axes.empty() || a->elem_cls || a->elem_is_event || !a->elem_vif_def.empty() || a->function_local || a->block_array || a->string_record)
                return {};
            // Top-level ports can share names with registration locals (d, t0, s0, ...) or the name argument.
            const std::string storage = "this->" + a->cpp;
            Node* leaf = n;
            while (leaf->object_type() == OT::ArrayVar && !lst(leaf, "Variables").empty()) leaf = lst(leaf, "Variables")[0];
            std::string type;
            if (a->elem_is_str) type = vpi_new_type("String", 64, false, false, {}, o);
            else if (a->elem_mixed_rec) type = vpi_record_type(a->elem_mixed_rec, storage + ".data()[0]", o);
            else if (a->elem_is_real) type = vpi_new_type(a->elem_is_shortreal ? "ShortReal" : "Real", a->ew, true, false, {}, o);
            else type = vpi_vector_type(a->ets, a->ew, a->esgn, leaf->object_type() == OT::BitVar, o);
            std::vector<std::string> dims;
            int64_t inner = 1;
            for (auto b = a->fixed_bounds.rbegin(); b != a->fixed_bounds.rend(); ++b) {
                dims.push_back("{{" + std::to_string(b->first) + ", " + std::to_string(b->second) + "}, 0, " + std::to_string(inner) +
                               " * static_cast<int64_t>(8 * sizeof(" + storage + ".data()[0]))}");
                inner *= std::llabs(b->first - b->second) + 1;
            }
            add(type, vpi_join(dims), storage + ".data()", {});
            return a->cpp;
        }
        const auto it = sig_by_node_.find(n);
        if (it == sig_by_node_.end()) return {};
        Sig* s = it->second;
        while (s->alias_of) s = s->alias_of;
        if (s->local || (s->vkind && s->vkind != 1 && s->vkind != 2)) return {};
        std::string type, tail;
        Node* ts = ref1(n, "Typespec");
        const std::string storage = "this->" + s->cpp;
        if (s->mixed_record) type = vpi_record_type(s->mixed_record, storage, o);
        else if (s->vkind == 2) type = vpi_new_type("String", 64, false, false, {}, o);
        else if (s->vkind == 1) type = vpi_new_type(s->is_shortreal ? "ShortReal" : "Real", s->w, true, false, {}, o);
        else type = vpi_vector_type(ts, s->w, s->sgn, n->object_type() == OT::BitVar, o);
        if (driven.contains(s->id)) flags |= 16u;
        // A writable signal that the design forces itself can be forced from outside too.
        if ((vpi_forceable_.contains(s) && access.force) || (s->forced && access.write)) {
            flags |= 8u;
            const std::string id = std::to_string(s->id);
            tail = "v.force_on = reinterpret_cast<char*>(&fz" + id + "); v.force_value = reinterpret_cast<char*>(&fv" + id + ");";
            std::string unlink;
            if (force_links_.contains(s->id) || force_exprs_.contains(s->id)) unlink += " _force_from" + id + " = -1;";
            if (force_slice_ids_by_sig_.contains(s->id) && slice_force_clears_.contains(s->id))
                unlink += " _sf_clear" + id + "(0, " + std::to_string(s->w) + ");";
            if (!unlink.empty()) tail += " v.force_unlink = [this] {" + unlink + " };";
        }
        add(type, {}, "&" + storage, tail);
        return s->cpp;
    }
    static std::string vpi_bytes(const ConstVal& c) {
        std::string s;
        for (size_t i = (c.w + 7) / 8; i-- > 0;)
            if (i / 8 < c.words.size())
                if (const char ch = static_cast<char>(c.words[i / 8] >> (8 * (i % 8)))) s += ch;
        return s;
    }
    bool vpi_parameter(Node* pa, const std::string& scope, std::string& o) {
        Node* p = ref1(pa, "Lhs");
        Node* value = ref1(pa, "Rhs");
        Node* ts = unwrap_ts(ref1(p, "Typespec"));
        const auto add = [&](const std::string& type, const std::string& dims, const std::string& base) {
            o += "    d.var(" + scope + ", " + vpi_text(p->name()) + ", " + type + ", {" + dims + "}, " + base + ", 2, 0);\n";
        };
        const auto words = [&](const ConstVal& c, uint32_t w) {
            std::string t = "{";
            const bool negative = c.sgn && c.w && ((c.words.empty() ? 0 : c.words[(c.w - 1) / 64]) >> ((c.w - 1) % 64)) & 1u;
            for (uint32_t i = 0; i < (w + 63) / 64; ++i) {
                uint64_t x = i < c.words.size() ? c.words[i] : negative ? ~uint64_t{0} : 0;
                if (negative && i == (c.w - 1) / 64) x |= ~maskv(((c.w - 1) % 64) + 1);
                if (c.fill && c.v()) x = ~uint64_t{0};
                if (i == (w - 1) / 64) x &= maskv(((w - 1) % 64) + 1);
                t += (i ? ", " : "") + lit(x);
            }
            return "d.constant(" + t + "})";
        };
        if (ts && ts->object_type() == OT::ArrayTypespec) {
            VpiRanges dims;
            if (!vpi_own_ranges(ts, dims) || dims.size() != 1) return false;
            Node* elem = unwrap_ts(ref1(ts, "Elem_typespec"));
            const int64_t n = std::llabs(dims[0].first - dims[0].second) + 1;
            const auto items = value ? lst(value, "Operands") : lst(p, "Operands");
            if (!elem || n > 65536 || static_cast<int64_t>(items.size()) != n) return false;
            const bool text = elem->object_type() == OT::StringTypespec;
            const auto width = static_cast<uint32_t>(ts_width(elem));
            const uint32_t slots = (width + 63) / 64;
            std::string list;
            for (int64_t i = 0; i < n; ++i) { // Stored by index; a pattern lists the left bound first.
                const ConstVal c = parse_const(items[static_cast<size_t>(dims[0].first <= dims[0].second ? i : n - 1 - i)]);
                if (!c.ok) return false;
                if (text) list += (i ? ", " : "") + vpi_text(vpi_bytes(c));
                else for (uint32_t k = 0; k < slots; ++k) list += (list.empty() ? "" : ", ") + lit(k < c.words.size() ? c.words[k] : 0);
            }
            const std::string dim = "{{" + std::to_string(dims[0].first) + ", " + std::to_string(dims[0].second) + "}, 0, " +
                                    (text ? std::string("static_cast<int64_t>(8 * sizeof(std::string))") : std::to_string(64 * slots)) + "}";
            const std::string type = text ? vpi_new_type("String", 64, false, false, {}, o)
                                          : vpi_vector_type(elem, width, elem->get_field_bool("VpiSigned"), false, o);
            add(type, dim, text ? "d.constant_texts({" + list + "})" : "d.constant({" + list + "})");
            return true;
        }
        const ConstVal c = parse_const(p);
        if (!c.ok) return false;
        const std::string raw = value ? value->get_field_string("VpiValue") : p->get_field_string("VpiValue");
        const OT ot = ts ? ts->object_type() : OT::LogicTypespec;
        if (ot == OT::StringTypespec) add(vpi_new_type("String", 64, false, false, {}, o), {}, "d.constant_text(" + vpi_text(vpi_bytes(c)) + ")");
        else if (ot == OT::RealTypespec || ot == OT::ShortRealTypespec || raw.starts_with("REAL:"))
            add(vpi_new_type("Real", 64, true, false, {}, o), {}, words(c, 64));
        else {
            const bool typed = ts && !(ot == OT::LogicTypespec && lst(ts, "Ranges").empty() && c.w > 1);
            const auto w = static_cast<uint32_t>(typed ? ts_width(ts) : std::max<uint32_t>(1, c.w));
            add(typed ? vpi_vector_type(ts, w, ts->get_field_bool("VpiSigned"), false, o)
                      : vpi_new_type("Vector", w, c.sgn, false, vpi_packed(nullptr, w), o), {}, words(c, w));
        }
        return true;
    }

    // The name Verilator's C++ model gives a port: a character that C++ does not allow, and the second of two
    // underscores, is written as "__0" and its two hexadecimal digits.
    static std::string verilated_name(const std::string& name) {
        std::string o;
        for (size_t i = 0; i < name.size(); ++i) {
            const auto c = static_cast<unsigned char>(name[i]);
            const bool plain = c == '_' ? i == 0 || name[i - 1] != '_' : i ? std::isalnum(c) != 0 : std::isalpha(c) != 0;
            if (plain) { o += name[i]; continue; }
            char b[8];
            std::snprintf(b, sizeof b, "__0%02X", c);
            for (char* p = b + 3; *p; ++p) if (c != '_') *p = static_cast<char>(std::tolower(static_cast<unsigned char>(*p)));
            o += b;
        }
        return o;
    }
    std::string vpi_description(const std::string& cls) {
        std::unordered_set<int> driven;
        for (auto& item : items_)
            if (item->k == IK::Cont) driven.insert(item->rw.writes.begin(), item->rw.writes.end());
        const size_t count = scope_meta_.size();
        std::vector<std::string> contents(count), names(count);
        std::vector<char> visible(count, 0);
        std::string port_aliases;
        std::unordered_set<std::string> port_names;
        for (const auto& s : sigs_) port_names.insert(s->cpp);
        vpi_types_.clear();
        for (size_t i = 0; i < count; ++i) {
            const ScopeMeta& sm = scope_meta_[i];
            names[i] = "s" + std::to_string(i);
            if (!sm.node) continue;
            const auto [def, depth] = vpi_module(static_cast<int>(i));
            const bool top = sm.parent < 0 && !sm.pkg;
            std::unordered_map<std::string, int> ports;
            std::unordered_set<std::string> aliased, seen;
            for (Node* p : lst(sm.node, "Ports")) {
                ports[p->name()] = static_cast<int>(p->get_field_int("VpiDirection"));
                if (aliased_ports_.contains(p)) aliased.insert(p->name());
            }
            std::string& o = contents[i];
            // A constant array of texts is a parameter to an application, although the model keeps it in a variable.
            std::unordered_set<std::string> constants;
            for (Node* pa : lst(sm.node, "Param_assigns"))
                if (Node* p = ref1(pa, "Lhs")) constants.insert(p->name());
            for (const char* list : {"Variables", "Nets"})
                for (Node* n : lst(sm.node, list)) {
                    if (n->name().empty() || aliased.contains(n->name())) continue;
                    if (n->get_field_bool("VpiConstantVariable") && constants.contains(n->name())) continue;
                    if (const auto it = sig_by_node_.find(n); top && it != sig_by_node_.end() && ports.contains(n->name()) && !it->second->mixed_record)
                        if (const std::string alias = verilated_name(n->name()); alias != it->second->cpp && !reserved_port(alias, cls) && sanitize(alias) == alias && port_names.insert(alias).second)
                            port_aliases += "  decltype(" + it->second->cpp + ")& " + alias + " = " + it->second->cpp + ";\n";
                    const VpiAccess access = vpi_access(n, def, depth, false, ports.contains(n->name()) ? sm.node : nullptr);
                    if (!access.read || !seen.insert(n->name()).second) continue;
                    const auto port = ports.find(n->name());
                    if (!vpi_variable(n, list[0] == 'N', port == ports.end() ? 0 : port->second, top && port != ports.end(), access, names[i], o, driven).empty())
                        visible[i] = 1;
                }
            for (Node* pa : lst(sm.node, "Param_assigns")) {
                Node* p = ref1(pa, "Lhs");
                if (!p || p->name().empty() || seen.contains(p->name())) continue;
                // A loop variable of a generate block has a value only in this assignment and no declared type.
                if (sm.node->object_type() == OT::GenScope && p->get_field_string("VpiValue").empty() && !ref1(p, "Typespec")) continue;
                if (!vpi_access(p, def, depth, true).read || !vpi_parameter(pa, names[i], o)) continue;
                seen.insert(p->name());
                visible[i] = 1;
            }
            if (top || (sm.node->object_type() != OT::GenScope && !sm.pkg && vpi_marked_modules_.contains(def))) visible[i] = 1;
        }
        for (size_t i = count; i-- > 0;)
            if (visible[i] && scope_meta_[i].parent >= 0) visible[static_cast<size_t>(scope_meta_[i].parent)] = 1;
        std::string o = port_aliases + "  void _register_vpi_objects(const char* name) {\n    vsim_vpi::keep_exports();\n    auto& d = vsim_vpi::Design::instance();\n";
        o += "    d.begin(_ctx, this, name, " + vpi_text(opts_.vpi_product) + ", " + (any_force_ ? "[this] { try { _force_settle(); } catch (const ModelExit&) {} }" : "nullptr") +
             ");\n";
        // Types used by several scopes are declared once, before the first scope that needs them.
        for (size_t i = 0; i < count; ++i) {
            const ScopeMeta& sm = scope_meta_[i];
            if (!visible[i] || !sm.node) continue;
            const bool generate = sm.node->object_type() == OT::GenScope;
            std::string name = sm.parent < 0 && !sm.pkg ? vpi_def(sm.node->def_name().empty() ? sm.node->name() : sm.node->def_name()) : vpi_def(sm.node->name());
            std::string index = "0";
            bool indexed = false;
            // `name[3]` is an element of an instance array or a loop. An escaped identifier can look the same, so
            // only a plain name in front of the brackets counts.
            if (const auto open = name.rfind('['); open != std::string::npos && open > 0 && name.back() == ']') {
                const std::string base = name.substr(0, open), digits = name.substr(open + 1, name.size() - open - 2);
                const auto word = [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '$'; };
                int32_t value = 0;
                const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), value);
                if (parsed.ec == std::errc{} && parsed.ptr == digits.data() + digits.size() &&
                    ((generate && sm.node->get_field_bool("VpiArrayMember")) || std::all_of(base.begin(), base.end(), word))) {
                    name = base;
                    index = digits;
                    indexed = true;
                }
            }
            o += "    auto* " + names[i] + " = d.scope(" + vpi_text(name) + ", " + vpi_text(generate ? std::string() : vpi_def(sm.node->def_name().empty() ? sm.def : sm.node->def_name())) + ", " +
                 (sm.parent < 0 ? "nullptr" : names[static_cast<size_t>(sm.parent)]) + ", vsim_vpi::Scope::Is::" + (sm.pkg ? "Package" : generate ? "Generate" : "Module") + ", " +
                 std::to_string(sm.timeunit) + ", " + std::to_string(sm.timeprec) + (indexed ? ", true, " + index : "") + ");\n    (void)" + names[i] + ";\n";
            o += contents[i];
        }
        return o + "    d.finish();\n  }\n" + host_names(cls);
    }
