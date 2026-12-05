#pragma once
#include <QtGlobal>
#include <optional>
namespace SystemMetrics {
struct CpuTimes { quint64 idle, kernel, user; };
struct Memory { quint64 used, total; };
std::optional<CpuTimes> cpuTimes();
std::optional<Memory> memory();
std::optional<bool> recentlyInteractive();
std::optional<double> cpuPercent(CpuTimes previous, CpuTimes current);
}
