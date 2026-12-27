#pragma once
// Result<T, E> of RailwayForge: https://github.com/jeffadickson/RailwayForge, ports/cpp26, commit 13cd00e, MIT License,
// Copyright (c) 2026 Jeff Dickson. Written by external/RailwayForge/flatten.py. Don't change it here.
// It is the same code as one file, in a namespace of its own, because the program around a model may use another version.
// A deleted function gives its reason, and std::expected is there, only with compilers that know them.
#ifndef VSIM_RAILWAY
#define VSIM_RAILWAY
#include <any>
#include <compare>
#include <concepts>
#include <cstddef>
#include <exception>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <variant>
#include <vector>

#if defined(__cpp_deleted_function)
#define VSIM_DELETED(reason) delete(reason)
#else
#define VSIM_DELETED(reason) delete
#endif
#define railwayforge vsim_railway

namespace railwayforge {

template <typename E>
class ContextualError;

namespace detail {

template <typename X>
struct is_contextual_error : std::false_type {};

template <typename E>
struct is_contextual_error<ContextualError<E>> : std::true_type {};

template <typename X>
inline constexpr bool is_contextual_error_v = is_contextual_error<std::remove_cvref_t<X>>::value;

template <typename E>
[[nodiscard]] inline std::string format_cause_summary(const E& cause) {
    if constexpr (requires {
                      { cause.code() } -> std::convertible_to<std::string_view>;
                      { cause.message() } -> std::convertible_to<std::string_view>;
                  }) {
        std::string out;
        out.push_back('[');
        out += std::string_view(cause.code());
        out += "] ";
        out += std::string_view(cause.message());
        return out;
    } else if constexpr (std::convertible_to<const E&, std::string_view>) {
        return std::string(std::string_view(cause));
    } else if constexpr (requires(std::ostringstream& os, const E& v) { os << v; }) {
        std::ostringstream os;
        os << cause;
        return os.str();
    } else if constexpr (std::is_enum_v<E>) {
        return std::to_string(std::to_underlying(cause));
    } else {
        return typeid(E).name();
    }
}

} // namespace detail

/// Structured key-value diagnostic metadata attached to an ErrorContextFrame.
struct ErrorMetadata final {
    std::string key;
    std::string value;

    friend bool operator==(const ErrorMetadata&, const ErrorMetadata&) = default;
};

/// Immutable context frame attached as an error bubbles up through subsystem or ETL layers.
struct ErrorContextFrame final {
    std::string context;
    std::vector<ErrorMetadata> metadata{};
    std::shared_ptr<const ErrorContextFrame> next{};
    std::any inner_cause{};
    std::string inner_cause_summary{};

    [[nodiscard]] std::string format_frame() const {
        if (metadata.empty()) {
            return context;
        }
        std::string out = context;
        out += " [";
        for (std::size_t i = 0; i < metadata.size(); ++i) {
            if (i > 0) out += ", ";
            out += metadata[i].key;
            out.push_back('=');
            out += metadata[i].value;
        }
        out.push_back(']');
        return out;
    }
};

/// Orthogonal contextual error wrapper pairing a strongly-typed E cause with an immutable
/// breadcrumb trail of ErrorContextFrames and optional preserved inner causes.
///
/// Unwrapped errors (ContextualError(cause)) allocate zero heap memory (head_ == nullptr),
/// while callers retain full static typing on cause() and Go-style inspection via
/// try_find_cause<C>() and has_cause(expected).
template <typename E>
class ContextualError final {
    static_assert(!detail::is_contextual_error_v<E>,
        "Nested ContextualError<ContextualError<E>> is prohibited; call wrap(...) to append a context frame.");

    E cause_;
    std::shared_ptr<const ErrorContextFrame> head_{};

    ContextualError(E cause, std::shared_ptr<const ErrorContextFrame> head)
        : cause_(std::move(cause)), head_(std::move(head)) {}

    template <typename OtherE>
    friend class ContextualError;

public:
    using cause_type = E;

    ContextualError() = VSIM_DELETED("ContextualError<E> must be constructed from a typed cause");

    /// Implicitly lifts a bare cause E into an unwrapped ContextualError<E> (zero heap allocation).
    constexpr ContextualError(E cause) noexcept(std::is_nothrow_move_constructible_v<E>)
        : cause_(std::move(cause)), head_(nullptr) {}

    ContextualError(E cause, std::string context, std::vector<ErrorMetadata> metadata = {})
        : cause_(std::move(cause))
        , head_(std::make_shared<const ErrorContextFrame>(ErrorContextFrame{
              .context = std::move(context),
              .metadata = std::move(metadata),
              .next = nullptr,
              .inner_cause = {},
              .inner_cause_summary = {},
          })) {}

    [[nodiscard]] constexpr const E& cause() const& noexcept { return cause_; }
    [[nodiscard]] constexpr E&& cause() && noexcept { return std::move(cause_); }

    /// Forwards machine-readable error codes (e.g., ForgeError::code()) for low-cardinality telemetry.
    [[nodiscard]] constexpr std::string_view code() const noexcept
        requires requires(const E& e) {
            { e.code() } -> std::convertible_to<std::string_view>;
        }
    {
        return cause_.code();
    }

    [[nodiscard]] bool has_context() const noexcept { return head_ != nullptr; }

    [[nodiscard]] std::size_t context_depth() const noexcept {
        std::size_t depth = 0;
        for (const auto* cur = head_.get(); cur != nullptr; cur = cur->next.get()) {
            ++depth;
        }
        return depth;
    }

    /// Returns pointers to attached context frames ordered outermost -> innermost.
    [[nodiscard]] std::vector<const ErrorContextFrame*> frames() const {
        std::vector<const ErrorContextFrame*> out;
        out.reserve(context_depth());
        for (const auto* cur = head_.get(); cur != nullptr; cur = cur->next.get()) {
            out.push_back(cur);
        }
        return out;
    }

    /// Prepends an outer context frame while preserving the strongly-typed cause E.
    [[nodiscard]] ContextualError<E> wrap(std::string context, std::vector<ErrorMetadata> metadata = {}) const& {
        auto frame = std::make_shared<const ErrorContextFrame>(ErrorContextFrame{
            .context = std::move(context),
            .metadata = std::move(metadata),
            .next = head_,
            .inner_cause = {},
            .inner_cause_summary = {},
        });
        return ContextualError<E>(cause_, std::move(frame));
    }

    [[nodiscard]] ContextualError<E> wrap(std::string context, std::vector<ErrorMetadata> metadata = {}) && {
        auto frame = std::make_shared<const ErrorContextFrame>(ErrorContextFrame{
            .context = std::move(context),
            .metadata = std::move(metadata),
            .next = std::move(head_),
            .inner_cause = {},
            .inner_cause_summary = {},
        });
        return ContextualError<E>(std::move(cause_), std::move(frame));
    }

    /// Translates to a higher-layer cause E2 while preserving the full context trail and prior cause E.
    template <typename E2>
    [[nodiscard]] ContextualError<std::remove_cvref_t<E2>> wrap_cause(
        E2&& outer_cause,
        std::string context,
        std::vector<ErrorMetadata> metadata = {}) const&
    {
        using CleanE2 = std::remove_cvref_t<E2>;
        auto summary = detail::format_cause_summary(cause_);
        auto frame = std::make_shared<const ErrorContextFrame>(ErrorContextFrame{
            .context = std::move(context),
            .metadata = std::move(metadata),
            .next = head_,
            .inner_cause = std::any(cause_),
            .inner_cause_summary = std::move(summary),
        });
        return ContextualError<CleanE2>(std::forward<E2>(outer_cause), std::move(frame));
    }

    template <typename E2>
    [[nodiscard]] ContextualError<std::remove_cvref_t<E2>> wrap_cause(
        E2&& outer_cause,
        std::string context,
        std::vector<ErrorMetadata> metadata = {}) &&
    {
        using CleanE2 = std::remove_cvref_t<E2>;
        auto summary = detail::format_cause_summary(cause_);
        auto frame = std::make_shared<const ErrorContextFrame>(ErrorContextFrame{
            .context = std::move(context),
            .metadata = std::move(metadata),
            .next = std::move(head_),
            .inner_cause = std::any(std::move(cause_)),
            .inner_cause_summary = std::move(summary),
        });
        return ContextualError<CleanE2>(std::forward<E2>(outer_cause), std::move(frame));
    }

    /// Finds the outermost cause in the chain matching CauseT (Go errors.As equivalent).
    template <typename CauseT>
    [[nodiscard]] const CauseT* try_find_cause() const noexcept {
        if constexpr (std::same_as<std::remove_cvref_t<CauseT>, E>) {
            return &cause_;
        }
        for (const auto* cur = head_.get(); cur != nullptr; cur = cur->next.get()) {
            if (const auto* found = std::any_cast<CauseT>(&cur->inner_cause)) {
                return found;
            }
        }
        return nullptr;
    }

    /// Finds the deepest (root) cause in the chain matching CauseT.
    template <typename CauseT>
    [[nodiscard]] const CauseT* try_find_root_cause() const noexcept {
        const CauseT* found = nullptr;
        if constexpr (std::same_as<std::remove_cvref_t<CauseT>, E>) {
            found = &cause_;
        }
        for (const auto* cur = head_.get(); cur != nullptr; cur = cur->next.get()) {
            if (const auto* inner = std::any_cast<CauseT>(&cur->inner_cause)) {
                found = inner;
            }
        }
        return found;
    }

    /// Returns true when the immediate cause or any preserved inner cause equals expected (Go errors.Is equivalent).
    template <typename CauseT>
    [[nodiscard]] bool has_cause(const CauseT& expected) const {
        if constexpr (std::same_as<std::remove_cvref_t<CauseT>, E>) {
            if (cause_ == expected) {
                return true;
            }
        }
        for (const auto* cur = head_.get(); cur != nullptr; cur = cur->next.get()) {
            if (const auto* inner = std::any_cast<CauseT>(&cur->inner_cause)) {
                if (*inner == expected) {
                    return true;
                }
            }
        }
        return false;
    }

    /// Formats only the context breadcrumb trail from outermost to innermost.
    [[nodiscard]] std::string format_context_trail(std::string_view separator = " -> ") const {
        if (!head_) {
            return {};
        }
        std::string out;
        bool first = true;
        for (const auto* cur = head_.get(); cur != nullptr; cur = cur->next.get()) {
            if (!first) {
                out += separator;
            }
            first = false;
            out += cur->format_frame();
        }
        return out;
    }

    /// Formats the full diagnostic chain from outermost context to typed cause and any inner causes.
    [[nodiscard]] std::string format_chain(std::string_view separator = ": ") const {
        std::string out;
        for (const auto* cur = head_.get(); cur != nullptr; cur = cur->next.get()) {
            out += cur->format_frame();
            out += separator;
        }
        out += detail::format_cause_summary(cause_);

        bool has_inner = false;
        for (const auto* cur = head_.get(); cur != nullptr; cur = cur->next.get()) {
            if (!cur->inner_cause.has_value()) {
                continue;
            }
            if (!has_inner) {
                out += " (caused by: ";
                has_inner = true;
            } else {
                out += " -> ";
            }
            out += cur->inner_cause_summary;
        }
        if (has_inner) {
            out.push_back(')');
        }
        return out;
    }

    friend bool operator==(const ContextualError& a, const ContextualError& b)
        requires std::equality_comparable<E>
    {
        if (!(a.cause_ == b.cause_)) {
            return false;
        }
        const auto* fa = a.head_.get();
        const auto* fb = b.head_.get();
        while (fa != nullptr && fb != nullptr) {
            if (fa == fb) {
                return true;
            }
            if (fa->context != fb->context ||
                fa->metadata != fb->metadata ||
                fa->inner_cause.type() != fb->inner_cause.type() ||
                fa->inner_cause_summary != fb->inner_cause_summary) {
                return false;
            }
            fa = fa->next.get();
            fb = fb->next.get();
        }
        return fa == nullptr && fb == nullptr;
    }
};

} // namespace railwayforge

namespace railwayforge {

/// Zero-size unit payload equivalent to void for Result<Unit, E>.
struct Unit {
    constexpr auto operator<=>(const Unit&) const noexcept = default;
    constexpr bool operator==(const Unit&) const noexcept = default;
};

inline constexpr Unit unit{};

} // namespace railwayforge

template <>
struct std::hash<railwayforge::Unit> {
    constexpr std::size_t operator()(railwayforge::Unit) const noexcept {
        return 0;
    }
};

namespace railwayforge {

template <typename T, typename E>
class Result;

namespace detail {

template <typename X>
struct is_result : std::false_type {};

template <typename T, typename E>
struct is_result<Result<T, E>> : std::true_type {};

template <typename X>
inline constexpr bool is_result_v = is_result<std::remove_cvref_t<X>>::value;

} // namespace detail

/// Zero-heap, constexpr discriminated union Result<T, E> with C++26 deducing-this combinators
/// and deleted default construction (RF0002 compile-time enforcement).
template <typename T, typename E>
class [[nodiscard("Result<T, E> must be inspected or transformed (RF0001)")]] Result {
    static_assert(!std::same_as<std::remove_cvref_t<T>, std::remove_cvref_t<E>>,
        "Result<T, E> prohibits identical T and E types (RF0003); use a distinct wrapper or different error type.");

    std::variant<T, E> storage_;

    struct ok_tag_t {};
    struct err_tag_t {};

    template <typename... Args>
    constexpr explicit Result(ok_tag_t, Args&&... args)
        : storage_(std::in_place_index<0>, std::forward<Args>(args)...) {}

    template <typename... Args>
    constexpr explicit Result(err_tag_t, Args&&... args)
        : storage_(std::in_place_index<1>, std::forward<Args>(args)...) {}

public:
    using value_type = T;
    using error_type = E;

    /// Deleted default constructor with C++26 diagnostic reason (prevents uninitialized state).
    Result() = VSIM_DELETED("Result<T, E> cannot be default-constructed; use Result::ok(...) or Result::err(...)");

    Result(const Result&) = default;
    Result(Result&&) noexcept(std::is_nothrow_move_constructible_v<std::variant<T, E>>) = default;
    Result& operator=(const Result&) = default;
    Result& operator=(Result&&) noexcept(std::is_nothrow_move_assignable_v<std::variant<T, E>>) = default;

    template <typename... Args>
        requires std::constructible_from<T, Args...>
    [[nodiscard]] static constexpr Result ok(Args&&... args) {
        return Result(ok_tag_t{}, std::forward<Args>(args)...);
    }

    template <typename... Args>
        requires std::constructible_from<E, Args...>
    [[nodiscard]] static constexpr Result err(Args&&... args) {
        return Result(err_tag_t{}, std::forward<Args>(args)...);
    }

#ifdef __cpp_lib_expected
    [[nodiscard]] static constexpr Result from_expected(std::expected<T, E> exp)
        requires (!std::same_as<T, void>)
    {
        if (exp.has_value()) {
            return Result::ok(std::move(*exp));
        }
        return Result::err(std::move(exp.error()));
    }
#endif

    [[nodiscard]] constexpr bool is_ok() const noexcept { return storage_.index() == 0; }
    [[nodiscard]] constexpr bool is_err() const noexcept { return storage_.index() == 1; }
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return is_ok(); }

    [[nodiscard]] constexpr const T& value() const& {
        if (!is_ok()) throw std::logic_error("Called value() on an error Result");
        return std::get<0>(storage_);
    }

    [[nodiscard]] constexpr T&& value() && {
        if (!is_ok()) throw std::logic_error("Called value() on an error Result");
        return std::get<0>(std::move(storage_));
    }

    [[nodiscard]] constexpr const E& error() const& {
        if (!is_err()) throw std::logic_error("Called error() on an ok Result");
        return std::get<1>(storage_);
    }

    [[nodiscard]] constexpr E&& error() && {
        if (!is_err()) throw std::logic_error("Called error() on an ok Result");
        return std::get<1>(std::move(storage_));
    }

    [[nodiscard]] constexpr const T* try_ok() const noexcept {
        return std::get_if<0>(&storage_);
    }

    [[nodiscard]] constexpr const E* try_error() const noexcept {
        return std::get_if<1>(&storage_);
    }

#ifdef __cpp_lib_expected
    [[nodiscard]] constexpr std::expected<T, E> to_expected(this auto&& self) {
        using Self = decltype(self);
        if (self.is_ok()) {
            return std::expected<T, E>(std::in_place, std::get<0>(std::forward<Self>(self).storage_));
        }
        return std::expected<T, E>(std::unexpect, std::get<1>(std::forward<Self>(self).storage_));
    }
#endif

    template <typename Self, typename OnOk, typename OnErr>
    constexpr decltype(auto) match(this Self&& self, OnOk&& on_ok, OnErr&& on_err) {
        if (self.is_ok()) {
            return std::invoke(std::forward<OnOk>(on_ok), std::get<0>(std::forward<Self>(self).storage_));
        }
        return std::invoke(std::forward<OnErr>(on_err), std::get<1>(std::forward<Self>(self).storage_));
    }

    template <typename Self, typename OnOk, typename OnErr>
    constexpr void switch_on(this Self&& self, OnOk&& on_ok, OnErr&& on_err) {
        if (self.is_ok()) {
            std::invoke(std::forward<OnOk>(on_ok), std::get<0>(std::forward<Self>(self).storage_));
        } else {
            std::invoke(std::forward<OnErr>(on_err), std::get<1>(std::forward<Self>(self).storage_));
        }
    }

    template <typename Self, typename F>
    [[nodiscard]] constexpr auto map(this Self&& self, F&& f) {
        using U = std::remove_cvref_t<std::invoke_result_t<F, decltype(std::get<0>(std::forward<Self>(self).storage_))>>;
        if (self.is_ok()) {
            return Result<U, E>::ok(std::invoke(std::forward<F>(f), std::get<0>(std::forward<Self>(self).storage_)));
        }
        return Result<U, E>::err(std::get<1>(std::forward<Self>(self).storage_));
    }

    template <typename Self, typename F>
    [[nodiscard]] constexpr auto map_error(this Self&& self, F&& f) {
        using E2 = std::remove_cvref_t<std::invoke_result_t<F, decltype(std::get<1>(std::forward<Self>(self).storage_))>>;
        if (self.is_ok()) {
            return Result<T, E2>::ok(std::get<0>(std::forward<Self>(self).storage_));
        }
        return Result<T, E2>::err(std::invoke(std::forward<F>(f), std::get<1>(std::forward<Self>(self).storage_)));
    }

    template <typename Self, typename F>
    [[nodiscard]] constexpr auto bind(this Self&& self, F&& f) {
        using R2 = std::remove_cvref_t<std::invoke_result_t<F, decltype(std::get<0>(std::forward<Self>(self).storage_))>>;
        static_assert(detail::is_result_v<R2>, "bind callback must return railwayforge::Result<U, E>");
        static_assert(std::same_as<typename R2::error_type, E>, "bind callback must preserve error type E");
        if (self.is_ok()) {
            return std::invoke(std::forward<F>(f), std::get<0>(std::forward<Self>(self).storage_));
        }
        return R2::err(std::get<1>(std::forward<Self>(self).storage_));
    }

    template <typename Self, typename F>
    [[nodiscard]] constexpr auto and_then(this Self&& self, F&& f) {
        return std::forward<Self>(self).bind(std::forward<F>(f));
    }

    template <typename Self, typename Pred, typename MakeErr>
        requires (!std::invocable<MakeErr, decltype(std::get<0>(std::declval<Self&&>().storage_))>)
    [[nodiscard]] constexpr Result ensure(this Self&& self, Pred&& pred, MakeErr&& err_val) {
        if (!self.is_ok()) {
            return Result::err(std::get<1>(std::forward<Self>(self).storage_));
        }
        auto&& val_ref = std::get<0>(std::forward<Self>(self).storage_);
        if (std::invoke(std::forward<Pred>(pred), std::as_const(val_ref))) {
            return Result::ok(std::forward<decltype(val_ref)>(val_ref));
        }
        return Result::err(std::forward<MakeErr>(err_val));
    }

    template <typename Self, typename Pred, typename MakeErr>
        requires std::invocable<MakeErr, const T&>
    [[nodiscard]] constexpr Result ensure(this Self&& self, Pred&& pred, MakeErr&& make_err) {
        if (!self.is_ok()) {
            return Result::err(std::get<1>(std::forward<Self>(self).storage_));
        }
        auto&& val_ref = std::get<0>(std::forward<Self>(self).storage_);
        if (std::invoke(std::forward<Pred>(pred), std::as_const(val_ref))) {
            return Result::ok(std::forward<decltype(val_ref)>(val_ref));
        }
        return Result::err(std::invoke(std::forward<MakeErr>(make_err), std::as_const(val_ref)));
    }

    template <typename Self, typename F>
    constexpr auto tap(this Self&& self, F&& f) -> decltype(std::forward<Self>(self)) {
        if (self.is_ok()) {
            std::invoke(std::forward<F>(f), std::as_const(std::get<0>(self.storage_)));
        }
        return std::forward<Self>(self);
    }

    template <typename Self, typename F>
    constexpr auto tap_error(this Self&& self, F&& f) -> decltype(std::forward<Self>(self)) {
        if (self.is_err()) {
            std::invoke(std::forward<F>(f), std::as_const(std::get<1>(self.storage_)));
        }
        return std::forward<Self>(self);
    }

    template <typename Self, typename U>
        requires (!std::invocable<U, const E&> && std::convertible_to<U, T>)
    [[nodiscard]] constexpr T recover(this Self&& self, U&& fallback) {
        if (self.is_ok()) {
            return std::get<0>(std::forward<Self>(self).storage_);
        }
        return static_cast<T>(std::forward<U>(fallback));
    }

    template <typename Self, typename F>
        requires std::invocable<F, decltype(std::get<1>(std::declval<Self&&>().storage_))>
    [[nodiscard]] constexpr T recover(this Self&& self, F&& fallback_fn) {
        if (self.is_ok()) {
            return std::get<0>(std::forward<Self>(self).storage_);
        }
        return static_cast<T>(std::invoke(std::forward<F>(fallback_fn), std::get<1>(std::forward<Self>(self).storage_)));
    }

    template <typename Self, typename F>
    [[nodiscard]] constexpr auto or_else(this Self&& self, F&& recover_fn) {
        using R2 = std::remove_cvref_t<std::invoke_result_t<F, decltype(std::get<1>(std::forward<Self>(self).storage_))>>;
        static_assert(detail::is_result_v<R2>, "or_else callback must return railwayforge::Result<T, E2>");
        static_assert(std::same_as<typename R2::value_type, T>, "or_else callback must preserve value type T");
        if (self.is_ok()) {
            return R2::ok(std::get<0>(std::forward<Self>(self).storage_));
        }
        return std::invoke(std::forward<F>(recover_fn), std::get<1>(std::forward<Self>(self).storage_));
    }

    [[nodiscard]] constexpr Result<Unit, E> discard_value(this auto&& self) {
        using Self = decltype(self);
        if (self.is_ok()) {
            return Result<Unit, E>::ok(unit);
        }
        return Result<Unit, E>::err(std::get<1>(std::forward<Self>(self).storage_));
    }

    template <typename Self, typename ToEx>
    constexpr T or_throw(this Self&& self, ToEx&& to_exception) {
        if (self.is_ok()) {
            return std::get<0>(std::forward<Self>(self).storage_);
        }
        throw std::invoke(std::forward<ToEx>(to_exception), std::get<1>(std::forward<Self>(self).storage_));
    }

    /// Attaches an outer context frame on error. Lifts bare E into ContextualError<E>, or appends
    /// onto an existing ContextualError without double-wrapping.
    template <typename Self>
    [[nodiscard]] auto with_context(
        this Self&& self,
        std::string context,
        std::vector<ErrorMetadata> metadata = {})
    {
        if constexpr (detail::is_contextual_error_v<E>) {
            if (self.is_ok()) {
                return Result<T, E>::ok(std::get<0>(std::forward<Self>(self).storage_));
            }
            return Result<T, E>::err(
                std::get<1>(std::forward<Self>(self).storage_).wrap(std::move(context), std::move(metadata)));
        } else {
            if (self.is_ok()) {
                return Result<T, ContextualError<E>>::ok(std::get<0>(std::forward<Self>(self).storage_));
            }
            return Result<T, ContextualError<E>>::err(
                ContextualError<E>(std::get<1>(std::forward<Self>(self).storage_), std::move(context), std::move(metadata)));
        }
    }

    /// Lazily computes a context string only on error (zero formatting / zero allocations on Ok).
    template <typename Self, typename MakeCtx>
        requires std::invocable<MakeCtx>
    [[nodiscard]] auto with_context_lazy(this Self&& self, MakeCtx&& make_context) {
        if constexpr (detail::is_contextual_error_v<E>) {
            if (self.is_ok()) {
                return Result<T, E>::ok(std::get<0>(std::forward<Self>(self).storage_));
            }
            return Result<T, E>::err(
                std::get<1>(std::forward<Self>(self).storage_).wrap(std::string(std::invoke(std::forward<MakeCtx>(make_context)))));
        } else {
            if (self.is_ok()) {
                return Result<T, ContextualError<E>>::ok(std::get<0>(std::forward<Self>(self).storage_));
            }
            return Result<T, ContextualError<E>>::err(
                ContextualError<E>(std::get<1>(std::forward<Self>(self).storage_), std::string(std::invoke(std::forward<MakeCtx>(make_context)))));
        }
    }

    /// Translates the error into a higher-layer E2 while preserving the full prior trail and cause.
    template <typename Self, typename E2>
    [[nodiscard]] auto wrap_cause(
        this Self&& self,
        E2&& outer_cause,
        std::string context,
        std::vector<ErrorMetadata> metadata = {})
    {
        using CleanE2 = std::remove_cvref_t<E2>;
        if (self.is_ok()) {
            return Result<T, ContextualError<CleanE2>>::ok(std::get<0>(std::forward<Self>(self).storage_));
        }
        if constexpr (detail::is_contextual_error_v<E>) {
            return Result<T, ContextualError<CleanE2>>::err(
                std::get<1>(std::forward<Self>(self).storage_).wrap_cause(
                    std::forward<E2>(outer_cause), std::move(context), std::move(metadata)));
        } else {
            return Result<T, ContextualError<CleanE2>>::err(
                ContextualError<E>(std::get<1>(std::forward<Self>(self).storage_)).wrap_cause(
                    std::forward<E2>(outer_cause), std::move(context), std::move(metadata)));
        }
    }

    friend constexpr bool operator==(const Result& a, const Result& b)
        requires (std::equality_comparable<T> && std::equality_comparable<E>)
    {
        return a.storage_ == b.storage_;
    }
};

template <typename E>
using UnitResult = Result<Unit, E>;

template <typename E, typename T>
[[nodiscard]] constexpr Result<std::remove_cvref_t<T>, E> ok(T&& value) {
    return Result<std::remove_cvref_t<T>, E>::ok(std::forward<T>(value));
}

template <typename T, typename E>
[[nodiscard]] constexpr Result<T, std::remove_cvref_t<E>> err(E&& error) {
    return Result<T, std::remove_cvref_t<E>>::err(std::forward<E>(error));
}

template <typename E>
[[nodiscard]] constexpr UnitResult<E> ok_unit() {
    return UnitResult<E>::ok(unit);
}

template <typename E>
[[nodiscard]] constexpr UnitResult<std::remove_cvref_t<E>> err_unit(E&& error) {
    return UnitResult<std::remove_cvref_t<E>>::err(std::forward<E>(error));
}

template <typename T, typename MakeErr>
[[nodiscard]] constexpr auto from_condition(bool cond, T&& value, MakeErr&& on_false) {
    using CleanT = std::remove_cvref_t<T>;
    using E = std::remove_cvref_t<std::invoke_result_t<MakeErr>>;
    if (cond) {
        return Result<CleanT, E>::ok(std::forward<T>(value));
    }
    return Result<CleanT, E>::err(std::invoke(std::forward<MakeErr>(on_false)));
}

template <typename MakeErr>
[[nodiscard]] constexpr auto from_condition(bool cond, MakeErr&& on_false) {
    using E = std::remove_cvref_t<std::invoke_result_t<MakeErr>>;
    if (cond) {
        return UnitResult<E>::ok(unit);
    }
    return UnitResult<E>::err(std::invoke(std::forward<MakeErr>(on_false)));
}

template <typename T, typename MakeErr>
[[nodiscard]] constexpr auto from_optional(std::optional<T> opt, MakeErr&& on_empty) {
    using E = std::remove_cvref_t<std::invoke_result_t<MakeErr>>;
    if (opt.has_value()) {
        return Result<T, E>::ok(std::move(*opt));
    }
    return Result<T, E>::err(std::invoke(std::forward<MakeErr>(on_empty)));
}

template <typename Fn, typename MapEx>
[[nodiscard]] auto try_invoke(Fn&& fn, MapEx&& map_exception) {
    using Ret = std::invoke_result_t<Fn>;
    using E = std::remove_cvref_t<std::invoke_result_t<MapEx, std::exception_ptr>>;
    if constexpr (std::is_void_v<Ret>) {
        std::exception_ptr caught;
        try {
            std::invoke(std::forward<Fn>(fn));
            return UnitResult<E>::ok(unit);
        } catch (...) {
            caught = std::current_exception();
        }
        return UnitResult<E>::err(std::invoke(std::forward<MapEx>(map_exception), caught));
    } else {
        using CleanRet = std::remove_cvref_t<Ret>;
        std::exception_ptr caught;
        try {
            return Result<CleanRet, E>::ok(std::invoke(std::forward<Fn>(fn)));
        } catch (...) {
            caught = std::current_exception();
        }
        return Result<CleanRet, E>::err(std::invoke(std::forward<MapEx>(map_exception), caught));
    }
}

} // namespace railwayforge

#undef railwayforge
#undef VSIM_DELETED
#endif
