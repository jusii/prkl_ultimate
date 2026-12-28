#ifndef C64_TRY_STOP_H
#define C64_TRY_STOP_H

// C64::try_stop() without the registers, so that it can be tested on a PC.
//
// Asks for a stop like C64::stop(false) does: first at a safe R/Wn sequence, for 10 ms, then at
// any cycle. A stop at any cycle comes at once. stop() waits for it without a limit, which must not
// be done with the scheduler suspended: if the stop did not come, nothing else would run again.
// So the request is taken back after a while, and the caller tries again later.
//
// A request that another task has pending is left alone: taking it back would leave that task
// waiting for a stop that nobody asks for.
//
// Port: condition(rwseq) sets the stop condition, request(on), requested(), stopped(), start_ms(),
// ms_over().
// Returns 2 for a stop at a R/Wn sequence, 3 for one at any cycle, 0 when the C64 was not stopped.
#define TRY_STOP_RWSEQ_MS 10
#define TRY_STOP_FORCE_MS 1

template <class Port>
static bool try_stop_wait(Port &port, int ms)
{
    port.start_ms();
    while (!port.stopped()) {
        if (port.ms_over()) {
            if (--ms <= 0) {
                return false;
            }
            port.start_ms();
        }
    }
    return true;
}

template <class Port>
static int try_stop_c64(Port &port)
{
    if (port.requested()) {
        return 0;
    }
    port.condition(true);
    port.request(true);
    if (try_stop_wait(port, TRY_STOP_RWSEQ_MS)) {
        return 2;
    }
    port.condition(false);
    if (try_stop_wait(port, TRY_STOP_FORCE_MS)) {
        return 3;
    }
    port.request(false);
    return 0;
}

#endif
