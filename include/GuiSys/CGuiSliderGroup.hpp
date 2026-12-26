#ifndef _CGUISLIDERGROUP
#define _CGUISLIDERGROUP

#include "GuiSys/CGuiCompoundWidget.hpp"
#include "Kyoto/TFunctor.hpp"
#include "rstl/reserved_vector.hpp"

class CGuiFunctionDef;
class CGuiControllerInfo;

class CGuiSliderGroup : public CGuiCompoundWidget {
public:
  enum EState { kS_None, kS_Decreasing, kS_Increasing };

  ~CGuiSliderGroup() {}
  FourCC GetWidgetTypeID() const override { return 'SLGP'; }
  void Update(float dt) override;
  void ProcessUserInput(const CFinalInput& input) override;
  bool AddWorkerWidget(CGuiWidget* worker) override;
  CGuiWidget* GetWorkerWidget(int id) override;

  CGuiSliderGroup(const CGuiWidgetParms& parms, float min, float max, float cur, float increment);
  static CGuiWidget* Create(CGuiFrame* frame, CInputStream& in, CSimplePool* sp);

  void SetSelectionChangedCallback(
      const TFunctor2< CGuiSliderGroup* const, const float >& callback);
  int MAF_Decrement(CGuiFunctionDef* func, CGuiControllerInfo* info);
  int MAF_Increment(CGuiFunctionDef* func, CGuiControllerInfo* info);
  void SetIncrement(float increment);
  void SetMinVal(float min);
  void SetMaxVal(float max);
  void SetCurVal(float cur);
  float GetCurVal() const { return xc0_roundedCurVal; }
  EState GetState() const { return xf0_state; }
#ifdef TARGET_PC
  // Jumps to the increment nearest fraction (0..1) of the range, firing the
  // change callback as a pad step would.
  void PortSetFraction(float fraction);
  // A press moves it by one increment at once, held it steps on (port_menu_stick.h), as a list
  // does. The game's own slides from end to end in a second, whatever its range: one with few steps
  // answers a press late and overshoots. On by itself for those; `stepped` asks for it.
  void PortSetStepped(bool stepped) { mPortStepped = stepped; }
#endif

private:
  float xb8_minVal;
  float xbc_maxVal;
  float xc0_roundedCurVal;
  float xc4_curVal;
  float xc8_increment;
  rstl::reserved_vector< CGuiWidget*, 2 > xcc_sliderRangeWidgets;
  TFunctor2< CGuiSliderGroup* const, const float > xd8_changeCallback;
  EState xf0_state;
  bool xf4_24_inputPending : 1;
#ifdef TARGET_PC
  bool PortStep(float dt); // false when it slides as the game's

  bool mPortStepped = false;
  EState mPortHeld = kS_None;
  int mPortSteps = 0;     // since it was pressed
  float mPortWait = 0.f;  // until the next
  float mPortShown = 0.f; // the state says it moves for a moment after each: the sliding sound
#endif
};

CHECK_SIZEOF(CGuiSliderGroup, 0xf8)

#endif // _CGUISLIDERGROUP
