#include "GuiSys/CGuiTableGroup.hpp"
#ifdef TARGET_PC
#include "port_debug.h"
#include "port_menu_stick.h"
#endif

CGuiTableGroup::CRepeatState::CRepeatState() : x0_timer(0.f) {}

const bool CGuiTableGroup::CRepeatState::Update(float dt, bool state) {
#ifdef TARGET_PC
  // Port: sooner than the game's 0.6 s, and rows one can read (port_menu_stick.h).
  if (!PortDebug::OriginalExperience()) {
    if (!state) {
      x0_timer = 0.f;
      mPortSteps = 0;
      return false;
    }
    x0_timer -= dt;
    if (mPortSteps != 0 && x0_timer > 0.f) {
      return false;
    }
    x0_timer = PortMenuStick::RepeatDelay(++mPortSteps);
    return true;
  }
#endif
  bool ret = false;
  if (x0_timer == 0.f) {
    if (state) {
      x0_timer = 0.6f;
      ret = true;
    }
  } else {
    if (state) {
      x0_timer -= dt;
      if (x0_timer <= 0.f) {
        x0_timer = 0.05f;
        ret = true;
      }
    } else {
      x0_timer = 0.f;
    }
  }
  return ret;
}
