// Notices that requests work again after an outage the console does not report: wrong date, router without internet, YouTube
// down. One lone failure does not count, or a single row that always fails would keep reloading everything.
#pragma once

#include <atomic>

namespace vt {

class Recovery {
public:
    void note(bool ok) {
        if (!ok) streak_++;
        else if (streak_.exchange(0) >= 3) times_++;
    }
    unsigned times() const { return times_; }

private:
    std::atomic<unsigned> streak_{0}, times_{0};
};

}  // namespace vt
