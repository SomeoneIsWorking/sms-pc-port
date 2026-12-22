#pragma once

#include <dolphin/mtx.h>
#include <dolphin/types.h>

class J3DAnmTextureSRTKey;
class J3DDrawBuffer;
class J3DModel;
class J3DModelData;
class JKRArchive;

// Where a portal's picture is seen from.
struct TPortalView {
	Vec eye;
	Vec at;
	f32 fovy;
};

// A level as seen through a portal: its map, sky, water and placed objects,
// loaded from the level's own archive into the current heap and drawn by
// themselves, with none of its actors running.
class TPortalScene {
public:
	// `level` an archive's name in /data/scene; null when the disc has none.
	static TPortalScene* load(const char* level);

	// Draws the level into the frame's middle kSize x kSize and copies it to
	// `texture` (GX_TF_RGB565), clearing what it drew.
	void draw(const TPortalView& view, f32 seconds, void* texture);

	enum { kSize = 448 };

private:
	// The reflected sky goes over the water already drawn, then the water again
	// over it as a tint. The water hides what is under it by depth.
	enum { LAYER_SKY, LAYER_WATER, LAYER_REFLECTED_SKY, LAYER_LEVEL };

	struct TModel {
		J3DModel* model;
		J3DAnmTextureSRTKey* scroll; // its .btk
		Vec position, rotation, scale;
		f32 spin; // degrees a second round its z axis
		int layer;
		TModel* next;
	};
	struct TData {
		char name[32];
		J3DModelData* data;
		TData* next;
	};

	explicit TPortalScene(JKRArchive* archive);
	TModel* addMapModel(const char* name, int layer, void (*prepare)(J3DModelData*) = 0);
	void addPlacedObjects();
	void addPlaced(const char* type, const char* name, const f32* place);
	void addModel(J3DModel* model, const f32* place, f32 spin);
	J3DModelData* objectData(const char* name);
	void drawModels(const TPortalView& view, MtxPtr viewMtx, f32 seconds);
	void drawLayer(int layer, const TPortalView& view, f32 seconds);

	JKRArchive* mArchive;
	TModel* mModels;
	TData* mObjects;
	J3DDrawBuffer* mOpaque;
	J3DDrawBuffer* mTranslucent;
};
