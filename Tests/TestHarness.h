#pragma once

// Minimal self-contained test harness so the DSP tests build with nothing but a
// C++20 compiler (no downloads, no JUCE). Each TEST registers itself; CHECK
// records failures without aborting the test.

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace resona::test
{
struct TestCase
{
    const char* name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failureCount()
{
    static int failures = 0;
    return failures;
}

struct Registrar
{
    Registrar (const char* name, std::function<void()> body) { registry().push_back ({ name, std::move (body) }); }
};

inline void reportFailure (const char* file, int line, const std::string& message)
{
    ++failureCount();
    std::printf ("    FAILED %s:%d: %s\n", file, line, message.c_str());
}
} // namespace resona::test

#define RESONA_CONCAT_INNER(a, b) a##b
#define RESONA_CONCAT(a, b) RESONA_CONCAT_INNER (a, b)

#define TEST(name)                                                                    \
    static void RESONA_CONCAT (testBody_, __LINE__)();                                \
    static resona::test::Registrar RESONA_CONCAT (testReg_, __LINE__) (name, &RESONA_CONCAT (testBody_, __LINE__)); \
    static void RESONA_CONCAT (testBody_, __LINE__)()

#define CHECK(cond)                                                                   \
    do { if (! (cond)) resona::test::reportFailure (__FILE__, __LINE__, #cond); } while (false)

#define CHECK_NEAR(a, b, tol)                                                         \
    do {                                                                              \
        const double va_ = (a), vb_ = (b);                                            \
        if (! (std::abs (va_ - vb_) <= (tol)))                                        \
            resona::test::reportFailure (__FILE__, __LINE__,                          \
                std::string (#a " ~= " #b "  (") + std::to_string (va_) + " vs " + std::to_string (vb_) + ")"); \
    } while (false)
