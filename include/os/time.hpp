#pragma once

#include "base_types.hpp"
#include <chrono>

extern Clock main_clock;
class Timer {
public:
    Timer(const Clock &c = main_clock) : clock(c) { set_baseline(); }

    F64 previous_delta() {
        TimePoint now = clock.now();
        std::chrono::duration<F64> diff = now - previous;
        previous = now;

        return diff.count();
    }
    void set_baseline() {
        previous = clock.now();
    }
private:
    const Clock &clock;
    TimePoint previous;
};

