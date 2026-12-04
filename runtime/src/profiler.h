// Sampling profiler (Windows; no-op elsewhere). See profiler.cpp.
#pragma once

namespace fr::profiler
{
    void Start(double seconds);     // 0 = until Toggle()
    void Toggle();                  // F10
    void StartFromEnv();            // FR_PROFILE=<seconds>[,<delay>]
}
