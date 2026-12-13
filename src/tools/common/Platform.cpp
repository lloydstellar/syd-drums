#include "Platform.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdlib>
#else
#include <cstdlib>
#include <time.h>
#endif

namespace tools
{
#if defined(_WIN32)
// _putenv_s also updates the operating system's copy, which GetEnvironmentVariable (and so
// juce::SystemStats::getEnvironmentVariable) reads; an empty value removes the variable.
void setEnv(const char* name, const char* value) { _putenv_s(name, value); }
void unsetEnv(const char* name) { _putenv_s(name, ""); }

namespace
{
double seconds(const FILETIME& kernel, const FILETIME& user)
{
    auto ticks = [](const FILETIME& t) { return (static_cast<unsigned long long>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    return double(ticks(kernel) + ticks(user)) * 1e-7; // 100 ns units
}
} // namespace

double processCpuSeconds()
{
    FILETIME created, exited, kernel, user;
    return GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user) ? seconds(kernel, user) : 0.0;
}

double threadCpuSeconds()
{
    FILETIME created, exited, kernel, user;
    return GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user) ? seconds(kernel, user) : 0.0;
}
#else
void setEnv(const char* name, const char* value) { setenv(name, value, 1); }
void unsetEnv(const char* name) { unsetenv(name); }

namespace
{
double clockSeconds(clockid_t id)
{
    timespec ts {};
    clock_gettime(id, &ts);
    return double(ts.tv_sec) + 1e-9 * double(ts.tv_nsec);
}
} // namespace

double processCpuSeconds() { return clockSeconds(CLOCK_PROCESS_CPUTIME_ID); }
double threadCpuSeconds() { return clockSeconds(CLOCK_THREAD_CPUTIME_ID); }
#endif
} // namespace tools
