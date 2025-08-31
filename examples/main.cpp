#include <profiler/Profiler.hpp>
#include <thread>
#include <vector>
#include <algorithm>
#include <numeric>

void heavy_function() {
    PROFILE_FUNCTION();
    std::vector<int> v(1'000'000);
    std::iota(v.begin(), v.end(), 0);
    std::sort(v.begin(), v.end(), std::greater<int>());
}

int main() {
    PROFILE_BEGIN_SESSION("demo", "profile.json");

    {
        PROFILE_SCOPE("startup");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    std::thread t1(heavy_function);
    std::thread t2(heavy_function);
    t1.join();
    t2.join();

    PROFILE_END_SESSION();
}
