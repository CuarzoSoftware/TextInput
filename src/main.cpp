#include <Core/InputMethodRunner.h>
#include <Core/Log.h>
#include <Surfaces/EmojiPopup.h>
#include <CZ/Marco/MApp.h>
#include <systemd/sd-bus.h>
#include <memory>

using namespace CZ;

static constexpr const char *BusName { "org.cuarzo.TextInput" };

int main()
{
    // A single one per session. Kept open: the name is released with it
    sd_bus *bus {};

    if (sd_bus_open_user(&bus) >= 0 && sd_bus_request_name(bus, BusName, 0) == -EEXIST)
    {
        Log(CZError, CZLN, "It's already running");
        sd_bus_unref(bus);
        return 0;
    }

    auto app { MApp::Make() };

    if (!app)
        return 1;

    int ret;

    {
        InputMethodRunner runner;
        std::unique_ptr<EmojiPopup> emojis;

        if (MInputMethod::Supported())
            emojis = std::make_unique<EmojiPopup>();
        else
            Log(CZWarning, CZLN, "The compositor doesn't allow input methods: no emoji picker");

        ret = app->run();
    }

    sd_bus_flush_close_unref(bus);
    return ret;
}
