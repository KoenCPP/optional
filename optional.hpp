// std::optional from scratch: room for one T plus a bool that says whether a
// T is alive in that room. The class starts and ends that T's lifetime by hand.
//
//   optional<double>:  | value_ (8) | has_value_ (1) | padding (7) |
#pragma once

#include <cassert>
#include <exception>
#include <memory>
#include <type_traits>
#include <utility>

namespace koen {

// A tag type: stores nothing, only picks an overload. The int parameter keeps
// `opt = {};` unambiguous: {} can never become a nullopt_t.
struct nullopt_t {
    explicit constexpr nullopt_t(int) noexcept {}
};
inline constexpr nullopt_t nullopt{0};

class bad_optional_access : public std::exception {
public:
    const char* what() const noexcept override { return "bad optional access"; }
};

template <typename T>
class optional {
public:
    optional() noexcept {}                                // no T is constructed
    optional(nullopt_t) noexcept {}

    optional(const T& value) { construct(value); }
    optional(T&& value)      { construct(std::move(value)); }

    optional(const optional& other) {
        if (other.has_value_) construct(other.value_);
    }

    // std::vector checks this noexcept before it dares to move elements while growing.
    optional(optional&& other) noexcept(std::is_nothrow_move_constructible_v<T>) {
        if (other.has_value_) construct(std::move(other.value_));
    }

    ~optional() { reset(); }                              // the union does not destroy value_ for us

    // Four cases: full<-full assigns, empty<-full constructs, any<-empty destroys.
    // Assigning to a T that is not alive would be UB, so the first two stay separate.
    optional& operator=(const optional& other) {
        if (has_value_ && other.has_value_) value_ = other.value_;
        else if (other.has_value_)          construct(other.value_);
        else                                reset();
        return *this;
    }

    optional& operator=(optional&& other) noexcept(
        std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>) {
        if (has_value_ && other.has_value_) value_ = std::move(other.value_);
        else if (other.has_value_)          construct(std::move(other.value_));
        else                                reset();
        return *this;
    }

    optional& operator=(nullopt_t) noexcept {
        reset();
        return *this;
    }

    template <typename... Args>
    T& emplace(Args&&... args) {
        reset();
        construct(std::forward<Args>(args)...);
        return value_;
    }

    void reset() noexcept {
        if (has_value_) {
            std::destroy_at(std::addressof(value_));
            has_value_ = false;
        }
    }

    bool has_value() const noexcept { return has_value_; }
    explicit operator bool() const noexcept { return has_value_; }

    // Unchecked, UB when empty in std; the asserts catch that in debug builds.
    T&       operator*()        { assert(has_value_); return value_; }
    const T& operator*()  const { assert(has_value_); return value_; }
    T*       operator->()       { assert(has_value_); return std::addressof(value_); }
    const T* operator->() const { assert(has_value_); return std::addressof(value_); }

    T& value() {
        if (!has_value_) throw bad_optional_access{};
        return value_;
    }
    const T& value() const {
        if (!has_value_) throw bad_optional_access{};
        return value_;
    }

    // By value: a reference could dangle if the fallback is a temporary.
    T value_or(T fallback) const {
        if (has_value_) return value_;
        return fallback;
    }

    friend bool operator==(const optional& a, const optional& b) {
        if (a.has_value_ != b.has_value_) return false;
        if (!a.has_value_) return true;
        return a.value_ == b.value_;
    }

    friend bool operator==(const optional& a, nullopt_t) noexcept { return !a.has_value_; }

private:
    template <typename... Args>
    void construct(Args&&... args) {
        std::construct_at(std::addressof(value_), std::forward<Args>(args)...);
        has_value_ = true;                                // only after the constructor finished: if it throws we stay empty
    }

    // A union reserves bytes of the right size and alignment but constructs and
    // destroys nothing: "keep room for one T, I decide when a T is alive in it".
    union {
        T value_;
    };
    bool has_value_ = false;
};

} // namespace koen
