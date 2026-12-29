#include "Gui.hpp"
#include "SDK/GUI/Button.hpp"
#include <cstdio>
#include <cstring>
using namespace Sense;

// Five columns per glyph, low bit first. ABGR2222 display.
namespace {
constexpr uint8_t white=0xff, mint=0xec, gold=0xcb;
constexpr uint8_t font[][5]={
    {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
    {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,50},{1,113,9,5,3},
    {54,73,73,73,54},{38,73,73,73,62},
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67},{0,0,54,0,0},{0,0,0,0,0}
};
}

void Gui::text(int y,const char* s,int scale,uint8_t color) {
    int x=120-int(std::strlen(s))*3*scale;
    for (;*s;++s,x+=6*scale) {
        char c=*s;
        if(c>='a' && c<='z') c-=32;
        unsigned id=c>='A' && c<='Z'?10+c-'A':c>='0' && c<='9'?c-'0':c==':'?36:37;
        for (int dx=0;dx<5*scale;++dx)
            for (int dy=0;dy<7*scale;++dy)
                if (x+dx>=0 && x+dx<240 && (font[id][dx/scale] & (1<<(dy/scale))))
                    pixels[240*(y+dy)+x+dx]=color;
    }
}

void Gui::render() {
    std::memset(pixels,0xc0,sizeof(pixels));
    auto m=view.mode;
    bool picking=m==Ready || m==Prompt;
    text(24,!ready?"Loading":m==Ready?"Manual start":m==Prompt?"Workout found":
         m==Saved?"Saved":m==Failed?"Save failed":finishing?"Finish":"Recording",2,mint);
    char buf[24];
    unsigned t=view.elapsed;
    std::snprintf(buf,sizeof(buf),"%02u:%02u:%02u",t/3600,(t/60)%60,t%60);
    text(46,buf,3,white);
    if (!ready) return;
    auto k=picking?selected:view.kind;
    if (picking) {
        text(78,names[k<=1?Count-1:k-1],2,0xea);
        text(100,names[k],3,white);
        text(129,names[k==Count-1?1:k+1],2,0xea);
        text(151,view.sensorError?"Sensor error":"L1 prev   L2 next",2,gold);
        text(173,k==Unknown?"Select activity":m==Prompt?"R1 include start":"R1 start now",2,mint);
        text(194,m==Prompt?"R2 dismiss":"R2 close",2,white);
    } else {
        text(101,names[k],std::strlen(names[k])<=9?4:3,white);
        text(139,m==Saved?(view.learnError?"Check storage":"FIT saved"):
            m==Failed?"Check storage":view.sensorError?"No samples":"Workout timer",2,gold);
        text(167,m==Saved?"":m==Failed?"R1 retry":finishing?"R1 save":"R1 finish",2,mint);
        text(193,finishing?"R2 cancel":m==Recording?"R2 hide":"R2 close",2,white);
    }
}

bool Gui::customMessageHandler(SDK::MessageBase* msg) {
    if (msg->getType()!=2) return false;
    auto next=static_cast<Update*>(msg)->view;
    if (!ready || next.mode!=view.mode) {
        selected=next.kind==Unknown && next.mode==Ready?IndoorRow:next.kind;
        finishing=false;
    }
    dirty |= !ready || next.mode!=view.mode || next.elapsed!=view.elapsed ||
             next.sensorError!=view.sensorError || next.learnError!=view.learnError;
    ready=true;
    view=next;
    return true;
}

void Gui::key(uint8_t code) {
    namespace B=SDK::GUI::Button;
    bool picking=view.mode==Ready || view.mode==Prompt;
    if (code==B::R2) {
        if (finishing) {finishing=false;dirty=true;return;}
        if (ready && view.mode==Prompt)
            SDK::send_msg<Command>(kernel,Reject,Unknown,view.mode);
        kernel.sys.exit();
    } else if (ready && picking && (code==B::L1 || code==B::L2)) {
        selected=selected==Unknown ? (code==B::L1?Other:IndoorRow) :
            Kind(1+(selected-1+(code==B::L1?Count-2:1))%(Count-1));
        dirty=true;
    } else if (ready && code==B::R1) {
        if (picking && selected!=Unknown) SDK::send_msg<Command>(kernel,Accept,selected,view.mode);
        else if (view.mode==Recording && !finishing) {finishing=true;dirty=true;}
        else if (view.mode==Recording || view.mode==Failed)
            SDK::send_msg<Command>(kernel,Finish,Unknown,view.mode);
    }
}

void Gui::onResume() {
    dirty=true;
    SDK::send_msg<Command>(kernel,Query,Unknown,view.mode);
}
void Gui::run() {
    auto& pump=SDK::GuiCommandProcessor::GetInstance();
    pump.setAppLifeCycleCallback(this);
    pump.setCustomMessageHandler(this);
    while (!pump.waitForFrameTick()) {
        pump.callCustomMessageHandler();
        uint8_t code;
        while (pump.getKeySample(code)) key(code);
        if (dirty) { render(); pump.writeDisplayFrameBuffer(pixels); dirty=false; }
    }
}
