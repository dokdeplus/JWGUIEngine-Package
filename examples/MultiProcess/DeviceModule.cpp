// A device module: a program of its own that the MultiProcess app starts
// (ModuleProcess) and talks to over a channel (JSON-RPC). In a real system it
// would speak to one device with one firmware; here it makes up readings.
// Two firmwares in one program for the example (--firmware 1 or 2); in a real
// system they would usually be two programs, replaced one at a time.
//
// What it answers:
//   device.read   the reading now: { "value": 12.3 }
//   device.crash  writes through a null pointer: the module crashes (its
//                 crash report is written), the app goes on and starts it again
//   device.hang   stops answering: the app sees it, ends it and starts it again
// What it sends: device.value { "value": ... } five times a second.
#include "EntryPoint.h"     // Windows: a program without a console window
#include "Diagnostics.h"
#include "ModuleHost.h"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

using namespace jwgui;

int main(int argc, char** argv) {
    int firmware = 1;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--firmware") == 0) firmware = std::atoi(argv[i + 1]);
    }

    ModuleHost host("DeviceModule", firmware == 2 ? "2.0.1" : "1.4.0");
    host.SetInfo("firmware", JsonValue::MakeString(firmware == 2 ? "2.x" : "1.x"));

    const auto start = std::chrono::steady_clock::now();
    auto reading = [start, firmware]() {
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        // Firmware 1 reports a slow wave; firmware 2 a sawtooth with steps.
        if (firmware == 2) return 20.0 + 15.0 * (std::fmod(t, 4.0) / 4.0) + (static_cast<int>(t * 5) % 3);
        return 25.0 + 10.0 * std::sin(t * 1.5);
    };

    host.OnRequest("device.read", [reading](const JsonValue&) {
        JsonValue out = JsonValue::MakeObject();
        out.Set("value", JsonValue::MakeNumber(reading()));
        return out;
    });
    host.OnRequest("device.crash", [](const JsonValue&) -> JsonValue {
        Diagnostics::Log("device.crash: writing through a null pointer");
        volatile int* nothing = nullptr;
        *nothing = 1;
        return JsonValue();
    });
    host.OnRequest("device.hang", [](const JsonValue&) -> JsonValue {
        Diagnostics::Log("device.hang: not answering any more");
        for (;;) std::this_thread::sleep_for(std::chrono::seconds(1));
    });
    host.SetInterval(200, [&host, reading]() {
        JsonValue value = JsonValue::MakeObject();
        value.Set("value", JsonValue::MakeNumber(reading()));
        host.Notify("device.value", value);
    });
    return host.Run(argc, argv);
}
