#include "Service.hpp"

#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserSpo2.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"

#include <cmath>
#include <cstdio>

void Service::run()
{
    while (true) {
        SDK::MessageBase *message = nullptr;
        const bool received = mKernel.comm.getMessage(message, mSampling ? 250 : 0xFFFFFFFFU);

        // Bound the subscription even if neither samples nor glance ticks arrive.
        if (mSampling && mKernel.sys.getTimeMs() - mStartMs >= kWindowMs) {
            stop();
            mStatus = mValid ? "Check complete" : mTotal ? "No valid readings" : "No samples received";
            refresh();
        }
        if (!received) continue;

        switch (message->getType()) {
        case SDK::MessageType::EVENT_GLANCE_START:
            if (!mStarted) {
                mStarted = configureGlance();
                if (!mStarted) {
                    mKernel.comm.releaseMessage(message);
                    return;
                }
                start();
                refresh();
            }
            break;
        case SDK::MessageType::EVENT_GLANCE_TICK:
            if (mStarted) refresh();
            break;
        case SDK::MessageType::EVENT_SENSOR_LAYER_DATA:
            if (mSampling) handleSamples(*static_cast<SDK::Message::Sensor::EventData *>(message));
            break;
        case SDK::MessageType::EVENT_GLANCE_STOP:
        case SDK::MessageType::COMMAND_APP_STOP:
            mKernel.comm.releaseMessage(message);
            stop();
            return;
        default:
            break;
        }
        mKernel.comm.releaseMessage(message);
    }
}

bool Service::configureGlance()
{
    auto config = SDK::make_msg<SDK::Message::RequestGlanceConfig>(mKernel);
    if (!config || !config.send(kRequestTimeoutMs) || !config.ok()
        || config->maxControls < 3 || config->width <= 0 || config->height < 60) return false;
    const auto width = static_cast<uint16_t>(config->width);
    mForm.setWidth(width);
    mForm.setHeight(config->height);

    mStatusText = mForm.createText();
    mSampleText = mForm.createText();
    mCountText = mForm.createText();
    const auto center = GlanceAlignH_t::GLANCE_ALIGN_H_CENTER;
    const auto regular = GlanceFont_t::GLANCE_FONT_POPPINS_REGULAR_18;
    mStatusText.pos({0, 0}, {width, 20}).alignment(center)
        .font(regular).color(GlanceColor_t::GLANCE_COLOR_TEAL);
    mSampleText.pos({0, 20}, {width, 20}).alignment(center)
        .font(regular).color(GlanceColor_t::GLANCE_COLOR_WHITE);
    mCountText.pos({0, 40}, {width, 20}).alignment(center)
        .font(regular).color(GlanceColor_t::GLANCE_COLOR_WHITE);
    return true;
}

void Service::start()
{
    {
        auto find = SDK::make_msg<SDK::Message::Sensor::RequestDefault>(mKernel);
        mStatus = "Sensor lookup error";
        if (!find) return;
        find->id = SDK::Sensor::Type::SPO2;
        if (!find.send(kRequestTimeoutMs)) return;
        if (find->getResult() == SDK::MessageResult::FAIL || (find.ok() && !find->handle)) {
            mStatus = "No SpO2 sensor";
            return;
        }
        if (!find.ok()) return;
        mHandle = find->handle;
    }
    auto connect = SDK::make_msg<SDK::Message::Sensor::RequestConnect>(mKernel);
    // Even if a connect acknowledgment is lost, a disconnect can clean up.
    if (connect) {
        connect->handle = mHandle;
        connect->period = 1000; // SDK SensorLayer periods are in milliseconds.
        connect->latency = 0;
        if (connect.send(kRequestTimeoutMs) && connect.ok()) {
            mStartMs = mKernel.sys.getTimeMs();
            mSampling = true;
            return;
        }
    }
    mStatus = "Sensor connect failed";
    stop();
}

void Service::stop()
{
    mSampling = false;
    if (!mHandle) return;
    if (auto disconnect = SDK::make_msg<SDK::Message::Sensor::RequestDisconnect>(mKernel)) {
        disconnect->handle = mHandle;
        if (disconnect.send(kRequestTimeoutMs) && disconnect.ok()) mHandle = 0;
    }
    if (mHandle) {
        // Don't stay visible with an unacknowledged subscription. App exit
        // also releases subscriptions through the kernel's lifecycle cleanup.
        mKernel.sys.exit(1);
    }
}

void Service::handleSamples(const SDK::Message::Sensor::EventData &event)
{
    if (event.handle != mHandle || !event.count) return;
    mTotal += event.count;
    using Parser = SDK::SensorDataParser::Spo2;
    using Data = SDK::Sensor::Data;
    constexpr auto stride = sizeof(Data) + (Parser::getFieldsNumber() - 1) * sizeof(Data::Field);
    if (event.stride != stride || event.count > UINT16_MAX) return;
    SDK::Sensor::DataBatch batch(event.data, event.count, event.stride);
    for (uint16_t i = 0; i < batch.size(); ++i) {
        const Parser sample(batch[i]);
        if (!sample.isDataValid()) continue;
        const float saturation = sample.getSaturation();
        const float trust = sample.getTrustLevel();
        // Zero may be a firmware sentinel. No trust scale is documented.
        if (!std::isfinite(saturation) || saturation <= 0 || saturation > 100 || !std::isfinite(trust)) continue;
        ++mValid;
        mSaturation = saturation;
        mTrust = trust;
    }
}

void Service::refresh()
{
    char text[GLANCE_TEXT_SIZE];
    if (mSampling) {
        const uint32_t elapsed = mKernel.sys.getTimeMs() - mStartMs;
        const uint32_t remaining = elapsed < kWindowMs ? (kWindowMs - elapsed + 999) / 1000 : 0;
        std::snprintf(text, sizeof(text), "SpO2 sampling: %us", static_cast<unsigned>(remaining));
        mStatusText.setText(text);
    } else {
        mStatusText.setText(mStatus);
    }
    if (mValid) {
        // The embedded printf implementation doesn't guarantee float support.
        const auto percent = static_cast<unsigned>(mSaturation * 10 + 0.5f);
        const float magnitude = std::fabs(mTrust);
        if (magnitude < 10000) {
            const auto trust = static_cast<unsigned>(magnitude * 1000 + 0.5f);
            std::snprintf(text, sizeof(text), "%u.%u%%  Trust %s%u.%03u",
                percent / 10, percent % 10, mTrust < 0 ? "-" : "", trust / 1000, trust % 1000);
        } else {
            std::snprintf(text, sizeof(text), "%u.%u%%  Trust too large", percent / 10, percent % 10);
        }
        mSampleText.setText(text);
    } else {
        mSampleText.setText("");
    }
    std::snprintf(text, sizeof(text), "%u / %u valid",
        static_cast<unsigned>(mValid), static_cast<unsigned>(mTotal));
    mCountText.setText(text);

    if (auto update = SDK::make_msg<SDK::Message::RequestGlanceUpdate>(mKernel)) {
        update->name = APP_NAME;
        update->controls = mForm.data();
        update->controlsNumber = static_cast<uint32_t>(mForm.size());
        update.send(kRequestTimeoutMs);
    }
}
