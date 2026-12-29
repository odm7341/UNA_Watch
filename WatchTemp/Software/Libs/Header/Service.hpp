#pragma once

#include "SDK/Glance/GlanceControl.hpp"
#include "SDK/Kernel/Kernel.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"

class Service {
public:
    explicit Service(SDK::Kernel &kernel) : mKernel(kernel) {}
    void run();

private:
    bool configure();
    void refresh();

    SDK::Kernel &mKernel;
    SDK::Sensor::Connection mSensor{SDK::Sensor::Type::AMBIENT_TEMPERATURE, 2000, 0};
    SDK::Glance::Form mForm;
    SDK::Glance::ControlText mValue;
    SDK::Glance::ControlText mChange;
    bool mStarted = false;
    bool mHasReading = false;
    int mBaselineTenths = 0;
    int mLatestTenths = 0;
    uint32_t mOpenedMs = 0;
    uint32_t mLastReadingMs = 0;
};
