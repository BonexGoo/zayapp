#pragma once
#include <cmath>
#include <cstdint>

namespace BOSS { namespace PointerArea {
enum class Phase { Idle, Pressed, Dragging, Released, Canceled };
struct State {
    Phase phase=Phase::Idle;
    bool down=false,dragged=false;
    double click_x=0,click_y=0,drag_x=0,drag_y=0;
    std::uint64_t sequence=0;
    void Press(double x,double y) {
        down=true;dragged=false;click_x=drag_x=x;click_y=drag_y=y;
        phase=Phase::Pressed;++sequence;
    }
    bool Move(double x,double y,double threshold) {
        if(!down)return false;
        drag_x=x;drag_y=y;
        if(std::hypot(x-click_x,y-click_y)>threshold)dragged=true;
        phase=dragged?Phase::Dragging:Phase::Pressed;++sequence;return true;
    }
    bool Release(double x,double y,double threshold,bool canceled) {
        if(!down)return false;
        Move(x,y,threshold);down=false;
        phase=canceled?Phase::Canceled:Phase::Released;return true;
    }
    bool Cancel() {
        if(!down)return false;
        down=false;phase=Phase::Canceled;++sequence;return true;
    }
};
inline const char* Name(Phase phase) {
    switch(phase) {
    case Phase::Pressed:return "pressed";
    case Phase::Dragging:return "dragging";
    case Phase::Released:return "released";
    case Phase::Canceled:return "canceled";
    default:return "idle";
    }
}
} }
