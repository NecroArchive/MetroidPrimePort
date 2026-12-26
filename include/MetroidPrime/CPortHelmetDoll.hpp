#ifndef _CPORTHELMETDOLL
#define _CPORTHELMETDOLL

#include "Kyoto/TToken.hpp"

#include "rstl/single_ptr.hpp"
#include "rstl/vector.hpp"

#include <optional>

class CActorLights;
class CLight;

// PrimedGun: Samus's helmet turning in the middle of the pause menu's VR Options, as the GameCube
// does in Options (CGameCubeDoll): the helmet of the suit she wears, cut from the inventory's model
// of it (port_helmet_model.h), with the inventory's visor in it, its glass made solid.
class CPortHelmetDoll {
public:
  // `suit` as the inventory's doll takes it: the current suit, past the first four with the Fusion
  // Suit.
  explicit CPortHelmetDoll(int suit);
  ~CPortHelmetDoll();

  void Update(float dt);
  void Touch();
  void Draw(float alpha) const;

private:
  bool CheckLoadComplete();

  int mSuit;
  CToken mSuits;
  std::optional< CToken > mHelmet;
  std::optional< CToken > mVisor;
  rstl::vector< CLight > mLights;
  rstl::single_ptr< CActorLights > mActorLights;
  float mFader = 0.f;
  float mTurn;
  bool mLoaded = false;
  bool mMissing = false; // the disc's suits are not what the helmet is cut from
};

#endif // _CPORTHELMETDOLL
