#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android-base/strings.h>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <unistd.h>

struct ProfileConfig {
    int little_min;
    int little_max;
    int big_min;
    int big_max;
    int uclamp_min;
    int uclamp_max;
};

static const ProfileConfig kPowersave   = {500000,  1500000, 700000,  1750000, 0,  60};
static const ProfileConfig kBalance     = {500000,  2000000, 700000,  2350000, 10, 85};
static const ProfileConfig kPerformance = {1000000, 2000000, 1400000, 2600000, 40, 100};
static const ProfileConfig kFast        = {1500000, 2000000, 2100000, 2600000, 80, 100};

static bool WriteNode(const std::string& path, const std::string& value) {
    if (access(path.c_str(), W_OK) != 0) return false;
    return android::base::WriteStringToFile(value, path);
}

static void ApplyProfile(const ProfileConfig& cfg) {
    const std::string ppm_min = "/proc/ppm/policy/hard_userlimit_min_cpu_freq";
    const std::string ppm_max = "/proc/ppm/policy/hard_userlimit_max_cpu_freq";

    // Cluster 0 (4x Cortex-A55) & Cluster 1 (4x Cortex-A78)
    WriteNode(ppm_min, "0 " + std::to_string(cfg.little_min));
    WriteNode(ppm_max, "0 " + std::to_string(cfg.little_max));
    WriteNode(ppm_min, "1 " + std::to_string(cfg.big_min));
    WriteNode(ppm_max, "1 " + std::to_string(cfg.big_max));

    // Fallback cpufreq sysfs jika PPM dinonaktifkan
    WriteNode("/sys/devices/system/cpu/cpufreq/policy0/scaling_min_freq", std::to_string(cfg.little_min));
    WriteNode("/sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq", std::to_string(cfg.little_max));
    WriteNode("/sys/devices/system/cpu/cpufreq/policy4/scaling_min_freq", std::to_string(cfg.big_min));
    WriteNode("/sys/devices/system/cpu/cpufreq/policy4/scaling_max_freq", std::to_string(cfg.big_max));

    // Uclamp top-app
    WriteNode("/dev/cpuctl/top-app/cpu.uclamp.min", std::to_string(cfg.uclamp_min));
    WriteNode("/dev/cpuctl/top-app/cpu.uclamp.max", std::to_string(cfg.uclamp_max));
}

static ProfileConfig SelectProfile(const std::string& mode) {
    if (mode == "powersave" || mode == "0") return kPowersave;
    if (mode == "performance" || mode == "2") return kPerformance;
    if (mode == "fast" || mode == "gaming" || mode == "3") return kFast;
    return kBalance;
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    LOG(INFO) << "uperf (Dimensity 1100 chopin) started";

    std::string last_mode;
    while (true) {
        std::string mode = android::base::GetProperty("persist.vendor.uperf.mode", "");
        if (mode.empty()) {
            mode = android::base::GetProperty("sys.perf.profile", "balance");
        }
        if (mode != last_mode) {
            LOG(INFO) << "uperf switching profile to: " << mode;
            ApplyProfile(SelectProfile(mode));
            last_mode = mode;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    return 0;
}
