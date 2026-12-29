#pragma once
#include "Sense.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Messages/CommandMessages.hpp"

namespace Sense {
constexpr const char* names[]={"Choose type","Indoor row","Outdoor row","Walking","Running","Cycling","Hiking","Other"};
enum Action : uint8_t { Query, Accept, Reject, Finish };
struct Command : SDK::MessageBase {
    Action action;
    Kind kind;
    Mode expected;
    Command(Action a, Kind k, Mode m): MessageBase(1),action(a),kind(k),expected(m) {}
};
struct View {
    Mode mode=Ready;
    Kind kind=Unknown;
    bool sensorError=false, learnError=false;
    uint32_t elapsed=0;
};
struct Update : SDK::MessageBase {
    View view;
    explicit Update(View v): MessageBase(2),view(v) {}
};
}
