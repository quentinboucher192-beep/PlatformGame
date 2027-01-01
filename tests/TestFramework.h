#pragma once

// Minimal self-contained unit test framework (no external dependency).

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace cosmic::test {

struct TestCase {
    const char* name;
    std::function<void()> fn;
    bool sliced = false;  // TEST_SLICED: run by every process of --jobs, each taking its share of the items (mine())
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn, bool sliced = false) { registry().push_back({name, std::move(fn), sliced}); }
};

/// The share of a TEST_SLICED this process takes (--shard k/N): item i is its own when i % count == index. A whole run has 0/1.
struct Slice {
    int index = 0, count = 1;
};
inline Slice& slice() {
    static Slice s;
    return s;
}
inline bool mine(size_t i) { return static_cast<int>(i % static_cast<size_t>(slice().count)) == slice().index; }

struct Failure {
    std::string message;
};

inline int& checks() {
    static int c = 0;
    return c;
}

}  // namespace cosmic::test

#define COSMIC_CAT2(a, b) a##b
#define COSMIC_CAT(a, b) COSMIC_CAT2(a, b)
#define TEST_CASE(name)                                                                              \
    static void COSMIC_CAT(test_fn_, __LINE__)();                                                    \
    static ::cosmic::test::Registrar COSMIC_CAT(test_reg_, __LINE__)(name, &COSMIC_CAT(test_fn_, __LINE__)); \
    static void COSMIC_CAT(test_fn_, __LINE__)()

/// A test too long for one process (it walks the whole world): each process of --jobs runs it over its share, mine(i).
#define TEST_SLICED(name)                                                                                  \
    static void COSMIC_CAT(test_fn_, __LINE__)();                                                          \
    static ::cosmic::test::Registrar COSMIC_CAT(test_reg_, __LINE__)(name, &COSMIC_CAT(test_fn_, __LINE__), true); \
    static void COSMIC_CAT(test_fn_, __LINE__)()

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        ++::cosmic::test::checks();                                                          \
        if (!(cond)) {                                                                       \
            std::ostringstream os_;                                                          \
            os_ << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") failed";               \
            throw ::cosmic::test::Failure{os_.str()};                                        \
        }                                                                                    \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                                \
    do {                                                                                     \
        ++::cosmic::test::checks();                                                          \
        double va_ = (a), vb_ = (b);                                                         \
        if (std::abs(va_ - vb_) > (eps)) {                                                   \
            std::ostringstream os_;                                                          \
            os_ << __FILE__ << ":" << __LINE__ << ": CHECK_NEAR(" #a ", " #b ") " << va_ << " vs " << vb_; \
            throw ::cosmic::test::Failure{os_.str()};                                        \
        }                                                                                    \
    } while (0)
