#include "Service.hpp"
#include "Storage.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserAccelerometer.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserMotionDetect.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserActivityRecognition.hpp"
#include <ctime>

using namespace Sense;

void Service::publish() {
    if (!gui) return;
    const uint32_t now=kernel.sys.getTimeMs();
    const bool live=session.mode==Prompt || session.mode==Recording;
    View v{session.mode,session.label,sensorError,learnError,
           live?(now-session.startMs)/1000:session.duration};
    if (SDK::send_msg<Update>(kernel,v)) lastPublish=now;
}

void Service::beginSampling() {
    if (accel.isConnected()) return;
    used=misses=lastSample=0;
    sensorError=!accel.connect();
    if (sensorError) cooldown=kernel.sys.getTimeMs()+60000;
}

void Service::pause(uint32_t delay) {
    if (accel.isConnected()) accel.disconnect();
    used=misses=lastSample=0;
    cooldown=kernel.sys.getTimeMs()+delay;
}

void Service::save() {
    if (session.mode!=Failed) {
        session.duration=std::max<uint32_t>(1,(kernel.sys.getTimeMs()-session.startMs)/1000u);
        pause(300000);
    }
    if (!exportFit(kernel.fs,session,startUtc)) {
        session.mode=Failed;
        return;
    }
    session.mode=Saved;
    // Keep the captured windows, including the pre-confirmation segment.
    char path[48];
    std::snprintf(path,sizeof(path),"motion_%lu_%u.bin",(unsigned long)startUtc,unsigned(session.label));
    learnError=!writeFile(kernel.fs,path,session.frames,session.size*sizeof(Feature));
    auto example=session.prototype();
    if (example.active()) {
        model.teach(session.label,example);
        if (!storeModel(kernel.fs,model)) learnError=true;
    }
}

void Service::command(const Command& c) {
    const uint32_t now=kernel.sys.getTimeMs();
    if (c.expected==session.mode) {
        if (c.action==Accept && (session.mode==Ready || session.mode==Prompt)
            && c.kind>Unknown && c.kind<Count) {
            if (session.mode==Ready) {
                startUtc=uint32_t(time(nullptr));
                used=0;
                cooldown=0;
                beginSampling();
            }
            session.start(c.kind,now);
        } else if (c.action==Finish && (session.mode==Recording || session.mode==Failed)) {
            save();
        } else if (c.action==Reject && session.mode!=Recording) {
            session.reset();
            pause(300000);
        }
    }
    publish();
}

void Service::sample(Point p,uint32_t stamp) {
    if (session.mode==Saved || session.mode==Failed) return;
    if (used && stamp-lastSample>400) {
        used=0;
        if (session.mode==Ready) session.reset();
    }
    lastSample=stamp;
    points[used++]=p;
    if (used<samples) return;
    used=0;
    const uint32_t now=kernel.sys.getTimeMs();
    auto f=extract(points);
    // Sensor batches can be delayed, so use the first window's start tick
    // rather than the time the prompt is accepted.
    if (session.add(f,now-seconds*1000,model,hardware)) {
        startUtc=uint32_t(time(nullptr))-(now-session.startMs)/1000;
        if (!gui) SDK::send_msg<SDK::Message::RequestAppRunGui>(kernel);
        if (auto buzz=SDK::make_msg<SDK::Message::RequestVibroPlay>(kernel)) {
            buzz->notesCount=1;
            buzz->notes[0].effect=1;
            buzz.send();
        }
        publish();
    }
    if (session.mode==Ready) {
        if (!session.size) ++misses;
        else misses=0;
        if (misses>=2) pause(60000);
    } else if (session.mode==Prompt && (session.quiet>=5 || now-session.startMs>=600000)) {
        session.reset();
        pause(300000);
        publish();
    }
}

void Service::handle(SDK::Message::Sensor::EventData& e) {
    SDK::Sensor::DataBatch batch(e.data,e.count,e.stride);
    using Motion=SDK::SensorDataParser::MotionDetect;
    using AR=SDK::SensorDataParser::ActivityRecognition;
    for (uint16_t i=0;i<batch.size();++i) {
        if (motion.matchesDriver(e.handle)) {
            Motion m(batch[i]);
            if (m.isDataValid()) moving=m.getID()==Motion::Motion::MOTION ||
                                         m.getID()==Motion::Motion::SIG_MOTION;
        } else if (activity.matchesDriver(e.handle)) {
            AR a(batch[i]);
            if (a.isDataValid()) {
                hardware=a.getID()==AR::Activity::WALKING ? Walk :
                         a.getID()==AR::Activity::RUNNING ? Run : Unknown;
            }
        } else if (accel.isConnected() && accel.matchesDriver(e.handle)) {
            SDK::SensorDataParser::Accelerometer a(batch[i]);
            Point p{};
            if (a.getXYZ(p.x,p.y,p.z) && std::isfinite(dot(p,p))) sample(p,a.getTimestamp());
        }
    }
}

void Service::run() {
    learnError=!loadModel(kernel.fs,model);
    const bool motionOK=motion.connect();
    const bool activityOK=activity.connect();
    sensorError=!motionOK && !activityOK;
    for (;;) {
        uint32_t now=kernel.sys.getTimeMs();
        uint32_t wait=gui?1000u:UINT32_MAX;
        if (session.mode==Ready && (moving || hardware!=Unknown) && !accel.isConnected()) {
            if (!cooldown || int32_t(now-cooldown)>=0) beginSampling();
            if (!accel.isConnected()) wait=std::min(wait,uint32_t(cooldown-now));
        }
        SDK::MessageBase* msg=nullptr;
        if (kernel.comm.getMessage(msg,wait)) {
            switch (msg->getType()) {
            case SDK::MessageType::COMMAND_APP_STOP:
                kernel.comm.releaseMessage(msg);
                if (session.mode==Recording) save();
                if (accel.isConnected()) accel.disconnect();
                if (motionOK) motion.disconnect();
                if (activityOK) activity.disconnect();
                return;
            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                gui=true; publish(); break;
            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                gui=false;
                if (session.mode==Saved) session.reset();
                break;
            case SDK::MessageType::EVENT_SENSOR_LAYER_DATA:
                handle(*static_cast<SDK::Message::Sensor::EventData*>(msg)); break;
            case 1: command(*static_cast<Command*>(msg)); break;
            default: break;
            }
            kernel.comm.releaseMessage(msg);
        }
        now=kernel.sys.getTimeMs();
        if (gui && now-lastPublish>=1000) publish();
    }
}
