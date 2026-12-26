#pragma once

#include <array>
#include <cstddef>

namespace tl {

struct FrameStats {
    double avg_ms = 0.0;
    double p99_ms = 0.0;
    double one_percent_low_fps = 0.0;
    double cpu_ms = 0.0;
};

class Profiler {
public:
    static constexpr std::size_t kSamples = 300;

    void BeginFrame();
    void EndFrame(double cpu_ms);
    FrameStats Summary() const;
    bool WriteCSV(const char* path) const;
    std::size_t SampleCount() const { return count_; }

private:
    std::array<double, kSamples> frame_ms_{};
    std::array<double, kSamples> cpu_ms_{};
    std::size_t count_ = 0;
    std::size_t cursor_ = 0;
    double begin_ms_ = 0.0;
};

} // namespace tl
