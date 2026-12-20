// Simulate PAL and the mixer while executing the actual monitor on the host.
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <pthread.h>
using namespace std::chrono_literals;
#ifdef __APPLE__
#define pthread_setname_np(thread, name) pthread_setname_np(name)
#endif
#define PAL_ERR(...) ((void)0)
#define PAL_INFO(...) ((void)0)
#define PAL_DBG(...) ((void)0)
#define PROPERTY_VALUE_MAX 92
#define PAL_ALIGN_8BYTE(x) (((x) + 7) & ~7U)
#define PAL_DEVICE_OUT_SPEAKER 1
#define PAL_AUDIO_OUTPUT 1
using pal_stream_handle_t = uint64_t;
static void property_get(const char *, char *out, const char *) { strcpy(out, "piano"); }
struct pal_device { int id; };
struct apm_module_param_data_t { uint32_t module_instance_id, param_id, param_size, error_code; };
struct mixer_ctl {};
static std::atomic<int> pins{0}, calibrations{0}, queries{0}, reports{0};
static std::atomic<uint32_t> lastVmode{0}, lastTmode{0};
static std::atomic<bool> active{true}, blockCalibration{true}, blockQuery{true};
struct Session {
    int getMIID(const char *, uint32_t, uint32_t *id) { *id = 1; return 0; }
    mixer_ctl *getFEMixerCtl(const char *, int *, int) { static mixer_ctl ctl; return &ctl; }
};
struct Stream {
    int getAssociatedSession(Session **out) {
        assert(pins == 1);
        static Session session;
        *out = &session;
        return 0;
    }
};
struct ResourceManager;
struct Device {
    static std::shared_ptr<Device> getInstance(pal_device *, std::shared_ptr<ResourceManager>) {
        return std::make_shared<Device>();
    }
};
struct ResourceManager {
    static std::shared_ptr<ResourceManager> getInstance() {
        static auto manager = std::make_shared<ResourceManager>();
        return manager;
    }
    std::mutex lock;
    void lockActiveStream() { lock.lock(); }
    void unlockActiveStream() { lock.unlock(); }
    bool isActiveStream(pal_stream_handle_t *) { return active; }
    int increaseStreamUserCounter(Stream *) { ++pins; return 0; }
    int decreaseStreamUserCounter(Stream *) { --pins; return 0; }
    void getBackendName(int, std::string& name) { name = "speaker"; }
    void getActiveStream(std::vector<Stream *>& list, std::shared_ptr<Device>) {
        static Stream stream;
        list.push_back(&stream);
    }
};
static int mixer_ctl_set_array(mixer_ctl *, void *buf, size_t) {
    assert(pins == 1);
    auto id = static_cast<apm_module_param_data_t *>(buf)->param_id;
    if (id == 0x10001fa7) {
        ++calibrations;
        while (blockCalibration) std::this_thread::sleep_for(1ms);
    }
    if (id == 0x10001fb5) {
        uint32_t info[4];
        memcpy(info, static_cast<apm_module_param_data_t *>(buf) + 1, sizeof(info));
        lastVmode = info[0];
        lastTmode = info[2];
        if (++reports == 1) return -1;
    }
    return 0;
}
static int mixer_ctl_get_array(mixer_ctl *, void *buf, size_t size) {
    assert(pins == 1);
    int query = ++queries;
    while (blockQuery) std::this_thread::sleep_for(1ms);
    const uint32_t config[] = {1,1,1000,5000000,3,1,1000,100};
    assert(size == sizeof(apm_module_param_data_t) + sizeof(config));
    auto *header = static_cast<apm_module_param_data_t *>(buf);
    memcpy(header + 1, config, sizeof(config));
    // The transport succeeded but the DSP returned an invalid response.
    if (query == 2) header->error_code = 1;
    if (query == 3) header->param_size = 4;
    return 0;
}
#include "FourSemiMonitor.cpp"

template<typename F> void await(F ready) {
    auto deadline = std::chrono::steady_clock::now()+9s;
    while (!ready()) {
        assert(std::chrono::steady_clock::now() < deadline);
        std::this_thread::sleep_for(1ms);
    }
}
int main() {
    auto& monitor = FourSemiMonitor::getInstance();
    monitor.start();
    await([] { return calibrations == 1; });
    monitor.stop();
    monitor.start();
    blockCalibration = false;
    await([] { return queries == 1; });
    assert(calibrations == 2);
    monitor.stop();
    monitor.start();
    blockQuery = false;
    await([] { return reports >= 2 && pins == 0; });
    assert(calibrations == 3 && queries == 4);
    assert(lastVmode == 1 && lastTmode == 3);

    // One unreadable sensor must not hold back the other.
    monitor.stop();
    assert(rename("temp", "temp.off") == 0);
    int before = reports;
    monitor.start();
    await([&] { return reports > before && pins == 0; });
    assert(lastVmode == 1 && lastTmode == 0);
    // The missing reading follows as soon as it is readable again.
    assert(rename("temp.off", "temp") == 0);
    await([] { return lastVmode == 1 && lastTmode == 3 && pins == 0; });
    monitor.stop();
    int lastCalibrations = calibrations;
    active = false;
    monitor.start();
    std::this_thread::sleep_for(100ms);
    monitor.stop();
    assert(pins == 0 && calibrations == lastCalibrations);
    puts("FourSemi restart, failed report retry and stream lifetime checks passed");
}
