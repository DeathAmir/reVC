#include "common.h"

struct rpGeometryList
{
	RpGeometry **geometries;
	int32 numGeoms;
};

struct rpAtomicBinary
{
	RwInt32 frameIndex;
	RwInt32 geomIndex;
	RwInt32 flags;
	RwInt32 unused;
};

static int32 numberGeometrys;
static int32 streamPosition;
static rpGeometryList gGeomList;
static rwFrameList gFrameList;
static RpClumpChunkInfo gClumpInfo;
static bool gClumpReadActive;

rpGeometryList*
GeometryListStreamRead1(RwStream *stream, rpGeometryList *geomlist)
{
	int i;
	RwUInt32 size, version;
	RwInt32 numGeoms;

	if(stream == nil || geomlist == nil)
		return nil;
	numberGeometrys = 0;
	geomlist->geometries = nil;
	geomlist->numGeoms = 0;
	if(!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version) || size != 4)
		return nil;
	if(RwStreamRead(stream, &numGeoms, 4) != 4 || numGeoms < 0 || numGeoms > 65536 || (numGeoms & 1))
		return nil;

	numberGeometrys = numGeoms/2;
	geomlist->numGeoms = numGeoms;
	if(geomlist->numGeoms > 0){
		geomlist->geometries = (RpGeometry**)RwMalloc(geomlist->numGeoms * sizeof(RpGeometry*));
		if(geomlist->geometries == nil)
			return nil;
		memset(geomlist->geometries, 0, geomlist->numGeoms * sizeof(RpGeometry*));
	}else
		geomlist->geometries = nil;

	for(i = 0; i < numberGeometrys; i++){
		if(!RwStreamFindChunk(stream, rwID_GEOMETRY, nil, &version))
			return nil;
		geomlist->geometries[i] = RpGeometryStreamRead(stream);
		if(geomlist->geometries[i] == nil)
			return nil;
	}

	return geomlist;
}

rpGeometryList*
GeometryListStreamRead2(RwStream *stream, rpGeometryList *geomlist)
{
	int i;
	RwUInt32 version;

	if(stream == nil || geomlist == nil || geomlist->numGeoms < 0 ||
	   numberGeometrys < 0 || numberGeometrys > geomlist->numGeoms ||
	   (geomlist->numGeoms && geomlist->geometries == nil))
		return nil;
	for(i = numberGeometrys; i < geomlist->numGeoms; i++){
		if(!RwStreamFindChunk(stream, rwID_GEOMETRY, nil, &version))
			return nil;
		geomlist->geometries[i] = RpGeometryStreamRead(stream);
		if(geomlist->geometries[i] == nil)
			return nil;
	}

	return geomlist;
}

void
GeometryListDeinitialize(rpGeometryList *geomlist)
{
	int i;

	if(geomlist == nil)
		return;
	if(geomlist->geometries){
		for(i = 0; i < geomlist->numGeoms; i++)
			if(geomlist->geometries[i])
				RpGeometryDestroy(geomlist->geometries[i]);
		RwFree(geomlist->geometries);
	}
	geomlist->geometries = nil;
	geomlist->numGeoms = 0;
}

RpAtomic*
ClumpAtomicStreamRead(RwStream *stream, rwFrameList *frmList, rpGeometryList *geomList)
{
	RwUInt32 size, version;
	rpAtomicBinary a = {};
	RpAtomic *atomic;

	if(stream == nil || frmList == nil || geomList == nil ||
	   frmList->numFrames <= 0 || frmList->frames == nil)
		return nil;
	numberGeometrys = 0;
	if(!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version) ||
	   size < sizeof(RwInt32) * 3 || size > sizeof(rpAtomicBinary))
		return nil;
	if(RwStreamRead(stream, &a, size) != size)
		return nil;

	atomic = RpAtomicCreate();
	if(atomic == nil)
		return nil;

	RpAtomicSetFlags(atomic, a.flags);

	if(frmList->numFrames){
		if(a.frameIndex < 0 || a.frameIndex >= frmList->numFrames || frmList->frames[a.frameIndex] == nil){
			RpAtomicDestroy(atomic);
			return nil;
		}
		RpAtomicSetFrame(atomic, frmList->frames[a.frameIndex]);
	}

	if(geomList->numGeoms){
		if(geomList->geometries == nil || a.geomIndex < 0 || a.geomIndex >= geomList->numGeoms ||
		   geomList->geometries[a.geomIndex] == nil){
			RpAtomicDestroy(atomic);
			return nil;
		}
		RpAtomicSetGeometry(atomic, geomList->geometries[a.geomIndex], 0);
	}else{
		RpGeometry *geom;
		if(!RwStreamFindChunk(stream, rwID_GEOMETRY, nil, &version)){
			RpAtomicDestroy(atomic);
			return nil;
		}
		geom = RpGeometryStreamRead(stream);
		if(geom == nil){
			RpAtomicDestroy(atomic);
			return nil;
		}
		RpAtomicSetGeometry(atomic, geom, 0);
		RpGeometryDestroy(geom);
	}

	return atomic;
}

bool
RpClumpGtaStreamRead1(RwStream *stream)
{
	RwUInt32 size, version;

	if(stream == nil)
		return false;
	if(gClumpReadActive)
		RpClumpGtaCancelStream();
	memset(&gClumpInfo, 0, sizeof(gClumpInfo));
	gFrameList.frames = nil;
	gFrameList.numFrames = 0;
	gGeomList.geometries = nil;
	gGeomList.numGeoms = 0;
	numberGeometrys = 0;
	streamPosition = 0;
	if(!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
		return false;
	if(version >= 0x33000){
		if(size != 12 || RwStreamRead(stream, &gClumpInfo, 12) != 12)
			return false;
	}else{
		if(size != 4 || RwStreamRead(stream, &gClumpInfo, 4) != 4)
			return false;
	}
	if(gClumpInfo.numAtomics < 0 || gClumpInfo.numAtomics > 4096)
		return false;

	if(!RwStreamFindChunk(stream, rwID_FRAMELIST, nil, &version))
		return false;
	if(rwFrameListStreamRead(stream, &gFrameList) == nil ||
	   gFrameList.numFrames <= 0 || gFrameList.numFrames > 4096 ||
	   gFrameList.frames == nil){
		rwFrameListDeinitialize(&gFrameList);
		gFrameList.frames = nil;
		gFrameList.numFrames = 0;
		return false;
	}

	if(!RwStreamFindChunk(stream, rwID_GEOMETRYLIST, nil, &version)){
		rwFrameListDeinitialize(&gFrameList);
		gFrameList.frames = nil;
		gFrameList.numFrames = 0;
		return false;
	}
	if(GeometryListStreamRead1(stream, &gGeomList) == nil){
		GeometryListDeinitialize(&gGeomList);
		rwFrameListDeinitialize(&gFrameList);
		gFrameList.frames = nil;
		gFrameList.numFrames = 0;
		return false;
	}
	streamPosition = STREAMPOS(stream);
	if(streamPosition < 0){
		RpClumpGtaCancelStream();
		return false;
	}
	gClumpReadActive = true;
	return true;
}

RpClump*
RpClumpGtaStreamRead2(RwStream *stream)
{
	int i;
	RwUInt32 version;
	RpAtomic *atomic;
	RpClump *clump;

	if(stream == nil || !gClumpReadActive || streamPosition < 0 ||
	   STREAMPOS(stream) > streamPosition){
		RpClumpGtaCancelStream();
		return nil;
	}
	clump = RpClumpCreate();
	if(clump == nil){
		RpClumpGtaCancelStream();
		return nil;
	}

	RwStreamSkip(stream, streamPosition - STREAMPOS(stream));

	if(GeometryListStreamRead2(stream, &gGeomList) == nil){
		GeometryListDeinitialize(&gGeomList);
		rwFrameListDeinitialize(&gFrameList);
		RpClumpDestroy(clump);
		return nil;
	}

	if(gFrameList.numFrames <= 0 || gFrameList.frames == nil || gFrameList.frames[0] == nil){
		GeometryListDeinitialize(&gGeomList);
		rwFrameListDeinitialize(&gFrameList);
		gFrameList.frames = nil;
		gFrameList.numFrames = 0;
		RpClumpDestroy(clump);
		gClumpReadActive = false;
		return nil;
	}
	RpClumpSetFrame(clump, gFrameList.frames[0]);

	for(i = 0; i < gClumpInfo.numAtomics; i++){
		if(!RwStreamFindChunk(stream, rwID_ATOMIC, nil, &version)){
			GeometryListDeinitialize(&gGeomList);
			rwFrameListDeinitialize(&gFrameList);
			RpClumpDestroy(clump);
			return nil;
		}

		atomic = ClumpAtomicStreamRead(stream, &gFrameList, &gGeomList);
		if(atomic == nil){
			GeometryListDeinitialize(&gGeomList);
			rwFrameListDeinitialize(&gFrameList);
			RpClumpDestroy(clump);
			return nil;
		}

		RpClumpAddAtomic(clump, atomic);
	}

	GeometryListDeinitialize(&gGeomList);
	rwFrameListDeinitialize(&gFrameList);
	gFrameList.frames = nil;
	gFrameList.numFrames = 0;
	gClumpReadActive = false;
	numberGeometrys = 0;
	streamPosition = 0;
	return clump;
}

void
RpClumpGtaCancelStream(void)
{
	GeometryListDeinitialize(&gGeomList);
	rwFrameListDeinitialize(&gFrameList);
	gFrameList.frames = nil;
	gFrameList.numFrames = 0;
	gClumpInfo.numAtomics = 0;
	numberGeometrys = 0;
	streamPosition = 0;
	gClumpReadActive = false;
}
