#pragma once
#include "Sense.hpp"
#include "SDK/Fit/FitWriter.hpp"
#include <cstdio>

namespace Sense {
using FS=SDK::Interface::IFileSystem;
inline bool writeFile(FS& fs,const char* path,const void* data,size_t n) {
    auto file=fs.file(path);
    size_t written=0;
    return file && file->open(true,true) &&
           file->write(static_cast<const char*>(data),n,written) && written==n &&
           file->flush() && file->close();
}
struct Stored {
    uint32_t version=1;
    Model model{};
    uint32_t checksum=0;
    uint32_t hash() const {
        uint32_t h=2166136261u;
        auto p=reinterpret_cast<const uint8_t*>(&model);
        for (size_t i=0;i<sizeof(model);++i) h=(h^p[i])*16777619u;
        return h;
    }
};
inline bool loadModel(FS& fs, Model& model) {
    if (!fs.exist("learn.bin")) return true;
    auto f=fs.file("learn.bin");
    Stored s{};
    size_t n=0;
    if (!f || !f->open() || f->size()!=sizeof(s) ||
        !f->read(reinterpret_cast<char*>(&s),sizeof(s),n) || n!=sizeof(s) ||
        s.version!=1 || s.checksum!=s.hash()) return false;
    model=s.model;
    return true;
}
inline bool storeModel(FS& fs,const Model& model) {
    Stored s{};
    s.model=model;
    s.checksum=s.hash();
    return writeFile(fs,"learn.bin",&s,sizeof(s));
}

// FIT activity, timer events, timestamped motion windows and one session/lap.
// No GPS, power, HR or cadence is inferred from pattern frequency.
inline bool exportFit(FS& fs,const Session& s,uint32_t utc) {
    if (utc<1577836800 || s.label==Unknown || s.label>=Count || !s.duration) return false;
    char path[48];
    // Firmware 1.7.0's activity registry matches the literal /Activity/ prefix.
    if (!fs.exist("/Activity") && !fs.mkdir("/Activity")) return false;
    std::snprintf(path,sizeof(path),"/Activity/activity_%lu.fit",(unsigned long)utc);
    if (fs.exist(path)) return false;
    auto file=fs.file("saving.tmp");
    if (!file || !file->open(true,true)) return false;
    using B=SDK::Fit::BaseType;
    SDK::Fit::FitWriter fit(*file);
    constexpr uint8_t sports[]={0,15,15,11,1,2,17,0};
    const uint8_t sport=sports[s.label], sub=s.label==IndoorRow?14:0;
    const uint32_t start=utc-631065600u, end=start+s.duration, ms=s.duration*1000;
    fit.begin(2180);
    fit.defineMessage(0,0,{{0,B::Enum},{1,B::UInt16},{2,B::UInt16},{4,B::UInt32}});
    fit.data(0).u8(4).u16(255).u16(1).u32(start).write();
    fit.defineMessage(1,21,{{253,B::UInt32},{0,B::Enum},{1,B::Enum}});
    fit.data(1).u32(start).u8(0).u8(0).write();
    fit.defineMessage(2,20,{{253,B::UInt32}});
    fit.data(2).u32(start).write();
    for (unsigned i=0;i<s.size && (i+1)*seconds<s.duration;++i)
        fit.data(2).u32(start+(i+1)*seconds).write();
    fit.data(2).u32(end).write();
    fit.data(1).u32(end).u8(0).u8(4).write();
    fit.defineMessage(3,19,{{254,B::UInt16},{253,B::UInt32},{2,B::UInt32},
        {7,B::UInt32},{8,B::UInt32},{25,B::Enum}});
    fit.data(3).u16(0).u32(end).u32(start).u32(ms).u32(ms).u8(sport).write();
    fit.defineMessage(4,18,{{254,B::UInt16},{253,B::UInt32},{2,B::UInt32},
        {5,B::Enum},{6,B::Enum},{7,B::UInt32},{8,B::UInt32},{25,B::UInt16},{26,B::UInt16}});
    fit.data(4).u16(0).u32(end).u32(start).u8(sport).u8(sub).u32(ms).u32(ms).u16(0).u16(1).write();
    fit.defineMessage(5,34,{{253,B::UInt32},{0,B::UInt32},{1,B::UInt16},{2,B::Enum},{3,B::Enum},{4,B::Enum}});
    fit.data(5).u32(end).u32(ms).u16(1).u8(0).u8(26).u8(1).write();
    return fit.ok() && fit.finish() && file->close() && fs.rename("saving.tmp",path);
}
}
