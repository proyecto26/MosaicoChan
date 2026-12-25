// A very small test runner: no dependencies, so CI needs only a C++ compiler.
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

struct TestCase {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& AllTests() {
    static std::vector<TestCase> tests;
    return tests;
}
inline int& Failures() {
    static int failures = 0;
    return failures;
}

struct TestRegistrar {
    TestRegistrar(const char* name, std::function<void()> fn) { AllTests().push_back({name, fn}); }
};

#define TEST(name)                                         \
    static void name();                                    \
    static TestRegistrar name##_registrar(#name, name);    \
    static void name()

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
            ++Failures();                                                        \
        }                                                                        \
    } while (0)

#define CHECK_EQ(a, b)                                                           \
    do {                                                                         \
        auto _a = (a);                                                           \
        auto _b = (b);                                                           \
        if (!(_a == _b)) {                                                       \
            std::printf("  FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__,     \
                        __LINE__, #a, #b, (long long)_a, (long long)_b);         \
            ++Failures();                                                        \
        }                                                                        \
    } while (0)

inline int RunAllTests() {
    for (const auto& t : AllTests()) {
        int before = Failures();
        t.fn();
        std::printf("%s %s\n", Failures() == before ? "ok  " : "FAIL", t.name);
    }
    std::printf("%zu tests, %d failed checks\n", AllTests().size(), Failures());
    return Failures() == 0 ? 0 : 1;
}
