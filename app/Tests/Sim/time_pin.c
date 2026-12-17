/**
 ******************************************************************************
 * @file    time_pin.c
 * @brief   Pin the wall clock a simulator run sees, so day-dependent behaviour
 *          is testable. Test-only; never linked into the app.
 *
 * The app's calendar day comes from SDK::Metric::MonotonicTime, whose UTC
 * origin is std::time(nullptr); its elapsed count comes from the kernel's
 * millisecond clock (a steady clock). So replacing time(2) alone moves "today"
 * to a fixed instant and leaves every duration exactly as it was - which is
 * what makes a run that crosses local midnight reproducible instead of a
 * once-a-day test failure.
 *
 * Loaded with LD_PRELOAD by tools/sim-test.sh; the instant is
 * UNA_SIM_NOW_EPOCH (seconds since the epoch). With no value it falls through
 * to the real clock, so loading the shim by accident changes nothing.
 *
 * Build: gcc -shared -fPIC -O2 -o time_pin.so time_pin.c
 ******************************************************************************
 */

#define _GNU_SOURCE
#include <stdlib.h>
#include <string.h>
#include <time.h>

time_t time(time_t* out)
{
    time_t now = 0;

    const char* pin = getenv("UNA_SIM_NOW_EPOCH");
    if (pin != NULL && pin[0] != '\0')
    {
        long long v = strtoll(pin, NULL, 10);
        if (v > 0)
        {
            now = (time_t)v;
        }
    }

    if (now == 0)
    {
        // No pin (or a bad one): the real clock, read without calling time(2)
        // again - that would recurse into this function.
        struct timespec ts;
        if (clock_gettime(CLOCK_REALTIME, &ts) == 0)
        {
            now = ts.tv_sec;
        }
    }

    if (out != NULL)
    {
        *out = now;
    }
    return now;
}
