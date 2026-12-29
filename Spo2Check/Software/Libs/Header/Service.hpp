#pragma once

#include "SDK/Glance/GlanceControl.hpp"
#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"

class Service {
public:
    explicit Service(SDK::Kernel &kernel) : mKernel(kernel) {}
    void run();

private:
    static constexpr uint32_t kWindowMs = 30000;
    static constexpr uint32_t kRequestTimeoutMs = 200;

    bool configureGlance();
    void start();
    void stop();
    void handleSamples(const SDK::Message::Sensor::EventData &event);
    void refresh();

    SDK::Kernel &mKernel;
    SDK::Glance::Form mForm;
    SDK::Glance::ControlText mStatusText;
    SDK::Glance::ControlText mSampleText;
    SDK::Glance::ControlText mCountText;
    const char *mStatus = "Checking sensor";
    bool mStarted = false;
    bool mSampling = false;
    uint32_t mHandle = 0;
    uint32_t mStartMs = 0;
    uint32_t mTotal = 0;
    uint32_t mValid = 0;
    float mSaturation = 0;
    float mTrust = 0;
};
