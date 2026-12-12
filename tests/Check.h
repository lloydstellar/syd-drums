// Minimal test helpers, no framework (as in Thrift Store FM): TEST registers a function,
// CHECK prints and counts a failure without stopping the test.
#pragma once

#include <cstdio>
#include <functional>
#include <vector>

namespace test
{
struct Case
{
    const char* name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry()
{
    static std::vector<Case> r;
    return r;
}

inline int& failures()
{
    static int n = 0;
    return n;
}

struct Register
{
    Register(const char* name, std::function<void()> fn) { registry().push_back({ name, std::move(fn) }); }
};
} // namespace test

#define TEST_CAT2(a, b) a##b
#define TEST_CAT(a, b) TEST_CAT2(a, b)
#define TEST(name)                                                              \
    static void name();                                                         \
    static test::Register TEST_CAT(reg_, name)(#name, name);                    \
    static void name()

#define CHECK(cond, ...)                                                        \
    do                                                                          \
    {                                                                           \
        if (!(cond))                                                            \
        {                                                                       \
            ++test::failures();                                                 \
            std::printf("FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond);         \
            std::printf(__VA_ARGS__);                                           \
            std::printf("\n");                                                  \
        }                                                                       \
    } while (0)
