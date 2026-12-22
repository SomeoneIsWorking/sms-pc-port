#include "portal_scene.h"

#include <JSystem/J3D/J3DGraphAnimator/J3DAnimation.hpp>
#include <JSystem/J3D/J3DGraphAnimator/J3DMaterialAnm.hpp>
#include <JSystem/J3D/J3DGraphAnimator/J3DModel.hpp>
#include <JSystem/J3D/J3DGraphBase/J3DDrawBuffer.hpp>
#include <JSystem/J3D/J3DGraphBase/J3DMaterial.hpp>
#include <JSystem/J3D/J3DGraphBase/J3DSys.hpp>
#include <JSystem/J3D/J3DGraphLoader/J3DAnmLoader.hpp>
#include <JSystem/J3D/J3DGraphLoader/J3DModelLoader.hpp>
#include <JSystem/JDrama/JDRDisplay.hpp>
#include <JSystem/JKernel/JKRMemArchive.hpp>
#include <JSystem/JSupport/JSUMemoryInputStream.hpp>
#include <JSystem/JUtility/JUTNameTab.hpp>
#include <MarioUtil/MathUtil.hpp>
#include <System/Application.hpp>
#include <ctype.h>
#include <dolphin/gx.h>
#include <dolphin/mtx.h>
#include <stdio.h>
#include <string.h>

#include "sms_gx/gx_pc.h"

void* SMSLoadArchive(const char*, void*, u32, JKRHeap*);

namespace {

const u32 kMapFlags    = J3DMLF_MaterialPEFull | J3DMLF_UseUniqueMaterials | (2 << J3DMLF_TevStageNumShift);
const f32 kAnimRate    = 30.0f; // frames of a .btk a second
const f32 kNear        = 50.0f;
const f32 kFar         = 300000.0f;
const int kDrawBuffer  = 0x400;
const int kGameWidth   = 640;

// Mounted, but not a volume: its files have the names of the stage's own.
class TLevelArchive : public JKRMemArchive {
public:
	explicit TLevelArchive(void* data)
	    : JKRMemArchive(data, 0, MBF_0)
	{
		getVolumeList().remove(&mFileLoaderLink);
	}
};

// The kinds of placed object that are the level's scenery, and how fast each
// turns round its own z axis (degrees a second, the game's own speeds).
struct Scenery {
	const char* type;
	f32 spin;
};
const Scenery kScenery[] = {
	{ "BananaTree", 0.0f },   { "BiaTurnBridge", 0.0f },
	{ "BiaWatermill", 0.0f }, { "BiaWatermillVertical", 0.0f },
	{ "BigWindmill", -6.0f }, { "CraneRotY", 0.0f },
	{ "LeafBoat", 0.0f },     { "LeanMirror", 0.0f },
	{ "MammaYacht", 0.0f },   { "MapObjBase", 0.0f },
	{ "MapObjFloatOnSea", 0.0f }, { "MapObjGeneral", 0.0f },
	{ "MapObjTreeScale", 0.0f }, { "MiniWindmill", -30.0f },
	{ "Palm", 0.0f },         { "RiccoLog", 0.0f },
	{ "SandCastle", 0.0f },   { "WindmillRoof", 0.0f },
	{ "craneUpDown", 0.0f },  { "riccoWatermill", 0.0f },
};

const Scenery* sceneryOf(const char* type)
{
	for (u32 i = 0; i < sizeof kScenery / sizeof *kScenery; i++)
		if (!strcmp(kScenery[i].type, type))
			return &kScenery[i];
	return nullptr;
}

J3DModel* newModel(J3DModelData* data)
{
	J3DModel* model = new J3DModel(data, 0, 1);
	for (u16 i = 0; i < data->getMaterialNum(); i++)
		data->getMaterialNodePointer(i)->calc((MtxPtr)j3dDefaultMtx);
	model->makeDL();
	return model;
}

void placeModel(J3DModel* model, const Vec& position, const Vec& rotation, const Vec& scale)
{
	Mtx mtx;
	MsMtxSetTRS(mtx, position.x, position.y, position.z, rotation.x, rotation.y, rotation.z, scale.x, scale.y,
	            scale.z);
	model->setBaseTRMtx(mtx);
	model->calc();
}

void setSunlight(MtxPtr view)
{
	Vec sun = { 200000.0f, 500000.0f, 200000.0f };
	Vec at;
	MTXMultVec(view, &sun, &at);
	GXLightObj light;
	GXInitLightPos(&light, at.x, at.y, at.z);
	GXInitLightColor(&light, (GXColor) { 255, 255, 255, 255 });
	GXInitLightAttn(&light, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
	GXLoadLightObjImm(&light, GX_LIGHT0);
	GXInitLightColor(&light, (GXColor) { 0, 0, 0, 0 });
	GXLoadLightObjImm(&light, GX_LIGHT1);
	GXLoadLightObjImm(&light, GX_LIGHT2);
	GXSetChanAmbColor(GX_COLOR0A0, (GXColor) { 120, 120, 120, 255 });
}

void setDepth(J3DModelData* data, u8 compare, u8 func, u8 update)
{
	const J3DZMode mode(calcZModeID(compare, func, update));
	for (u16 i = 0; i < data->getMaterialNum(); i++)
		data->getMaterialNodePointer(i)->getPEBlock()->setZMode(mode);
}

// The sky upside down, seen only where the water is in front of it. Mirroring
// turns its faces round.
void reflectSky(J3DModelData* data)
{
	setDepth(data, GX_TRUE, GX_GREATER, GX_FALSE);
	for (u16 i = 0; i < data->getMaterialNum(); i++)
		data->getMaterialNodePointer(i)->getColorBlock()->setCullMode(GX_CULL_NONE);
}

// Bianco's lake and river: blue over the mirrored sky.
void colourWater(J3DModelData* data)
{
	const GXColor kWater = { 15, 98, 190, 140 };
	J3DBlend cover;
	cover.mBlendMode = GX_BM_BLEND;
	cover.mSrcFactor = GX_BL_SRCALPHA;
	cover.mDstFactor = GX_BL_INVSRCALPHA;
	cover.mLogicOp   = GX_LO_COPY;
	// its own test keeps only the highlights
	const J3DAlphaComp keepAll(calcAlphaCmpID(GX_ALWAYS, GX_AOP_AND, GX_ALWAYS));
	const J3DZMode hides(calcZModeID(GX_TRUE, GX_LEQUAL, GX_TRUE));
	for (u16 i = 0; i < data->getMaterialNum(); i++) {
		if (!strstr(data->getMaterialName()->getName(i), "WaterFace"))
			continue;
		data->getMaterialNodePointer(i)->getPEBlock()->setBlend(cover);
		data->getMaterialNodePointer(i)->getPEBlock()->setAlphaComp(keepAll);
		data->getMaterialNodePointer(i)->getPEBlock()->setZMode(hides);
		J3DTevBlock* tev = data->getMaterialNodePointer(i)->getTevBlock();
		tev->setTevKColor(0, J3DGXColor(kWater));
		tev->setTevKColorSel(1, GX_TEV_KCSEL_K0);
		tev->setTevKAlphaSel(1, GX_TEV_KASEL_K0_A);
		tev->getTevStage(1)->setTevColorAB(GX_CC_ZERO, GX_CC_ZERO);
		tev->getTevStage(1)->setTevColorCD(GX_CC_ZERO, GX_CC_KONST);
		tev->getTevStage(1)->setAlphaABCD(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_KONST);
		tev->getTevStage(1)->setTevColorOp(GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
		tev->getTevStage(1)->setTevAlphaOp(GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
	}
}

} // namespace

TPortalScene::TPortalScene(JKRArchive* archive)
    : mArchive(archive)
    , mModels(nullptr)
    , mObjects(nullptr)
    , mOpaque(new J3DDrawBuffer(kDrawBuffer))
    , mTranslucent(new J3DDrawBuffer(kDrawBuffer))
{
}

TPortalScene* TPortalScene::load(const char* level)
{
	char path[64];
	snprintf(path, sizeof path, "/data/scene/%s.arc", level);
	void* data = SMSLoadArchive(path, nullptr, 0, nullptr);
	if (!data)
		return nullptr;
	TPortalScene* scene = new TPortalScene(new TLevelArchive(data));
	if (!scene->addMapModel("map", LAYER_LEVEL))
		return nullptr;
	scene->addMapModel("sky", LAYER_SKY);
	scene->addMapModel("sea", LAYER_LEVEL);
	if (scene->addMapModel("biancoriver", LAYER_WATER, colourWater))
		if (TModel* sky = scene->addMapModel("sky", LAYER_REFLECTED_SKY, reflectSky))
			sky->scale.y = -1.0f;
	scene->addPlacedObjects();
	return scene;
}

void TPortalScene::addModel(J3DModel* model, const f32* place, f32 spin)
{
	TModel* m      = new TModel;
	m->model       = model;
	m->scroll      = nullptr;
	m->position    = (Vec) { place[0], place[1], place[2] };
	m->rotation    = (Vec) { place[3], place[4], place[5] };
	m->scale       = (Vec) { place[6], place[7], place[8] };
	m->spin        = spin;
	m->layer       = LAYER_LEVEL;
	m->next        = mModels;
	mModels        = m;
	placeModel(model, m->position, m->rotation, m->scale);
}

// One of the level's map/map models, with its own materials and texture
// animation when it has them.
TPortalScene::TModel* TPortalScene::addMapModel(const char* name, int layer, void (*prepare)(J3DModelData*))
{
	static const f32 kHere[9] = { 0, 0, 0, 0, 0, 0, 1, 1, 1 };
	char path[64];
	snprintf(path, sizeof path, "/map/map/%s.bmd", name);
	void* file = mArchive->getResource(path);
	if (!file)
		return nullptr;
	J3DModelData* data = J3DModelLoaderDataBase::load(file, kMapFlags);
	snprintf(path, sizeof path, "/map/map/%s.bmt", name);
	if (void* materials = mArchive->getResource(path))
		data->setMaterialTable(J3DModelLoaderDataBase::loadMaterialTable(materials), J3DMatCopyFlag_All);
	if (prepare)
		prepare(data);
	snprintf(path, sizeof path, "/map/map/%s.btk", name);
	void* animation             = mArchive->getResource(path);
	J3DAnmTextureSRTKey* scroll = animation ? (J3DAnmTextureSRTKey*)J3DAnmLoaderDataBase::load(animation) : nullptr;
	if (scroll) {
		scroll->searchUpdateMaterialID(data);
		for (u16 i = 0; i < data->getMaterialNum(); i++) {
			data->getMaterialNodePointer(i)->change();
			data->getMaterialNodePointer(i)->setMaterialAnm(new J3DMaterialAnm);
		}
		data->entryTexMtxAnimator(scroll);
	}
	J3DModel* model = newModel(data);
	if (!scroll)
		model->lock();
	addModel(model, kHere, 0.0f);
	mModels->scroll = scroll;
	mModels->layer  = layer;
	return mModels;
}

J3DModelData* TPortalScene::objectData(const char* name)
{
	for (TData* d = mObjects; d; d = d->next)
		if (!strcmp(d->name, name))
			return d->data;
	char path[64];
	snprintf(path, sizeof path, "/mapobj/%s.bmd", name);
	void* file = mArchive->getResource(path);
	TData* d   = new TData;
	snprintf(d->name, sizeof d->name, "%s", name);
	d->data  = file ? J3DModelLoaderDataBase::load(file, kMapFlags) : nullptr;
	d->next  = mObjects;
	mObjects = d;
	return d->data;
}

void TPortalScene::addPlaced(const char* type, const char* name, const f32* place)
{
	const Scenery* kind = sceneryOf(type);
	if (!kind || strlen(name) >= sizeof(((TData*)0)->name))
		return;
	char lower[32];
	int n = 0;
	for (; name[n]; n++)
		lower[n] = (char)tolower((unsigned char)name[n]);
	lower[n] = 0;
	if (J3DModelData* data = objectData(lower)) {
		J3DModel* model = newModel(data);
		model->lock();
		addModel(model, place, kind->spin);
	}
}

// The scene file is records in records: size, type and name (each a hash and a
// string), then the object's own fields. A placed object's are its position,
// rotation and scale, its character, its lights and its model's name.
void TPortalScene::addPlacedObjects()
{
	const u8* file = (const u8*)mArchive->getResource("/map/scene.bin");
	if (!file)
		return;
	const int size = (int)mArchive->getResSize(file);
	const int kHead = 8, kLongest = 64;
	for (int at = 0; at + kHead < size; at++) {
		JSUMemoryInputStream in(file + at, size - at);
		char type[kLongest], text[kLongest];
		const u32 length = in.readU32();
		const u16 hash   = in.readU16();
		const u16 chars  = (u16)(file[at + 6] << 8 | file[at + 7]);
		if (chars < 3 || chars >= kLongest || length < (u32)(kHead + chars) || length > (u32)(size - at))
			continue;
		in.readString(type, kLongest);
		if (JDrama::TNameRef::calcKeyCode(type) != hash)
			continue;
		at += kHead;
		if (!sceneryOf(type))
			continue;
		in.readU16();
		in.readString(text, kLongest);
		f32 place[9];
		for (int i = 0; i < 9; i++)
			place[i] = in.readF32();
		in.readString(text, kLongest);
		for (u32 lights = in.readU32(); lights > 0; lights--) {
			in.readString(text, kLongest);
			in.readU32();
		}
		in.readString(text, kLongest);
		addPlaced(type, text, place);
	}
}

void TPortalScene::drawLayer(int layer, const TPortalView& view, f32 seconds)
{
	mOpaque->frameInit();
	mTranslucent->frameInit();
	j3dSys.setDrawBuffer(mOpaque, 0);
	j3dSys.setDrawBuffer(mTranslucent, 1);
	for (TModel* m = mModels; m; m = m->next) {
		if (m->layer != layer)
			continue;
		if (layer == LAYER_SKY || layer == LAYER_REFLECTED_SKY) {
			placeModel(m->model, view.eye, m->rotation, m->scale);
		} else if (m->spin != 0.0f) {
			Vec rotation = m->rotation;
			rotation.z += fmodf(m->spin * seconds, 360.0f);
			placeModel(m->model, m->position, rotation, m->scale);
		}
		if (m->scroll)
			m->scroll->setFrame(fmodf(seconds * kAnimRate, (f32)m->scroll->getFrameMax()));
		m->model->viewCalc();
		m->model->entry();
	}
	j3dSys.setUnk4C(3);
	mOpaque->draw();
	j3dSys.setUnk4C(4);
	mTranslucent->draw();
}

void TPortalScene::drawModels(const TPortalView& view, MtxPtr viewMtx, f32 seconds)
{
	Mtx keptView;
	MTXCopy(j3dSys.getViewMtx(), keptView);
	J3DDrawBuffer* keptOpaque      = j3dSys.getDrawBuffer(0);
	J3DDrawBuffer* keptTranslucent = j3dSys.getDrawBuffer(1);
	const u32 keptPass             = j3dSys.unk4C;

	j3dSys.setViewMtx(viewMtx);
	j3dSys.drawInit();
	setSunlight(viewMtx);
	mOpaque->setZSort();
	mTranslucent->setZSort();
	drawLayer(LAYER_SKY, view, seconds);
	drawLayer(LAYER_WATER, view, seconds);
	drawLayer(LAYER_REFLECTED_SKY, view, seconds);
	drawLayer(LAYER_WATER, view, seconds);
	drawLayer(LAYER_LEVEL, view, seconds);

	j3dSys.setViewMtx(keptView);
	j3dSys.setDrawBuffer(keptOpaque, 0);
	j3dSys.setDrawBuffer(keptTranslucent, 1);
	j3dSys.setUnk4C(keptPass);
}

void TPortalScene::draw(const TPortalView& view, f32 seconds, void* texture)
{
	const int left = (kGameWidth - kSize) / 2;
	Mtx44 projection;
	Mtx look;
	Vec up = { 0.0f, 1.0f, 0.0f };
	C_MTXPerspective(projection, view.fovy, 1.0f, kNear, kFar);
	C_MTXLookAt(look, const_cast<Vec*>(&view.eye), &up, const_cast<Vec*>(&view.at));

	GXSetViewport((f32)left, 0.0f, (f32)kSize, (f32)kSize, 0.0f, 1.0f);
	GXSetScissor(left, 0, kSize, kSize);
	GXSetProjection(projection, GX_PERSPECTIVE);
	GXSetColorUpdate(GX_TRUE);
	drawModels(view, look, seconds);
	const JDrama::TDisplay* display = gpApplication.mDisplay; // as the frame was cleared
	GXSetCopyClear(display->getClearColor(), display->getClearZ());
	GXSetTexCopySrc(left, 0, kSize, kSize);
	GXSetTexCopyDst(kSize, kSize, GX_TF_RGB565, GX_FALSE);
	GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
	GXPC_CopyAsPicture();
	GXCopyTex(texture, GX_TRUE);
	GXPixModeSync();
	GXInvalidateTexAll();
}
