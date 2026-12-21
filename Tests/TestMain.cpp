#include "TestHarness.h"
#include <cstring>

// Usage: resona_tests [filter]  - runs the tests whose name contains `filter`.
int main (int argc, char** argv)
{
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int ran = 0;
    for (const auto& t : resona::test::registry())
    {
        if (filter != nullptr && std::strstr (t.name, filter) == nullptr)
            continue;
        const int before = resona::test::failureCount();
        std::printf ("[ RUN  ] %s\n", t.name);
        std::fflush (stdout);
        t.body();
        std::printf ("[ %s ] %s\n", resona::test::failureCount() == before ? " OK " : "FAIL", t.name);
        std::fflush (stdout);
        ++ran;
    }
    std::printf ("\n%d tests, %d failed checks\n", ran, resona::test::failureCount());
    return resona::test::failureCount() == 0 ? 0 : 1;
}
