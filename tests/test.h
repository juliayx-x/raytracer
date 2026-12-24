#ifndef TEST_H
#define TEST_H

// tiny test harness, no outside library. TEST(name) { ... } registers a function
// before main runs. CHECK records a failure with file:line and keeps going

#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

struct test_case {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<test_case>& registry() {
    static std::vector<test_case> tests;   // function-local, so init order doesn't matter
    return tests;
}

// failures in the test that is running right now
inline int& current_failures() {
    static int n = 0;
    return n;
}

struct test_registrar {
    test_registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

inline void report_failure(const char* file, int line, const std::string& what) {
    std::cerr << "  " << file << ':' << line << ": " << what << '\n';
    current_failures()++;
}

#define TEST(name) \
    static void test_##name(); \
    static test_registrar registrar_##name(#name, test_##name); \
    static void test_##name()

#define CHECK(cond) \
    do { if (!(cond)) report_failure(__FILE__, __LINE__, "CHECK(" #cond ")"); } while (0)

#define CHECK_NEAR(a, b, eps) \
    do { \
        double a_ = (a), b_ = (b); \
        if (!(std::fabs(a_ - b_) <= (eps))) \
            report_failure(__FILE__, __LINE__, "CHECK_NEAR(" #a ", " #b ") got " + \
                           std::to_string(a_) + " vs " + std::to_string(b_)); \
    } while (0)

#endif
