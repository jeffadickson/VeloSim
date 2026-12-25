// The signals an item reads or writes. Where only constant bits of a signal are
// touched, the ranges are kept too, so that an item writing bit 0 of a bus does
// not count as feeding an item that reads bit 5. Any other access takes the whole signal.
class Access : public std::set<int> {
public:
    using Base = std::set<int>;

    std::pair<iterator, bool> insert(int id) {
        bits_.erase(id);
        counted_.erase(id);
        return Base::insert(id);
    }
    template <class It>
    void insert(It first, It last) {
        for (; first != last; ++first) insert(*first);
    }
    void merge(Access& other) {
        for (int id : other) join(other, id, id);
    }
    void insert_bits(int id, int64_t lo, int64_t w) {
        if (Base::insert(id).second) bits_[id];
        const auto known = bits_.find(id);
        if (known == bits_.end()) return; // the whole signal already
        const std::pair<int64_t, int64_t> range{lo, lo + w};
        if (std::find(known->second.begin(), known->second.end(), range) == known->second.end()) known->second.push_back(range);
    }
    // Adds what OTHER does with signal FROM to signal TO.
    void join(const Access& other, int from, int to) {
        const auto known = other.bits_.find(from);
        if (known == other.bits_.end()) { insert(to); return; }
        for (const auto& [lo, hi] : known->second) insert_bits(to, lo, hi - lo);
        if (other.counted_.contains(from) && bits_.contains(to)) counted_.insert(to);
    }
    iterator erase(const_iterator at) {
        bits_.erase(*at);
        counted_.erase(*at);
        return Base::erase(at);
    }
    size_t erase(int id) {
        bits_.erase(id);
        counted_.erase(id);
        return Base::erase(id);
    }
    // The positions of some of these bits depend on the counter of a loop.
    void note_counted(int id) { if (bits_.contains(id)) counted_.insert(id); }
    bool counted(int id) const { return counted_.contains(id); }
    void clear() {
        counted_.clear();
        bits_.clear();
        Base::clear();
    }
    // Whether both touch a common bit of a signal that both contain.
    bool overlaps(const Access& other, int id) const {
        const auto a = bits_.find(id), b = other.bits_.find(id);
        const auto any = [](const auto& ranges) { return std::ranges::any_of(ranges, [](const auto& r) { return r.first < r.second; }); }; // Some are only named.
        if (a == bits_.end()) return b == other.bits_.end() || any(b->second);
        if (b == other.bits_.end()) return any(a->second);
        for (const auto& [alo, ahi] : a->second)
            for (const auto& [blo, bhi] : b->second)
                if (alo < bhi && blo < ahi) return true;
        return false;
    }
    // The bits touched of a signal, or null if it is used whole.
    const std::vector<std::pair<int64_t, int64_t>>* ranges(int id) const {
        const auto known = bits_.find(id);
        return known == bits_.end() ? nullptr : &known->second;
    }

private:
    std::set<int> counted_;
    std::map<int, std::vector<std::pair<int64_t, int64_t>>> bits_; // no entry for a signal that is used whole
};

// The value of a generated index expression made of literals, casts, vsim_sext, masks, sums,
// differences and products. Nothing if it reads a variable or uses anything else.
class ConstantIndex {
public:
    using Values = std::unordered_map<std::string_view, int64_t>; // of loop counters
    explicit ConstantIndex(std::string_view text, const Values* values = nullptr) : s_(text), values_(values) {}
    std::optional<int64_t> value() {
        const auto v = expression();
        blanks();
        return v && s_.empty() ? v : std::nullopt;
    }

private:
    std::string_view s_;
    const Values* values_;
    void blanks() { while (!s_.empty() && s_.front() == ' ') s_.remove_prefix(1); }
    bool take(std::string_view word) {
        blanks();
        if (!s_.starts_with(word)) return false;
        s_.remove_prefix(word.size());
        return true;
    }
    // Generated expressions put parentheses around every operation, so one operator
    // follows an operand at each level, or several of the same precedence.
    std::optional<int64_t> expression() {
        auto a = operand();
        for (std::optional<char> first; a;) {
            blanks();
            const char op = s_.empty() ? '\0' : s_.front();
            if (op != '+' && op != '-' && op != '*' && op != '&') return a;
            if (first && (*first != op) && !((*first == '+' || *first == '-') && (op == '+' || op == '-'))) return std::nullopt;
            first = op;
            s_.remove_prefix(1);
            if (!s_.empty() && s_.front() == op) return std::nullopt;
            const auto b = operand();
            if (!b) return std::nullopt;
            const auto x = static_cast<uint64_t>(*a), y = static_cast<uint64_t>(*b);
            a = static_cast<int64_t>(op == '+' ? x + y : op == '-' ? x - y : op == '*' ? x * y : x & y);
        }
        return a;
    }
    std::optional<int64_t> operand() {
        if (take("-")) {
            const auto v = operand();
            return v ? std::optional<int64_t>(static_cast<int64_t>(0ULL - static_cast<uint64_t>(*v))) : v;
        }
        if (take("(")) return closed(expression());
        if (take("static_cast<int64_t>(") || take("static_cast<uint64_t>(")) return closed(expression());
        if (take("static_cast<int32_t>(")) return narrow(closed(expression()), [](int64_t v) { return static_cast<int64_t>(static_cast<int32_t>(v)); });
        if (take("static_cast<uint32_t>(")) return narrow(closed(expression()), [](int64_t v) { return static_cast<int64_t>(static_cast<uint32_t>(v)); });
        if (take("vsim_sext(")) {
            const auto v = expression();
            if (!v || !take(",")) return std::nullopt;
            const auto w = closed(expression());
            if (!w || *w < 1 || *w > 64) return std::nullopt;
            const unsigned up = 64u - static_cast<unsigned>(*w);
            return static_cast<int64_t>(static_cast<uint64_t>(*v) << up) >> up;
        }
        blanks();
        if (values_ && s_.starts_with("int64_t{")) {
            s_.remove_prefix(8);
            const auto v = expression();
            return v && take("}") ? v : std::nullopt;
        }
        if (values_ && s_.starts_with("_i")) {
            size_t n = 2;
            while (n < s_.size() && std::isdigit(static_cast<unsigned char>(s_[n]))) ++n;
            const auto counter = values_->find(s_.substr(0, n));
            if (counter == values_->end()) return std::nullopt;
            s_.remove_prefix(n);
            return counter->second;
        }
        if (s_.empty() || !std::isdigit(static_cast<unsigned char>(s_.front()))) return std::nullopt;
        const bool hex = s_.starts_with("0x");
        if (hex) s_.remove_prefix(2);
        uint64_t v = 0;
        const auto [end, error] = std::from_chars(s_.data(), s_.data() + s_.size(), v, hex ? 16 : 10);
        if (error != std::errc{}) return std::nullopt;
        s_.remove_prefix(static_cast<size_t>(end - s_.data()));
        while (!s_.empty() && (s_.front() == 'U' || s_.front() == 'L')) s_.remove_prefix(1);
        return static_cast<int64_t>(v);
    }
    std::optional<int64_t> closed(std::optional<int64_t> v) { return v && take(")") ? v : std::nullopt; }
    template <class F>
    static std::optional<int64_t> narrow(std::optional<int64_t> v, F f) { return v ? std::optional<int64_t>(f(*v)) : v; }
};

std::optional<int64_t> constant_index(const std::string& text) { return ConstantIndex(text).value(); }
