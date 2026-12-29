#pragma once
#include "SDK/Port/GuiCommandProcessor.hpp"
#include "Messages.hpp"

class Gui : public SDK::Interface::IGuiLifeCycleCallback, public SDK::Interface::ICustomMessageHandler {
public:
    explicit Gui(SDK::Kernel& k): kernel(k) {}
    void run();
    void onResume() override;
    bool customMessageHandler(SDK::MessageBase* msg) override;
private:
    SDK::Kernel& kernel;
    Sense::View view{};
    Sense::Kind selected=Sense::IndoorRow;
    bool ready=false, dirty=true, finishing=false;
    uint8_t pixels[240*240]{};
    void key(uint8_t code);
    void render();
    void text(int y,const char* s,int scale,uint8_t color);
};
