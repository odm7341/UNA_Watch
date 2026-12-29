#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace Sense {
enum Kind : uint8_t { Unknown, IndoorRow, OutdoorRow, Walk, Run, Cycle, Hike, Other, Count };
enum Mode : uint8_t { Ready, Prompt, Recording, Saved, Failed };
constexpr unsigned seconds = 16, samples = 200; // 12.5 Hz
struct Point { float x, y, z; };
struct Feature {
    uint8_t rhythm, regularity, intensity, x, y, jerk;
    bool active() const { return intensity >= 7 && regularity >= 48 && rhythm >= 13; }
};
inline float dot(Point a, Point b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Point diff(Point a, Point b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline uint8_t quant(float x) { return uint8_t(std::min(255.f, std::max(0.f,x+0.5f))); }

// Remove gravity and correlate all three axes. Peak lag is a repeating
// wrist pattern, not necessarily one stroke (or one step).
inline Feature extract(Point (&p)[samples]) {
    Point mean{};
    for (auto a : p) {
        mean.x += a.x/samples; mean.y += a.y/samples; mean.z += a.z/samples;
    }
    float xx=0, yy=0, energy=0, change=0;
    for (unsigned i=0; i<samples; ++i) {
        auto a = p[i] = diff(p[i],mean);
        xx += a.x*a.x; yy += a.y*a.y; energy += dot(a,a);
        if (i) {
            auto delta = diff(a,p[i-1]);
            change += dot(delta,delta);
        }
    }
    if (!(energy > 1.f)) return {};
    float best=0;
    unsigned period=0;
    // Skip the initial correlation lobe for slowly varying movements.
    bool crossed=false;
    for (unsigned lag=1; lag<=57; ++lag) {
        float cross=0, left=0, right=0;
        for (unsigned i=lag; i<samples; ++i) {
            cross += dot(p[i],p[i-lag]);
            left += dot(p[i],p[i]); right += dot(p[i-lag],p[i-lag]);
        }
        const float match = 2*cross/(left+right);
        if (match < 0.15f) crossed=true;
        if (crossed && lag>=4 && match>best+0.04f) { best=match; period=lag; }
    }
    return {quant(period ? 750.f/period : 0),quant(best*100),quant(std::sqrt(energy/samples)*20),
            quant(100*xx/energy),quant(100*yy/energy),quant(50*change/energy)};
}

struct Model {
    // Keep the latest four independent session prototypes per label.
    Feature examples[Count][4]{};
    uint8_t next[Count]{};
    void teach(Kind k, Feature f) {
        if (k==Unknown || k>=Count || !f.active()) return;
        examples[k][next[k]++ % 4]=f;
    }
    static float distance(Feature a, Feature b) {
        auto sq=[](float v){return v*v;};
        return sq((a.rhythm-b.rhythm)/(6.f+0.12f*a.rhythm)) +
               sq((a.intensity-b.intensity)/25.f) + sq((a.jerk-b.jerk)/18.f) +
               sq((a.x-b.x)/25.f) + sq((a.y-b.y)/25.f);
    }
    Kind predict(Feature f) const {
        float first=1000, second=1000;
        Kind choice=Unknown;
        for (unsigned k=1;k<Count;++k) {
            float nearest=1000;
            for (auto e: examples[k]) if (e.active()) nearest=std::min(nearest,distance(f,e));
            if (nearest<first) { second=first; first=nearest; choice=Kind(k); }
            else second=std::min(second,nearest);
        }
        return first<3.f && second-first>0.65f ? choice : Unknown;
    }
};

struct Session {
    static constexpr unsigned capacity=900; // 4 h of compact motion history
    Feature frames[capacity]{};
    uint16_t size=0;
    uint32_t startMs=0;
    uint32_t duration=0;
    Mode mode=Ready;
    Kind label=Unknown;
    uint8_t quiet=0;

    void reset() { size=0; quiet=0; mode=Ready; label=Unknown; duration=0; }
    // A representative repeating pattern, independent of pauses and outliers.
    Feature prototype() const {
        Feature pool[15]{};
        unsigned n=0;
        for (unsigned i=0; i<size && n<15; ++i)
            if (frames[i].active()) pool[n++]=frames[i];
        if (n<3) return {};
        float best=1e9f;
        Feature result{};
        for (unsigned i=0;i<n;++i) {
            float sum=0;
            for (unsigned j=0;j<n;++j) sum+=std::min(10.f,Model::distance(pool[i],pool[j]));
            if (sum<best) {best=sum; result=pool[i];}
        }
        return result;
    }
    bool add(Feature f,uint32_t windowStart,const Model& model,Kind hardware) {
        if (mode==Saved || mode==Failed || size==capacity) return false;
        if (mode==Ready && (!f.active() || (size && std::abs(f.rhythm-frames[size-1].rhythm)>
                                      6+frames[size-1].rhythm/3))) {
            size=0;
            if (!f.active()) return false;
        }
        if (!size && mode==Ready) startMs=windowStart;
        frames[size++]=f;
        quiet=f.active()?0:std::min(255,int(quiet)+1);
        if (mode==Ready && size>=5) {
            mode=Prompt;
            label=model.predict(prototype());
            if (label==Unknown && (hardware==Walk || hardware==Run)) label=hardware;
            return true;
        }
        return false;
    }
    void start(Kind k,uint32_t now) {
        if (mode==Ready) {reset(); startMs=now;}
        label=k; mode=Recording;
    }
};
}
