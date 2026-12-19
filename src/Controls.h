#pragma once
#include <stdint.h>

class Button {
 public:
  enum Event { Idle, Press, Tap, Hold };
  Event update(bool down,uint32_t now) {
    if (down!=raw) { raw=down; edge=now; }
    if (raw!=stable && now-edge>=30) {
      stable=raw;
      if (stable) {
        started=edge;
        held=false;
        return Press;
      }
      if (!held) return edge-started>=5000?Hold:Tap;
    }
    if (stable && raw && !held && now-started>=5000) {
      held=true;
      return Hold;
    }
    return Idle;
  }
  bool pressed() const { return stable; }
 private:
  bool raw=false,stable=false,held=false;
  uint32_t edge=0,started=0;
};

struct Controls {
  Button snooze,next,stop;
  bool network=false;
  uint32_t opened=0;
  bool waking=false;
  uint32_t wakeStart=0;
  bool awake(uint32_t now,bool pressed) {
    if (pressed) { wakeStart=now; waking=true; }
    if (now-wakeStart>=15000) waking=false;
    return waking;
  }
  enum Navigation { None, Advance, Redraw };
  Navigation navigate(bool down,uint32_t now,bool busy) {
    auto action=next.update(down,now);
    if (busy) {
      network=false;
      return None;
    }
    if (action==Button::Hold) {
      network=true;
      opened=now;
      return Redraw;
    }
    if (network && (action==Button::Tap || now-opened>=30000)) {
      network=false;
      return Redraw;
    }
    return action==Button::Tap?Advance:None;
  }
};
