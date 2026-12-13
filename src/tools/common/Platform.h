// Small portable helpers for the test tools (syd-ui-snapshot, syd-plugin-check): environment
// variables and CPU time on Linux, macOS and Windows. Plain C++, no JUCE, so Platform.cpp can
// include the system headers (windows.h) without clashing with JUCE's.
#pragma once

namespace tools
{
// Sets or removes an environment variable of this process (setenv/unsetenv, _putenv_s on Windows).
void setEnv(const char* name, const char* value);
void unsetEnv(const char* name);

// CPU time used so far, in seconds: by the whole process, and by the calling thread.
double processCpuSeconds();
double threadCpuSeconds();
} // namespace tools
