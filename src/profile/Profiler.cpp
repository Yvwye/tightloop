#include "profile/Profiler.h"

#include <algorithm>
#include <chrono>
#include <fstream>

namespace tl {
namespace {

double NowMs() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double, std::milli>(clock::now().time_since_epoch()).count();
}

} // namespace

void Profiler::BeginFrame() {
    begin_ms_ = NowMs();
}

void Profiler::EndFrame(double cpu_ms) {
    frame_ms_[cursor_] = NowMs() - begin_ms_;
    cpu_ms_[cursor_] = cpu_ms;
    cursor_ = (cursor_ + 1) % kSamples;
    if (count_ < kSamples) ++count_;
}

FrameStats Profiler::Summary() const {
    FrameStats out{};
    if (count_ == 0) return out;

    std::array<double, kSamples> sorted = frame_ms_;
    std::sort(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(count_));

    double sum = 0.0;
    double cpu_sum = 0.0;
    for (std::size_t i = 0; i < count_; ++i) {
        sum += frame_ms_[i];
        cpu_sum += cpu_ms_[i];
    }
    out.avg_ms = sum / static_cast<double>(count_);
    out.cpu_ms = cpu_sum / static_cast<double>(count_);

    const std::size_t p99_index = (count_ * 99) / 100;
    out.p99_ms = sorted[p99_index < count_ ? p99_index : count_ - 1];

    const std::size_t worst_n = count_ / 100 > 0 ? count_ / 100 : 1;
    double worst_sum = 0.0;
    for (std::size_t i = 0; i < worst_n; ++i) {
        worst_sum += sorted[count_ - 1 - i];
    }
    const double worst_avg = worst_sum / static_cast<double>(worst_n);
    out.one_percent_low_fps = worst_avg > 0.0 ? 1000.0 / worst_avg : 0.0;
    return out;
}

bool Profiler::WriteCSV(const char* path) const {
    std::ofstream fp(path);
    if (!fp) return false;
    fp << "frame_no,frame_ms,cpu_ms\n";
    const std::size_t start = count_ < kSamples ? 0 : cursor_;
    for (std::size_t i = 0; i < count_; ++i) {
        const std::size_t idx = (start + i) % kSamples;
        fp << i << ',' << frame_ms_[idx] << ',' << cpu_ms_[idx] << '\n';
    }
    return fp.good();
}

} // namespace tl
