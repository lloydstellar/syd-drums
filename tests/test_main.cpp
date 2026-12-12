#include "Check.h"

#include <cstring>

// Runs every registered test, or only those whose name contains argv[1].
int main(int argc, char** argv)
{
    int run = 0;
    for (auto& c : test::registry())
    {
        if (argc > 1 && std::strstr(c.name, argv[1]) == nullptr)
            continue;
        const int before = test::failures();
        c.fn();
        ++run;
        std::printf("%-40s %s\n", c.name, test::failures() == before ? "ok" : "FAILED");
    }
    std::printf("%d tests, %d failed checks\n", run, test::failures());
    return test::failures() == 0 ? 0 : 1;
}
