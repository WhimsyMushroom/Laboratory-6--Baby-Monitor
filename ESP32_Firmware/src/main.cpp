#include "AppAudio.hpp"
#include "AppDriver.hpp"
#include "AppMem.hpp"
#include "AppRmaker.hpp"

void start_monitor_commands(bool (*callback)(bool));

namespace
{
    app::AppAudio app_audio;
    app::AppDriver app_driver;
    app::AppMem app_mem;
    app::AppRmaker app_rmaker;
}

extern "C" void app_main(void)
{
    app_mem.print();
    app_driver.init();
    app_rmaker.init();

    const bool audio_ready = app_audio.init([](bool crying) { app_rmaker.update(crying); });
    
    app_mem.print();
    app_rmaker.start();
    app_driver.start();

    if (audio_ready)
    {
        app_audio.start();
    }
    else
    {
        ESP_LOGE("app_main", "Audio initialization failed; audio tasks will not start.");
    }

    start_monitor_commands(audio_ready ? +[](bool crying) { return app_audio.request_save(crying); } : nullptr);

    app_mem.monitor();
}
