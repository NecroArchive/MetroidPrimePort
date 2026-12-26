#ifndef _CPORTVROPTIONSSCREEN
#define _CPORTVROPTIONSSCREEN

#include "Kyoto/Audio/CSfxHandle.hpp"
#include "MetroidPrime/CPauseScreenBase.hpp"

#include <memory>
#include <optional>

class CPortHelmetDoll;
namespace PortVr {
struct PortVrSettings;
namespace VrOptions {
struct Option;
}
} // namespace PortVr

// PrimedGun: the pause menu's VR Options, next to Options while the headset runs: the VR menu's
// everyday settings (vr/vr_options.h) the way Options shows its own, with a sentence for each and
// Samus's helmet in the middle.
class CPortVrOptionsScreen : public CPauseScreenBase {
public:
  CPortVrOptionsScreen(const CStateManager& mgr, CGuiFrame& frame, const CStringTable& pauseStrg);
  ~CPortVrOptionsScreen() override;

  // Whether the pause menu has this screen now, and its name beside the L and R buttons.
  static bool Offered();
  static const wchar_t* Name();

  void Update(float dt, CRandom16& rand, CArchitectureQueue& queue) override;
  void Touch() override;
  void ProcessInput(const CFinalInput& input) override;
  void Draw(float transInterp, float totalAlpha, float yOff) const override;
  bool VReady() const override { return true; }
  void VActivate() override;
  void RightTableSelectionChanged(int oldSel, int newSel) override;
  void ChangedMode(EMode oldMode) override;
  void UpdateRightTable() override;
  bool ShouldRightTableAdvance() override { return false; }
  uint GetRightTableCount() const override;
  void PortPointerInput(CFinalInput& input) override;

private:
  int Page() const;
  // The selected row's option; null for Restore Defaults.
  const PortVr::VrOptions::Option* Selected() const;
  void UpdateTitles();
  void HideWidgets();
  void ShowOption();
  void ShowText();
  void OnSliderChanged(CGuiSliderGroup* caller, float value);
  void OnChoiceChanged(CGuiTableGroup* caller, int oldSel);
  void SetPosition(int position);
  void ApplyPending();
  void Store(const PortVr::PortVrSettings& settings);
  void Press();

  std::unique_ptr< CPortHelmetDoll > mHelmet;
  CSfxHandle mSliderSfx;
  float mOptionAlpha = 0.f; // the option in the middle, over the helmet
  bool mInOption = false;
  const PortVr::VrOptions::Option* mShown = nullptr;
  // The settings on show: the VR menu may change them meanwhile.
  std::unique_ptr< PortVr::PortVrSettings > mSettings;
  // A position the headset takes a moment for, put in place once the player stops there.
  std::optional< int > mPending;
  float mPendingTime = 0.f;
};

#endif // _CPORTVROPTIONSSCREEN
