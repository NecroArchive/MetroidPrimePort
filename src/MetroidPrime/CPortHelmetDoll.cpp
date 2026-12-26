#include "MetroidPrime/CPortHelmetDoll.hpp"

#ifdef TARGET_PC
#include "MetroidPrime/CActorLights.hpp"
#include "MetroidPrime/CSamusDoll.hpp"
#include "MetroidPrime/Cameras/CGameCamera.hpp"

#include "Kyoto/Animation/CAnimCharacterSet.hpp"
#include "Kyoto/CResFactory.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CLight.hpp"
#include "Kyoto/Graphics/CModel.hpp"
#include "Kyoto/Graphics/CModelFlags.hpp"
#include "Kyoto/Math/CMath.hpp"
#include "Kyoto/Math/CRelAngle.hpp"
#include "MetaRender/CCubeRenderer.hpp"

#include "port_custom_res.h"
#include "rstl/math.hpp"
#include "vr/vr_model_mirror.h"
#include "vr/vr_view.h"

namespace {
const float kSize = 2.4f;         // of a helmet some 25 cm across, two metres away
const float kGlass = 0.6f;        // of the visor's color, meant to be a quarter solid: whole, it glares
const float kTilt = 6.f;          // degrees, the top toward the player
const float kFirstTurn = 150.f;   // degrees: it looks past the player's shoulder when it appears
const float kTurnSpeed = 20.f;    // degrees a second
} // namespace

CPortHelmetDoll::CPortHelmetDoll(int suit)
: mSuit(suit)
, mSuits(gpSimplePool->GetObj("ANCS_ItemScreenSamus"))
, mLights(1, CLight::BuildDirectional(CVector3f::Forward(), CColor(0xffffffff)),
          rstl::rmemory_allocator())
, mActorLights(rs_new CActorLights(8, CVector3f::Zero(), 4, 4,
                                   CActorLights::kDefaultPositionUpdateThreshold, false, false,
                                   false))
, mTurn(kFirstTurn) {
  mSuits.Lock();
}

CPortHelmetDoll::~CPortHelmetDoll() {}

bool CPortHelmetDoll::CheckLoadComplete() {
  if (mLoaded || mMissing) {
    return mLoaded;
  }
  if (!mSuits.IsLoaded()) {
    return false;
  }
  if (!mHelmet) {
    // The files the suit's character is made of, for the helmet to be cut from.
    const uint32_t id = PortCustomRes::kHelmetCmdl + mSuit;
    const uint32_t visorId = PortCustomRes::kHelmetVisorCmdl + mSuit;
    const SObjectTag* const visor =
        gpResourceFactory->GetResourceIdByName(CSamusDoll::PortVisorModel(mSuit));
    TToken< CAnimCharacterSet > suits(mSuits);
    const AUTO(&characters, suits->GetCharacterSet().GetCharacterList());
    for (int i = 0; i < characters.size(); ++i) {
      if (characters[i].first == CSamusDoll::PortSuitCharacter(mSuit)) {
        const CCharacterInfo& suit = characters[i].second;
        PortCustomRes::SetHelmetSuit(id, suit.GetModelId(), suit.GetSkinRulesId(),
                                     suit.GetCharLayoutInfoId(),
                                     visor != nullptr ? visor->GetId() : 0);
      }
    }
    if (!gpResourceFactory->GetResLoader().PortLoadable(id) ||
        !gpResourceFactory->GetResLoader().PortLoadable(visorId)) {
      mMissing = true;
      return false;
    }
    mHelmet = gpSimplePool->GetObj(SObjectTag('CMDL', id));
    mHelmet->Lock();
    mVisor = gpSimplePool->GetObj(SObjectTag('CMDL', visorId));
    mVisor->Lock();
  }
  mLoaded = mHelmet->IsLoaded() && mVisor->IsLoaded();
  return mLoaded;
}

void CPortHelmetDoll::Touch() {
  if (CheckLoadComplete()) {
    TToken< CModel >(*mHelmet)->Touch(0);
    TToken< CModel >(*mVisor)->Touch(0);
  }
}

void CPortHelmetDoll::Update(float dt) {
  if (!CheckLoadComplete()) {
    return;
  }
  mFader = rstl::min_val(1.f, mFader + 2.f * dt);
  mTurn = CMath::ModF(mTurn + kTurnSpeed * dt, 360.f);
  mLights[0] = CLight::BuildDirectional(
      (CVector3f::Forward() + 0.3f * CVector3f::Right() + 0.35f * CVector3f::Down()).AsNormalized(),
      CColor(0xffffffff));
  mActorLights->BuildFakeLightList(mLights, CColor(0.25f, 0.25f, 0.25f, 1.f));
}

void CPortHelmetDoll::Draw(float alpha) const {
  const float fade = alpha * mFader;
  if (!mLoaded || fade <= 0.f) {
    return;
  }
  const float width = CGraphics::GetViewport().mWidth;
  const float height = CGraphics::GetViewport().mHeight;
  gpRender->SetPerspective(CGameCamera::VertPlusFov(55.f, width / height), width, height, 0.2f,
                           4096.f);
  CGraphics::SetViewPointMatrix(CTransform4f::Translate(0.f, -2.f, 0.f));
  // In the headset's view the helmet stands in 3D on the pause menu's screen.
  const PortVr::VrPauseModel3D vrModel3D;
  mActorLights->ActivateLights();

  TToken< CModel > helmet(*mHelmet);
  TToken< CModel > visor(*mVisor);
  CGraphics::SetModelMatrix(CTransform4f::RotateX(CRelAngle::FromDegrees(kTilt)) *
                            CTransform4f::RotateZ(CRelAngle::FromDegrees(mTurn)) *
                            CTransform4f::Scale(kSize) *
                            CTransform4f::Translate(-helmet->GetBoundingBox().GetCenterPoint()));
  // Its shape first, inside and out, so that nothing of it shows through the rest as it fades in.
  // Both models have only their outer side, and the helmet is open at the neck and empty: its
  // inside is black.
  const CModelFlags shape = CModelFlags::AlphaBlended(0.f).DepthCompareUpdate(true, true);
  helmet->Draw(shape);
  visor->Draw(shape);
  {
    const PortVr::ModelInsideScope inside;
    const CModelFlags black = CModelFlags::AlphaBlended(CColor(0.f, 0.f, 0.f, fade));
    helmet->Draw(shape);
    visor->Draw(shape);
    helmet->Draw(black);
    visor->Draw(black);
  }
  helmet->Draw(CModelFlags::AlphaBlended(fade));
  visor->Draw(CModelFlags::AlphaBlended(CColor(kGlass, kGlass, kGlass, fade)));
  CGraphics::DisableAllLights();
}
#endif
