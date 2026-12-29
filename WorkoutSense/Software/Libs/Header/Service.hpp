#pragma once
#include "SDK/Kernel/Kernel.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "Messages.hpp"

class Service {
public:
    explicit Service(SDK::Kernel& k): kernel(k) {}
    void run();
private:
    SDK::Kernel& kernel;
    SDK::Sensor::Connection motion{SDK::Sensor::Type::MOTION_DETECT};
    SDK::Sensor::Connection activity{SDK::Sensor::Type::ACTIVITY_RECOGNITION};
    SDK::Sensor::Connection accel{SDK::Sensor::Type::ACCELEROMETER,80,1000};
    Sense::Session session{};
    Sense::Model model{};
    Sense::Kind hardware=Sense::Unknown;
    Sense::Point points[Sense::samples]{};
    unsigned used=0, misses=0;
    uint32_t lastSample=0, cooldown=0, lastPublish=0, startUtc=0;
    bool gui=false, sensorError=false, learnError=false, moving=false;
    void publish();
    void command(const Sense::Command& cmd);
    void handle(SDK::Message::Sensor::EventData& event);
    void sample(Sense::Point p, uint32_t stamp);
    void pause(uint32_t delay);
    void beginSampling();
    void save();
};
