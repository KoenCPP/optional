// Tests for koen::optional. Tracer logs every special member call, which makes
// object lifetimes visible; Bomb throws on copy to test exception safety.
#include "optional.hpp"

#undef NDEBUG                           // the asserts are the tests, keep them in Release too
#include <cassert>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct Tracer {
    static inline std::string log;
    std::string name;

    Tracer(std::string n) : name(std::move(n)) { log += "ctor(" + name + ") "; }
    Tracer(const Tracer& o) : name(o.name)     { log += "copy(" + name + ") "; }
    Tracer(Tracer&& o) noexcept : name(o.name) { log += "move(" + name + ") "; }
    Tracer& operator=(const Tracer& o) { name = o.name; log += "copy=(" + name + ") "; return *this; }
    Tracer& operator=(Tracer&& o) noexcept { name = o.name; log += "move=(" + name + ") "; return *this; }
    ~Tracer() { log += "dtor(" + name + ") "; }
};

// Throws on copy while armed. The flag is set at run time so the optimiser
// cannot prove the throw unconditional and warn about unreachable code after it.
struct Bomb {
    static inline bool armed = false;
    Bomb() = default;
    Bomb(const Bomb&) { if (armed) throw std::runtime_error("boom"); }
    Bomb& operator=(const Bomb&) = default;
};

static koen::optional<std::size_t> find_first_negative(const std::vector<double>& v)
{
    for (std::size_t i = 0; i < v.size(); ++i)
        if (v[i] < 0.0) return i;
    return koen::nullopt;
}

static void test_empty_constructs_nothing()
{
    Tracer::log.clear();
    {
        koen::optional<Tracer> a;
        assert(!a.has_value());
        assert(!a);
        assert(a == koen::nullopt);
    }
    assert(Tracer::log.empty());
}

static void test_emplace_and_destructor()
{
    Tracer::log.clear();
    {
        koen::optional<Tracer> a;
        a.emplace("A");
        assert(a.has_value());
        assert(a->name == "A");
        assert((*a).name == "A");
    }
    assert(Tracer::log == "ctor(A) dtor(A) ");
}

static void test_copy_constructor()
{
    Tracer::log.clear();
    {
        koen::optional<Tracer> a;
        a.emplace("A");
        koen::optional<Tracer> b = a;
        assert(b->name == "A");

        koen::optional<Tracer> c;
        koen::optional<Tracer> d = c;                     // copy of an empty optional: nothing happens
        assert(!d);
    }
    assert(Tracer::log == "ctor(A) copy(A) dtor(A) dtor(A) ");
}

static void test_assignment_four_cases()
{
    koen::optional<Tracer> full_a, full_b, empty_1, empty_2;
    full_a.emplace("A");
    full_b.emplace("B");

    Tracer::log.clear();
    full_a = full_b;                                      // full <- full: copy assignment
    assert(Tracer::log == "copy=(B) ");

    Tracer::log.clear();
    empty_1 = full_b;                                     // empty <- full: copy constructor
    assert(Tracer::log == "copy(B) ");

    Tracer::log.clear();
    full_a = empty_2;                                     // full <- empty: destructor
    assert(Tracer::log == "dtor(B) ");
    assert(!full_a);

    Tracer::log.clear();
    full_a = empty_2;                                     // empty <- empty: nothing
    assert(Tracer::log.empty());

    Tracer::log.clear();
    full_b = koen::nullopt;
    assert(Tracer::log == "dtor(B) ");

    empty_1 = {};
    assert(!empty_1);
}

static void test_move_constructor()
{
    Tracer::log.clear();
    koen::optional<Tracer> a;
    a.emplace("A");
    koen::optional<Tracer> b = std::move(a);
    assert(Tracer::log == "ctor(A) move(A) ");
    assert(b->name == "A");
    assert(a.has_value());                                // moved-from, but still full, like std::optional
}

static void test_value_and_value_or()
{
    koen::optional<int> empty;
    koen::optional<int> seven = 7;

    assert(seven.value() == 7);
    assert(seven.value_or(0) == 7);
    assert(empty.value_or(42) == 42);

    bool threw = false;
    try {
        (void)empty.value();
    } catch (const koen::bad_optional_access&) {
        threw = true;
    }
    assert(threw);
}

static void test_comparison()
{
    koen::optional<int> a = 3, b = 3, c = 4, empty;
    assert(a == b);
    assert(a != c);
    assert(a != empty);
    assert(empty == koen::nullopt);
    assert(a == 3);                                       // 3 converts to optional<int> first
}

static void test_exception_leaves_optional_empty()
{
    koen::optional<Bomb> source;
    source.emplace();
    koen::optional<Bomb> target;

    Bomb::armed = true;
    bool threw = false;
    try {
        target = source;                                  // empty <- full: Bomb's copy constructor throws
    } catch (const std::runtime_error&) {
        threw = true;
    }
    assert(threw);
    assert(!target.has_value());
}

static void test_typical_use()
{
    const std::vector<double> with_negative{1.0, 2.5, -3.0, 4.0};
    const std::vector<double> all_positive{1.0, 2.0};

    auto hit = find_first_negative(with_negative);
    assert(hit.has_value() && *hit == 2);

    auto miss = find_first_negative(all_positive);
    assert(!miss);
}

static void test_size()
{
    // The bool takes 1 byte, then the object is padded up to T's alignment.
    static_assert(sizeof(koen::optional<char>)   == sizeof(char)   + alignof(char));
    static_assert(sizeof(koen::optional<int>)    == sizeof(int)    + alignof(int));
    static_assert(sizeof(koen::optional<double>) == sizeof(double) + alignof(double));
}

int main()
{
    test_empty_constructs_nothing();
    test_emplace_and_destructor();
    test_copy_constructor();
    test_assignment_four_cases();
    test_move_constructor();
    test_value_and_value_or();
    test_comparison();
    test_exception_leaves_optional_empty();
    test_typical_use();
    test_size();
    std::cout << "All tests passed.\n";
}
