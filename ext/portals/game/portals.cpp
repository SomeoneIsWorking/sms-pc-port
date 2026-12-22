// Plan 0016 (ext/portals/README.md).
#include "portal_scene.h"

#include <JSystem/J3D/J3DGraphAnimator/J3DModel.hpp>
#include <JSystem/J3D/J3DGraphBase/J3DMaterial.hpp>
#include <JSystem/J3D/J3DGraphBase/J3DTexture.hpp>
#include <JSystem/JDrama/JDRNameRefGen.hpp>
#include <JSystem/ResTIMG.hpp>
#include <M3DUtil/MActor.hpp>
#include <MoveBG/ModelGate.hpp>
#include <Player/MarioAccess.hpp>
#include <System/MarDirector.hpp>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "port_ext.h"

namespace {

const f32 kTicksPerSecond = 120.0f; // TMarDirector::unk5C
const f32 kGateSize       = 400.0f;

// A flight round a point, once in the movie's ten seconds, low on its south
// side and high on its north.
struct TOrbit {
	Vec centre; // what it looks at
	f32 radius, low, high, fovy;
};
const f32 kOrbitSeconds = 10.0f;

struct Portal {
	const char* gate;
	const char* level;
	TOrbit orbit;
};
const Portal kPortals[] = {
	{ "Gate", "bianco0", { { 8456, 8800, -13391 }, 10000, 11200, 15400, 45 } },
	{ "GateToRicco", "ricco1", { { -14000, 600, 7000 }, 4500, 1300, 2200, 50 } },
	{ "GateToMamma", "mamma0", { { -1000, 900, 500 }, 9000, 2200, 6200, 50 } },
};
const int kPortalCount = sizeof kPortals / sizeof *kPortals;

TPortalView viewAt(const TOrbit& orbit, f32 seconds)
{
	const f32 turn = fmodf(seconds / kOrbitSeconds, 1.0f) * 6.2831853f;
	TPortalView view;
	view.at    = orbit.centre;
	view.eye.x = orbit.centre.x + orbit.radius * sinf(turn);
	view.eye.y = (orbit.low + orbit.high) * 0.5f - (orbit.high - orbit.low) * 0.5f * cosf(turn);
	view.eye.z = orbit.centre.z + orbit.radius * cosf(turn);
	view.fovy  = orbit.fovy;
	return view;
}

struct Live {
	TModelGate* gate; // null when this stage shows the game's own movie there
	TPortalScene* scene;
	void* texture;
	bool seen; // a view has shown it since it was drawn
};
Live s_live[kPortalCount];
TMarDirector* s_stage;

// The gate's material adds up the movie's Y, U and V planes in its first four
// stages; with one RGB picture in the first plane, the third stage passes it
// and the fourth leaves it alone.
void showPicture(TModelGate* gate, void* texture)
{
	J3DModel* model    = gate->unk78->getModel();
	J3DModelData* data = model->getModelData();
	J3DMaterial* mat   = data->getMaterialNodePointer(0);
	J3DTevBlock* tev   = mat->getTevBlock();
	tev->getTevStage(2)->setTevColorAB(GX_CC_ZERO, GX_CC_ZERO);
	tev->getTevStage(2)->setTevColorCD(GX_CC_ZERO, GX_CC_TEXC);
	tev->getTevStage(3)->setTevColorAB(GX_CC_ZERO, GX_CC_ZERO);
	tev->getTevStage(3)->setTevColorCD(GX_CC_ZERO, GX_CC_CPREV);
	J3DTexMtxInfo& place    = mat->getTexMtx(0)->getTexMtxInfo();
	place.mSRT.mScaleY       = 1.0f;
	place.mSRT.mTranslationY = 0.0f;

	ResTIMG* picture         = data->getTexture()->getResTIMG(0);
	picture->format          = GX_TF_RGB565;
	picture->width           = TPortalScene::kSize;
	picture->height          = TPortalScene::kSize;
	picture->imageDataOffset = (u32)(uintptr_t)texture - (u32)(uintptr_t)picture;
}

void stageSetup()
{
	memset(s_live, 0, sizeof s_live);
	s_stage = gpMarDirector;
	for (int i = 0; i < kPortalCount; i++) {
		TModelGate* gate = JDrama::TNameRefGen::search<TModelGate>(kPortals[i].gate);
		if (!gate)
			continue;
		Live& live  = s_live[i];
		live.scene  = TPortalScene::load(kPortals[i].level);
		if (!live.scene) {
			fprintf(stderr, "[portals] %s could not be loaded: its portal shows the movie\n", kPortals[i].level);
			continue;
		}
		live.texture = new (0x20) u8[GXGetTexBufferSize(TPortalScene::kSize, TPortalScene::kSize, GX_TF_RGB565, GX_FALSE, 0)];
		live.gate    = gate;
		live.seen    = true; // drawn once before it is first seen
		showPicture(gate, live.texture);
		fprintf(stderr, "[portals] %s shows %s\n", kPortals[i].gate, kPortals[i].level);
	}
}

// Whether a view can show the gate's picture. Until the player comes near, the
// gate is closed and shows its swirl alone.
bool showsPicture(const TModelGate* gate, const f32 (*view)[4])
{
	const f32 kAcross = 1.8f, kUp = 1.0f; // generous for the widest frame and lens
	if (gate->mOpenRate <= 0.0f)
		return false;
	const f32 yaw   = gate->mRotation.y * 0.017453294f;
	Vec front = { sinf(yaw), 0.0f, cosf(yaw) };
	Vec at, facing;
	Vec position = gate->mPosition;
	MTXMultVec((MtxPtr)view, &position, &at);
	MTXMultVecSR((MtxPtr)view, &front, &facing);
	const f32 depth = kGateSize - at.z;
	return depth > 0.0f && fabsf(at.x) < depth * kAcross + kGateSize && fabsf(at.y) < depth * kUp + kGateSize
	    && VECDotProduct(&at, &facing) < 0.0f;
}

int gatePicture(void* gate, const f32 (*view)[4])
{
	for (int i = 0; i < kPortalCount; i++) {
		if (s_live[i].gate != gate)
			continue;
		if (showsPicture(s_live[i].gate, view))
			s_live[i].seen = true;
		return 1;
	}
	return 0;
}

// Draws again the pictures the last frame showed.
void beforeDrawStage(void* director, void*)
{
	if (director != s_stage)
		return;
	const f32 seconds = (f32)gpMarDirector->unk5C / kTicksPerSecond;
	for (int i = 0; i < kPortalCount; i++) {
		Live& live = s_live[i];
		if (!live.gate || !live.seen || !(live.gate->mFlags & TModelGate::GATE_FLAG_ACTIVE))
			continue;
		live.scene->draw(viewAt(kPortals[i].orbit, seconds), seconds, live.texture);
		live.seen = false;
	}
}

PortExtension s_extension;

struct Register {
	Register()
	{
		s_extension.name            = "portals";
		s_extension.stageSetup      = stageSetup;
		s_extension.gatePicture     = gatePicture;
		s_extension.beforeDrawStage = beforeDrawStage;
		port_ext_register(&s_extension);
	}
} s_register;

} // namespace
