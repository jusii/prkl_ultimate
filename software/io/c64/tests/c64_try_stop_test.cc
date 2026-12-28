// Host test for c64_try_stop.h: a stop that ends in a bounded time whatever holds the C64.
#include <cstdio>
#include "c64_try_stop.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

// The stop logic of the core (slot_master_v4.vhd). Every look at stopped() takes 5 us.
struct Machine {
    bool writes;       // the program writes, so a safe R/Wn sequence comes along
    int held_until;    // us; no stop is served until then
    int now, timer_end;
    bool stop, halted, rwseq;

    Machine(bool w, int h) : writes(w), held_until(h), now(0), timer_end(0),
        stop(false), halted(false), rwseq(false) { }
    void step() {
        now += 5;
        if (now >= held_until) {
            halted = stop && (halted || !rwseq || writes);
        }
    }
    void condition(bool r) { rwseq = r; }
    void request(bool on) { stop = on; }
    bool requested() { return stop; }
    bool stopped() { step(); return halted; }
    void start_ms() { timer_end = now + 1000; }
    bool ms_over() { return now >= timer_end; }
};

static const int limit_us = (TRY_STOP_RWSEQ_MS + TRY_STOP_FORCE_MS) * 1000 + 100;

int main()
{
    {   // A program that writes is stopped at a safe sequence, at once.
        Machine m(true, 0);
        CHECK(try_stop_c64(m) == 2);
        CHECK(m.halted && m.now < 100);
    }
    {   // One that only reads is stopped at any cycle after 10 ms.
        Machine m(false, 0);
        CHECK(try_stop_c64(m) == 3);
        CHECK(m.halted && m.now >= 10000 && m.now < 10100);
    }
    {   // The stop never comes: an answer in 11 ms, and no request left behind that
        // would stop the C64 later with nobody to release it.
        Machine m(true, 1000000000);
        CHECK(try_stop_c64(m) == 0);
        CHECK(m.now >= 11000 && m.now < limit_us);
        CHECK(!m.stop && !m.halted);
        m.held_until = 0;
        m.step();
        CHECK(!m.halted);
        CHECK(try_stop_c64(m) == 2);
    }
    {   // Released within the time.
        Machine m(true, 5000);
        CHECK(try_stop_c64(m) == 2);
        CHECK(m.now >= 5000 && m.now < 5100);
    }
    {   // Another task waits for its stop: its request and condition stay as they are.
        Machine m(false, 1000000000);
        m.stop = true;
        m.rwseq = true;
        CHECK(try_stop_c64(m) == 0);
        CHECK(m.stop && m.rwseq && m.now < 100);
    }
    if (!failures) {
        printf("c64_try_stop_test: all checks passed\n");
    }
    return failures ? 1 : 0;
}
