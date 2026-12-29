#include "Storage.hpp"
#include "FakeFileSystem.hpp"
#include "SDK/Fit/FitCrc.hpp"
#include <cassert>
#include <fstream>

using namespace Sense;

Feature wave(float rate) {
    Point window[samples]{};
    for (unsigned i=0;i<samples;++i) {
        float angle=6.2831853f*i*rate/750;
        window[i]={2*std::sin(angle),std::cos(angle),9.81f};
    }
    return extract(window);
}

int main(int argc,char** argv) {
    Session s{};
    Model model{};
    auto row=wave(24);
    assert(row.active() && std::abs(row.rhythm-24)<=1);
    assert(!wave(0).active());
    for (int i=0;i<4;++i) assert(!s.add(row,i*16000,model,Unknown));
    assert(!s.add(wave(0),64000,model,Unknown) && s.size==0);
    for (int i=0;i<5;++i) assert(s.add(row,80000+i*16000,model,Unknown)==(i==4));
    assert(s.mode==Prompt && s.label==Unknown);
    s.start(OutdoorRow,178000);
    assert(s.startMs==80000 && s.size==5 && s.label==OutdoorRow);
    s.duration=(200000-s.startMs)/1000;
    SDK::Test::FakeFileSystem fs;
    model.teach(s.label,s.prototype());
    assert(storeModel(fs,model));
    Model restored{};
    assert(loadModel(fs,restored));
    assert(restored.predict(wave(25))==OutdoorRow);
    assert(restored.predict(wave(100))==Unknown);
    restored.teach(IndoorRow,row);
    assert(restored.predict(row)==Unknown);
    fs.seedFile("learn.bin","short");
    assert(!loadModel(fs,restored));
    assert(exportFit(fs,s,1797000000));
    assert(!exportFit(fs,s,1797000000));
    auto fit=fs.fileContents("/Activity/activity_1797000000.fit");
    assert(fit.substr(8,4)==".FIT" && !SDK::Fit::fitCrcUpdate(0,fit.data(),fit.size()));
    if (argc==2) std::ofstream(argv[1],std::ios::binary)<<fit;
    s.reset();
    s.start(IndoorRow,5000);
    assert(s.startMs==5000 && s.size==0 && s.prototype().active()==false);
}
