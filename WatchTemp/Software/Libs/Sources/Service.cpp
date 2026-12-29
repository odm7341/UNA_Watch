#include "Service.hpp"

#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserTemperature.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"

#include <cmath>
#include <cstdio>

void Service::run()
{
    while (true) {
        SDK::MessageBase *message = nullptr;
        if (!mKernel.comm.getMessage(message)) continue;

        switch (message->getType()) {
        case SDK::MessageType::EVENT_GLANCE_START:
            if (!mStarted) {
                if (!configure()) {
                    mKernel.comm.releaseMessage(message);
                    return;
                }
                mStarted = true;
                mOpenedMs = mKernel.sys.getTimeMs();
                mSensor.connect();
                refresh();
            }
            break;
        case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
            const auto &event = *static_cast<SDK::Message::Sensor::EventData *>(message);
            if (!mSensor.isConnected() || event.handle > UINT16_MAX || !mSensor.matchesDriver(event.handle)
                || event.stride != sizeof(SDK::Sensor::Data) || !event.count || event.count > UINT16_MAX) break;

            const SDK::Sensor::DataBatch batch(event.data, event.count, event.stride);
            for (uint16_t i = 0; i < batch.size(); ++i) {
                const SDK::SensorDataParser::Temperature sample(batch[i]);
                if (!sample.isDataValid()) continue;
                const float celsius = sample.getTemperature();
                if (!std::isfinite(celsius) || celsius < -273.15f || celsius > 200) continue;
                mLatestTenths = static_cast<int>(celsius * 10 + (celsius < 0 ? -0.5f : 0.5f));
                mLastReadingMs = mKernel.sys.getTimeMs();
                if (!mHasReading) {
                    mBaselineTenths = mLatestTenths;
                    mHasReading = true;
                }
            }
            break;
        }
        case SDK::MessageType::EVENT_GLANCE_TICK:
            if (mStarted) refresh();
            break;
        case SDK::MessageType::EVENT_GLANCE_STOP:
        case SDK::MessageType::COMMAND_APP_STOP:
            mKernel.comm.releaseMessage(message);
            return; // Connection destructor releases the subscription.
        default:
            break;
        }
        mKernel.comm.releaseMessage(message);
    }
}

bool Service::configure()
{
    auto config = SDK::make_msg<SDK::Message::RequestGlanceConfig>(mKernel);
    if (!config || !config.send(200) || !config.ok() || config->width <= 0
        || config->height < 60 || config->maxControls < 3) return false;
    const auto width = static_cast<uint16_t>(config->width);
    mForm.setWidth(width);
    mForm.setHeight(config->height);

    const auto center = GlanceAlignH_t::GLANCE_ALIGN_H_CENTER;
    const auto regular = GlanceFont_t::GLANCE_FONT_POPPINS_REGULAR_18;
    auto title = mForm.createText();
    title.pos({0, 0}, {width, 20}).alignment(center).font(regular)
        .color(GlanceColor_t::GLANCE_COLOR_TEAL).setText("Watch Temp");
    mValue = mForm.createText();
    mValue.pos({0, 20}, {width, 20}).alignment(center).font(regular)
        .color(GlanceColor_t::GLANCE_COLOR_WHITE);
    mChange = mForm.createText();
    mChange.pos({0, 40}, {width, 20}).alignment(center).font(regular)
        .color(GlanceColor_t::GLANCE_COLOR_WHITE);
    return true;
}

void Service::refresh()
{
    constexpr uint32_t staleAfterMs = 10000;
    const uint32_t now = mKernel.sys.getTimeMs();
    if (!mSensor.isConnected()) {
        mValue.setText("Sensor unavailable");
        mChange.setText("");
    } else if (!mHasReading) {
        mValue.setText(now - mOpenedMs < staleAfterMs ? "Waiting for sensor" : "No reading");
        mChange.setText("");
    } else {
        char text[GLANCE_TEXT_SIZE];
        const int magnitude = mLatestTenths < 0 ? -mLatestTenths : mLatestTenths;
        std::snprintf(text, sizeof(text), "%s%d.%d C", mLatestTenths < 0 ? "-" : "",
            magnitude / 10, magnitude % 10);
        mValue.setText(text);
        if (now - mLastReadingMs >= staleAfterMs) {
            mChange.setText("Reading stale");
        } else {
            const int delta = mLatestTenths - mBaselineTenths;
            const int absolute = delta < 0 ? -delta : delta;
            std::snprintf(text, sizeof(text), "%s%d.%d C since open", delta < 0 ? "-" : delta > 0 ? "+" : "",
                absolute / 10, absolute % 10);
            mChange.setText(text);
        }
    }

    if (auto update = SDK::make_msg<SDK::Message::RequestGlanceUpdate>(mKernel)) {
        update->name = APP_NAME;
        update->controls = mForm.data();
        update->controlsNumber = static_cast<uint32_t>(mForm.size());
        update.send(200);
    }
}
