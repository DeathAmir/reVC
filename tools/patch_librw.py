from pathlib import Path

path = Path("vendor/librw/src/geometry.cpp")
source = path.read_text(encoding="utf-8")

def replace_once(old, new):
    global source
    count = source.count(old)
    if count != 1:
        raise SystemExit(f"Expected one matching source block, found {count}")
    source = source.replace(old, new, 1)

replace_once(
"""Geometry::create(int32 numVerts, int32 numTris, uint32 flags)
{
	Geometry *geo = (Geometry*)rwMalloc(s_plglist.size, MEMDUR_EVENT | ID_GEOMETRY);""",
"""Geometry::create(int32 numVerts, int32 numTris, uint32 flags)
{
	int32 texCoordSets = (flags & 0xFF0000) >> 16;
	if(texCoordSets == 0)
		texCoordSets = (flags & TEXTURED) ? 1 : (flags & TEXTURED2) ? 2 : 0;
	if(numVerts < 0 || numTris < 0 || numVerts > 65535 || numTris > 65535 ||
	   texCoordSets < 0 || texCoordSets > 8)
		return nil;

	Geometry *geo = (Geometry*)rwMalloc(s_plglist.size, MEMDUR_EVENT | ID_GEOMETRY);"""
)

replace_once(
"""	GeoStreamData buf;
	SurfaceProperties surfProps;""",
"""	GeoStreamData buf = {};
	SurfaceProperties surfProps;"""
)

replace_once(
"""	stream->read32(&buf, sizeof(buf));
	Geometry *geo = Geometry::create(buf.numVertices,
	                                 buf.numTriangles, buf.flags);
	if(geo == nil)
		return nil;
	geo->addMorphTargets(buf.numMorphTargets-1);""",
"""	if(stream->read32(&buf, sizeof(buf)) != sizeof(buf) ||
	   buf.numMorphTargets < 1 || buf.numMorphTargets > 64)
		return nil;
	Geometry *geo = Geometry::create(buf.numVertices,
	                                 buf.numTriangles, buf.flags);
	if(geo == nil)
		return nil;
	geo->addMorphTargets(buf.numMorphTargets-1);"""
)

replace_once(
"""	if(version < 0x34000)
		stream->read32(&surfProps, 12);""",
"""	if(version < 0x34000 && stream->read32(&surfProps, 12) != 12)
		goto fail;"""
)

replace_once(
"""		if(geo->flags & PRELIT)
			stream->read8(geo->colors, 4*geo->numVertices);
		for(int32 i = 0; i < geo->numTexCoordSets; i++)
			stream->read32(geo->texCoords[i],
				    2*geo->numVertices*4);
		for(int32 i = 0; i < geo->numTriangles; i++){
			uint32 tribuf[2];
			stream->read32(tribuf, 8);""",
"""		if((geo->flags & PRELIT) &&
		   stream->read8(geo->colors, 4*geo->numVertices) != 4*geo->numVertices)
			goto fail;
		for(int32 i = 0; i < geo->numTexCoordSets; i++)
			if(stream->read32(geo->texCoords[i],
			                  2*geo->numVertices*4) != 2*geo->numVertices*4)
				goto fail;
		for(int32 i = 0; i < geo->numTriangles; i++){
			uint32 tribuf[2];
			if(stream->read32(tribuf, 8) != 8)
				goto fail;"""
)

replace_once(
"""		if(stream->read32(&m->boundingSphere, 4*4) != 4*4)
			goto fail;
		int32 hasVertices = stream->readI32();
		int32 hasNormals = stream->readI32();
		if((hasVertices != 0 && hasVertices != 1) ||
		   (hasNormals != 0 && hasNormals != 1) ||
		   (hasVertices && m->vertices == nil) ||
		   (hasNormals && m->normals == nil))
			goto fail;
		if(hasVertices &&
		   stream->read32(m->vertices, 3*geo->numVertices*4) != 3*geo->numVertices*4)
			goto fail;
		if(hasNormals &&
		   stream->read32(m->normals, 3*geo->numVertices*4) != 3*geo->numVertices*4)
			goto fail;
		if(!hasVertices)
			m->vertices = nil;
		if(!hasNormals)
			m->normals = nil;""",
"""		if(stream->read32(&m->boundingSphere, 4*4) != 4*4)
			goto fail;
		int32 hasVertices = stream->readI32();
		int32 hasNormals = stream->readI32();
		if((hasVertices != 0 && hasVertices != 1) ||
		   (hasNormals != 0 && hasNormals != 1) ||
		   (hasVertices && m->vertices == nil) ||
		   (hasNormals && m->normals == nil))
			goto fail;
		if(hasVertices &&
		   stream->read32(m->vertices, 3*geo->numVertices*4) != 3*geo->numVertices*4)
			goto fail;
		if(hasNormals &&
		   stream->read32(m->normals, 3*geo->numVertices*4) != 3*geo->numVertices*4)
			goto fail;"""
)

replace_once(
"""	if(n == 0)
		return;
	n += this->numMorphTargets;""",
"""	if(n <= 0 || this->numMorphTargets < 0 ||
	   n > 64 - this->numMorphTargets)
		return;
	n += this->numMorphTargets;"""
)


replace_once(
"""\t\tuint8 *data = (uint8*)rwNew(sz, MEMDUR_EVENT | ID_GEOMETRY);
\t\tgeo->triangles = (Triangle*)data;
\t\tdata += geo->numTriangles*sizeof(Triangle);
\t\tif(geo->flags & PRELIT && geo->numVertices){
\t\t\tgeo->colors = (RGBA*)data;
\t\t\tdata += geo->numVertices*sizeof(RGBA);
\t\t}
\t\tif(geo->numVertices)
\t\t\tfor(int32 i = 0; i < geo->numTexCoordSets; i++){
\t\t\t\tgeo->texCoords[i] = (TexCoords*)data;
\t\t\t\tdata += geo->numVertices*sizeof(TexCoords);
\t\t\t}""",
"""\t\tuint8 *data = sz ? (uint8*)rwNew(sz, MEMDUR_EVENT | ID_GEOMETRY) : nil;
\t\tif(sz && data == nil){
\t\t\trwFree(geo);
\t\t\tnumAllocated--;
\t\t\treturn nil;
\t\t}
\t\tgeo->triangles = (Triangle*)data;
\t\tif(data)
\t\t\tdata += geo->numTriangles*sizeof(Triangle);
\t\tif(geo->flags & PRELIT && geo->numVertices){
\t\t\tgeo->colors = (RGBA*)data;
\t\t\tdata += geo->numVertices*sizeof(RGBA);
\t\t}
\t\tif(geo->numVertices)
\t\t\tfor(int32 i = 0; i < geo->numTexCoordSets; i++){
\t\t\t\tgeo->texCoords[i] = (TexCoords*)data;
\t\t\t\tdata += geo->numVertices*sizeof(TexCoords);
\t\t\t}"""
)

replace_once(
"""\tgeo->addMorphTargets(1);

\tgeo->matList.init();""",
"""\tgeo->addMorphTargets(1);
\tif(geo->numMorphTargets != 1 || geo->morphTargets == nil){
\t\trwFree(geo->triangles);
\t\trwFree(geo->morphTargets);
\t\trwFree(geo);
\t\tnumAllocated--;
\t\treturn nil;
\t}

\tgeo->matList.init();"""
)

replace_once(
"""\tuint32 version;
\tGeoStreamData buf = {};
\tSurfaceProperties surfProps;
\tMaterialList *ret;""",
"""\tuint32 version, structSize;
\tGeoStreamData buf = {};
\tSurfaceProperties surfProps;
\tMaterialList *ret;"""
)

replace_once(
"""\tif(!findChunk(stream, ID_STRUCT, nil, &version)){
\t\tRWERROR((ERR_CHUNK, "STRUCT"));
\t\treturn nil;
\t}
\tif(stream->read32(&buf, sizeof(buf)) != sizeof(buf) ||
\t   buf.numMorphTargets < 1 || buf.numMorphTargets > 64)
\t\treturn nil;""",
"""\tif(stream == nil || !findChunk(stream, ID_STRUCT, &structSize, &version)){
\t\tRWERROR((ERR_CHUNK, "STRUCT"));
\t\treturn nil;
\t}
\tif(structSize != sizeof(buf) + (version < 0x34000 ? 12 : 0) ||
\t   stream->read32(&buf, sizeof(buf)) != sizeof(buf) ||
\t   buf.numVertices < 0 || buf.numVertices > 65535 ||
\t   buf.numTriangles < 0 || buf.numTriangles > 65535 ||
\t   buf.numMorphTargets < 1 || buf.numMorphTargets > 16)
\t\treturn nil;"""
)

replace_once(
"""\tgeo->addMorphTargets(buf.numMorphTargets-1);
\tif(version < 0x34000 && stream->read32(&surfProps, 12) != 12)""",
"""\tgeo->addMorphTargets(buf.numMorphTargets-1);
\tif(geo->numMorphTargets != buf.numMorphTargets || geo->morphTargets == nil)
\t\tgoto fail;
\tif(version < 0x34000 && stream->read32(&surfProps, 12) != 12)"""
)

replace_once(
"""\t\t\tgeo->triangles[i].v[0]  = tribuf[0] >> 16;
\t\t\tgeo->triangles[i].v[1]  = tribuf[0];
\t\t\tgeo->triangles[i].v[2]  = tribuf[1] >> 16;
\t\t\tgeo->triangles[i].matId = tribuf[1];""",
"""\t\t\tuint32 v0 = tribuf[0] >> 16;
\t\t\tuint32 v1 = tribuf[0] & 0xFFFF;
\t\t\tuint32 v2 = tribuf[1] >> 16;
\t\t\tuint32 materialId = tribuf[1] & 0xFFFF;
\t\t\tif(v0 >= (uint32)geo->numVertices ||
\t\t\t   v1 >= (uint32)geo->numVertices ||
\t\t\t   v2 >= (uint32)geo->numVertices)
\t\t\t\tgoto fail;
\t\t\tgeo->triangles[i].v[0] = v0;
\t\t\tgeo->triangles[i].v[1] = v1;
\t\t\tgeo->triangles[i].v[2] = v2;
\t\t\tgeo->triangles[i].matId = materialId;"""
)

replace_once(
"""\tif(ret == nil)
\t\tgoto fail;
\tif(s_plglist.streamRead(stream, geo))""",
"""\tif(ret == nil)
\t\tgoto fail;
\tfor(int32 i = 0; i < geo->numTriangles; i++)
\t\tif(geo->triangles[i].matId >= geo->matList.numMaterials)
\t\t\tgoto fail;
\tif(s_plglist.streamRead(stream, geo))"""
)

replace_once(
"""\tif(n <= 0 || this->numMorphTargets < 0 ||
\t   n > 64 - this->numMorphTargets)
\t\treturn;
\tn += this->numMorphTargets;

\tint32 sz;
\tsz = sizeof(MorphTarget);
\tif(!(this->flags & NATIVE)){
\t\tsz += this->numVertices*sizeof(V3d);
\t\tif(this->flags & NORMALS)
\t\t\tsz += this->numVertices*sizeof(V3d);
\t}""",
"""\tif(n <= 0 || this->numMorphTargets < 0 ||
\t   n > 16 - this->numMorphTargets)
\t\treturn;
\tn += this->numMorphTargets;

\tuint64 sz64 = sizeof(MorphTarget);
\tif(!(this->flags & NATIVE)){
\t\tsz64 += (uint64)this->numVertices*sizeof(V3d);
\t\tif(this->flags & NORMALS)
\t\t\tsz64 += (uint64)this->numVertices*sizeof(V3d);
\t}
\tif(sz64 == 0 || sz64 > 0x7FFFFFFFu ||
\t   (uint64)n * sz64 > 0x7FFFFFFFu)
\t\treturn;
\tint32 sz = (int32)sz64;"""
)

replace_once(
"""\tif(this->numMorphTargets){
\t\tmts = (MorphTarget*)rwResize(this->morphTargets, n*sz, MEMDUR_EVENT | ID_GEOMETRY);
\t\tthis->morphTargets = mts;""",
"""\tif(this->numMorphTargets){
\t\tmts = (MorphTarget*)rwResize(this->morphTargets, n*sz, MEMDUR_EVENT | ID_GEOMETRY);
\t\tif(mts == nil)
\t\t\treturn;
\t\tthis->morphTargets = mts;"""
)

replace_once(
"""\t}else{
\t\tmts = (MorphTarget*)rwNew(n*sz, MEMDUR_EVENT | ID_GEOMETRY);
\t\tthis->morphTargets = mts;
\t}

\t// Set up everything and initialize the bounding sphere for new morph targets""",
"""\t}else{
\t\tmts = (MorphTarget*)rwNew(n*sz, MEMDUR_EVENT | ID_GEOMETRY);
\t\tif(mts == nil)
\t\t\treturn;
\t\tthis->morphTargets = mts;
\t}

\t// Set up everything and initialize the bounding sphere for new morph targets"""
)

replace_once(
"""\tnumMat = stream->readI32();
\tif(numMat == 0)
\t\treturn matlist;""",
"""\tnumMat = stream->readI32();
\tif(numMat < 0 || numMat > 4096)
\t\tgoto fail;
\tif(numMat == 0)
\t\treturn matlist;"""
)

replace_once(
"""\tindices = (int32*)rwMalloc(numMat*4, MEMDUR_FUNCTION | ID_MATERIAL);
\tstream->read32(indices, numMat*4);

\tMaterial *m;
\tfor(int32 i = 0; i < numMat; i++){
\t\tif(indices[i] >= 0){
\t\t\tm = matlist->materials[indices[i]];
\t\t\tm->addRef();""",
"""\tindices = (int32*)rwMalloc(numMat*4, MEMDUR_FUNCTION | ID_MATERIAL);
\tif(indices == nil || stream->read32(indices, numMat*4) != (uint32)(numMat*4))
\t\tgoto fail;

\tMaterial *m;
\tfor(int32 i = 0; i < numMat; i++){
\t\tif(indices[i] >= 0){
\t\t\tif(indices[i] >= i)
\t\t\t\tgoto fail;
\t\t\tm = matlist->materials[indices[i]];
\t\t\tm->addRef();"""
)

replace_once(
"""\t\tmatlist->appendMaterial(m);
\t\tm->destroy();""",
"""\t\tif(matlist->appendMaterial(m) < 0){
\t\t\tm->destroy();
\t\t\tgoto fail;
\t\t}
\t\tm->destroy();"""
)


replace_once(
"""\tfor(int32 i = 0; i < geo->numTriangles; i++)
\t\tif(geo->triangles[i].matId >= geo->matList.numMaterials)
\t\t\tgoto fail;""",
"""\tif(!(geo->flags & NATIVE))
\t\tfor(int32 i = 0; i < geo->numTriangles; i++)
\t\t\tif(geo->triangles[i].matId >= geo->matList.numMaterials)
\t\t\t\tgoto fail;"""
)

replace_once(
"""\tint32 *indices = nil;
\tint32 numMat;
\tif(!findChunk(stream, ID_STRUCT, nil, nil)){""",
"""\tint32 *indices = nil;
\tint32 numMat;
\tuint32 structSize;
\tif(stream == nil || !findChunk(stream, ID_STRUCT, &structSize, nil)){"""
)

replace_once(
"""\tnumMat = stream->readI32();
\tif(numMat < 0 || numMat > 4096)
\t\tgoto fail;
\tif(numMat == 0)
\t\treturn matlist;""",
"""\tnumMat = stream->readI32();
\tif(numMat < 0 || numMat > 4096 ||
\t   structSize != 4 + (uint32)numMat*4)
\t\tgoto fail;
\tif(numMat == 0)
\t\treturn matlist;"""
)

replace_once(
"""\t\tif(indices[i] >= 0){
\t\t\tif(indices[i] >= i)
\t\t\t\tgoto fail;""",
"""\t\tif(indices[i] >= 0){
\t\t\tif(indices[i] >= i)
\t\t\t\tgoto fail;"""
)

replace_once(
"""\t\t}else{
\t\t\tif(!findChunk(stream, ID_MATERIAL, nil, nil)){""",
"""\t\t}else{
\t\t\tif(indices[i] != -1)
\t\t\t\tgoto fail;
\t\t\tif(!findChunk(stream, ID_MATERIAL, nil, nil)){"""
)

replace_once(
"""\tuint32 length, version;
\tMatStreamData buf;

\tif(!findChunk(stream, ID_STRUCT, nil, &version)){
\t\tRWERROR((ERR_CHUNK, "STRUCT"));
\t\treturn nil;
\t}
\tstream->read8(&buf, sizeof(buf));""",
"""\tuint32 length, version, structSize;
\tMatStreamData buf = {};

\tif(stream == nil || !findChunk(stream, ID_STRUCT, &structSize, &version) ||
\t   structSize != sizeof(buf) + (version >= 0x30400 ? 12 : 0)){
\t\tRWERROR((ERR_CHUNK, "STRUCT"));
\t\treturn nil;
\t}
\tif(stream->read8(&buf, sizeof(buf)) != sizeof(buf))
\t\treturn nil;"""
)

replace_once(
"""\tif(version < 0x30400)
\t\tmat->surfaceProps = defaultSurfaceProps;
\telse
\t\tstream->read32(&mat->surfaceProps, sizeof(SurfaceProperties));
\tif(buf.textured){""",
"""\tif(version < 0x30400)
\t\tmat->surfaceProps = defaultSurfaceProps;
\telse if(stream->read32(&mat->surfaceProps, sizeof(SurfaceProperties)) != sizeof(SurfaceProperties))
\t\tgoto fail;
\tif(buf.textured != 0 && buf.textured != 1)
\t\tgoto fail;
\tif(buf.textured){"""
)

replace_once(
"""\t\tmat->texture = Texture::streamRead(stream);
\t}

\tmaterialRights[0] = 0;""",
"""\t\tmat->texture = Texture::streamRead(stream);
\t\tif(mat->texture == nil)
\t\t\tgoto fail;
\t}

\tmaterialRights[0] = 0;"""
)

path.write_text(source, encoding="utf-8", newline="")


path = Path("vendor/librw/src/frame.cpp")
source = path.read_text(encoding="utf-8")

replace_once(
"""FrameList_*
FrameList_::streamRead(Stream *stream)
{
	FrameStreamData buf;
	this->numFrames = 0;
	this->frames = nil;
	if(!findChunk(stream, ID_STRUCT, nil, nil)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	this->numFrames = stream->readI32();
	this->frames = (Frame**)rwMalloc(this->numFrames*sizeof(Frame*), MEMDUR_EVENT | ID_FRAMELIST);
	if(this->frames == nil){
		RWERROR((ERR_ALLOC, this->numFrames*sizeof(Frame*)));
		return nil;
	}
	for(int32 i = 0; i < this->numFrames; i++){
		Frame *f;
		stream->read32(&buf, sizeof(buf));
		this->frames[i] = f = Frame::create();
		if(f == nil){
			// TODO: clean up frames?
			rwFree(this->frames);
			return nil;
		}
		f->matrix.right = buf.right;
		f->matrix.up = buf.up;
		f->matrix.at = buf.at;
		f->matrix.pos = buf.pos;
		f->matrix.optimize();
		// RW always removes identity flag
		f->matrix.flags &= ~Matrix::IDENTITY;
		if(buf.parent >= 0)
			this->frames[buf.parent]->addChild(f, rw::streamAppendFrames);
	}
	for(int32 i = 0; i < this->numFrames; i++)
		Frame::s_plglist.streamRead(stream, this->frames[i]);
	return this;
}""",
"""FrameList_*
FrameList_::streamRead(Stream *stream)
{
	FrameStreamData buf = {};
	uint32 structSize = 0;
	this->numFrames = 0;
	this->frames = nil;
	if(stream == nil || !findChunk(stream, ID_STRUCT, &structSize, nil)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	int32 numFrames = stream->readI32();
	if(numFrames <= 0 || numFrames > 4096 ||
	   structSize != 4 + (uint32)numFrames*sizeof(FrameStreamData))
		return nil;
	Frame **frames = (Frame**)rwMalloc((size_t)numFrames*sizeof(Frame*), MEMDUR_EVENT | ID_FRAMELIST);
	if(frames == nil){
		RWERROR((ERR_ALLOC, (size_t)numFrames*sizeof(Frame*)));
		return nil;
	}
	for(int32 i = 0; i < numFrames; i++)
		frames[i] = nil;
	this->frames = frames;
	this->numFrames = numFrames;
	for(int32 i = 0; i < numFrames; i++){
		if(stream->read32(&buf, sizeof(buf)) != sizeof(buf) ||
		   buf.parent < -1 || buf.parent >= i)
			goto fail;
		Frame *f = Frame::create();
		if(f == nil)
			goto fail;
		frames[i] = f;
		f->matrix.right = buf.right;
		f->matrix.up = buf.up;
		f->matrix.at = buf.at;
		f->matrix.pos = buf.pos;
		f->matrix.optimize();
		f->matrix.flags &= ~Matrix::IDENTITY;
		if(buf.parent >= 0){
			if(frames[buf.parent] == nil)
				goto fail;
			frames[buf.parent]->addChild(f, rw::streamAppendFrames);
		}
	}
	for(int32 i = 0; i < numFrames; i++)
		if(!Frame::s_plglist.streamRead(stream, frames[i]))
			goto fail;
	return this;

fail:
	for(int32 i = 0; i < numFrames; i++){
		Frame *root = frames[i];
		if(root == nil || root->getParent() != nil)
			continue;
		for(int32 j = 0; j < numFrames; j++){
			Frame *candidate = frames[j];
			for(Frame *parent = candidate; parent; parent = parent->getParent())
				if(parent == root){
					frames[j] = nil;
					break;
				}
		}
		root->destroyHierarchy();
	}
	rwFree(frames);
	this->frames = nil;
	this->numFrames = 0;
	return nil;
}"""
)

path.write_text(source, encoding="utf-8", newline="")

path = Path("vendor/librw/src/clump.cpp")
source = path.read_text(encoding="utf-8")

replace_once(
"""Atomic*
Atomic::streamReadClump(Stream *stream,
                        FrameList_ *frameList, Geometry **geometryList)
{
	int32 buf[4];
	uint32 version;
	if(!findChunk(stream, ID_STRUCT, nil, &version)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	stream->read32(buf, version < 0x30400 ? 12 : 16);
	Atomic *atomic = Atomic::create();
	if(atomic == nil)
		return nil;
	atomic->setFrame(frameList->frames[buf[0]]);
	Geometry *g;
	if(version < 0x30400){
		if(!findChunk(stream, ID_GEOMETRY, nil, nil)){
			RWERROR((ERR_CHUNK, "STRUCT"));
			goto fail;
		}
		g = Geometry::streamRead(stream);
		if(g == nil)
			goto fail;
		atomic->setGeometry(g, 0);
		g->destroy();
	}else
		atomic->setGeometry(geometryList[buf[1]], 0);
	atomic->object.object.flags = buf[2];

	atomicRights[0] = 0;
	if(!s_plglist.streamRead(stream, atomic))
		goto fail;
	if(atomicRights[0])
		s_plglist.assertRights(atomic, atomicRights[0], atomicRights[1]);
	return atomic;

fail:
	atomic->destroy();
	return nil;
}""",
"""Atomic*
Atomic::streamReadClump(Stream *stream,
                        FrameList_ *frameList, Geometry **geometryList)
{
	int32 buf[4] = { 0, 0, 0, 0 };
	uint32 version, structSize;
	if(stream == nil || frameList == nil || frameList->frames == nil ||
	   frameList->numFrames <= 0 ||
	   !findChunk(stream, ID_STRUCT, &structSize, &version)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	uint32 expectedSize = version < 0x30400 ? 12 : 16;
	if(structSize != expectedSize || stream->read32(buf, expectedSize) != expectedSize ||
	   buf[0] < 0 || buf[0] >= frameList->numFrames ||
	   frameList->frames[buf[0]] == nil)
		return nil;
	if(version >= 0x30400 &&
	   (geometryList == nil || buf[1] < 0 || buf[1] > 65535 ||
	    geometryList[buf[1]] == nil))
		return nil;

	Atomic *atomic = Atomic::create();
	if(atomic == nil)
		return nil;
	atomic->setFrame(frameList->frames[buf[0]]);
	Geometry *g;
	if(version < 0x30400){
		if(!findChunk(stream, ID_GEOMETRY, nil, nil)){
			RWERROR((ERR_CHUNK, "GEOMETRY"));
			goto fail;
		}
		g = Geometry::streamRead(stream);
		if(g == nil)
			goto fail;
		atomic->setGeometry(g, 0);
		g->destroy();
	}else
		atomic->setGeometry(geometryList[buf[1]], 0);
	atomic->object.object.flags = buf[2];

	atomicRights[0] = 0;
	if(!s_plglist.streamRead(stream, atomic))
		goto fail;
	if(atomicRights[0])
		s_plglist.assertRights(atomic, atomicRights[0], atomicRights[1]);
	return atomic;

fail:
	atomic->destroy();
	return nil;
}"""
)

replace_once(
"""Clump*
Clump::streamRead(Stream *stream)
{
	uint32 length, version;
	int32 buf[3];
	Clump *clump;
	int32 numGeometries;
	Geometry **geometryList;

	if(!findChunk(stream, ID_STRUCT, &length, &version)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	stream->read32(buf, length);
	int32 numAtomics = buf[0];
	int32 numLights = 0;
	int32 numCameras = 0;
	if(version > 0x33000){
		numLights = buf[1];
		numCameras = buf[2];
	}""",
"""Clump*
Clump::streamRead(Stream *stream)
{
	uint32 length, version;
	int32 buf[3] = { 0, 0, 0 };
	Clump *clump;
	int32 numGeometries;
	Geometry **geometryList;

	if(stream == nil || !findChunk(stream, ID_STRUCT, &length, &version)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	uint32 expectedSize = version > 0x33000 ? 12 : 4;
	if(length != expectedSize || stream->read32(buf, length) != length)
		return nil;
	int32 numAtomics = buf[0];
	int32 numLights = version > 0x33000 ? buf[1] : 0;
	int32 numCameras = version > 0x33000 ? buf[2] : 0;
	if(numAtomics < 0 || numAtomics > 4096 ||
	   numLights < 0 || numLights > 256 ||
	   numCameras < 0 || numCameras > 256)
		return nil;"""
)

replace_once(
"""	FrameList_ frmlst;
	frmlst.frames = nil;""",
"""	FrameList_ frmlst;
	frmlst.numFrames = 0;
	frmlst.frames = nil;"""
)

replace_once(
"""		if(!findChunk(stream, ID_STRUCT, nil, nil)){
			RWERROR((ERR_CHUNK, "STRUCT"));
			goto fail;
		}
		numGeometries = stream->readI32();
		if(numGeometries){""",
"""\t\tuint32 geometryStructSize = 0;
\t\tif(!findChunk(stream, ID_STRUCT, &geometryStructSize, nil) || geometryStructSize != 4){
\t\t\tRWERROR((ERR_CHUNK, "STRUCT"));
\t\t\tgoto fail;
\t\t}
\t\tnumGeometries = stream->readI32();
\t\tif(numGeometries < 0 || numGeometries > 65536)
\t\t\tgoto fail;
\t\tif(numGeometries){"""
)

replace_once(
"""\t\tif(!findChunk(stream, ID_STRUCT, nil, nil)){
\t\t\tRWERROR((ERR_CHUNK, "STRUCT"));
\t\t\tgoto failgeo;
\t\t}
\t\tfrm = stream->readI32();
\t\tif(!findChunk(stream, ID_LIGHT, nil, nil)){""",
"""\t\tuint32 frameStructSize = 0;
\t\tif(!findChunk(stream, ID_STRUCT, &frameStructSize, nil) || frameStructSize != 4)
\t\t\tgoto failgeo;
\t\tfrm = stream->readI32();
\t\tif(frm < 0 || frm >= frmlst.numFrames || frmlst.frames[frm] == nil)
\t\t\tgoto failgeo;
\t\tif(!findChunk(stream, ID_LIGHT, nil, nil)){"""
)

replace_once(
"""\t\tif(!findChunk(stream, ID_STRUCT, nil, nil)){
\t\t\tRWERROR((ERR_CHUNK, "STRUCT"));
\t\t\tgoto failgeo;
\t\t}
\t\tfrm = stream->readI32();
\t\tif(!findChunk(stream, ID_CAMERA, nil, nil)){""",
"""\t\tuint32 frameStructSize = 0;
\t\tif(!findChunk(stream, ID_STRUCT, &frameStructSize, nil) || frameStructSize != 4)
\t\t\tgoto failgeo;
\t\tfrm = stream->readI32();
\t\tif(frm < 0 || frm >= frmlst.numFrames || frmlst.frames[frm] == nil)
\t\t\tgoto failgeo;
\t\tif(!findChunk(stream, ID_CAMERA, nil, nil)){"""
)

path.write_text(source, encoding="utf-8", newline="")

path = Path("vendor/librw/src/rwobjects.h")
source = path.read_text(encoding="utf-8")
replace_once(
"""\tstatic Atomic *streamReadClump(Stream *stream,
\t\tFrameList_ *frameList, Geometry **geometryList);""",
"""\tstatic Atomic *streamReadClump(Stream *stream,
\t\tFrameList_ *frameList, Geometry **geometryList, int32 numGeometries);"""
)
path.write_text(source, encoding="utf-8", newline="")

path = Path("vendor/librw/src/clump.cpp")
source = path.read_text(encoding="utf-8")
replace_once(
"""Atomic::streamReadClump(Stream *stream,
                        FrameList_ *frameList, Geometry **geometryList)""",
"""Atomic::streamReadClump(Stream *stream,
                        FrameList_ *frameList, Geometry **geometryList, int32 numGeometries)"""
)
replace_once(
"""\tif(version >= 0x30400 &&
\t   (geometryList == nil || buf[1] < 0 || buf[1] > 65535 ||
\t    geometryList[buf[1]] == nil))""",
"""\tif(version >= 0x30400 &&
\t   (geometryList == nil || numGeometries <= 0 ||
\t    buf[1] < 0 || buf[1] >= numGeometries ||
\t    geometryList[buf[1]] == nil))"""
)
replace_once(
"""Atomic::streamReadClump(stream, &frmlst, geometryList);""",
"""Atomic::streamReadClump(stream, &frmlst, geometryList, numGeometries);"""
)
path.write_text(source, encoding="utf-8", newline="")

path = Path("vendor/librw/src/clump.cpp")
source = path.read_text(encoding="utf-8")
replace_once(
"""\tfor(int32 i = 0; i < numGeometries; i++)
\t\tif(geometryList[i])
\t\t\tgeometryList[i]->destroy();
\trwFree(geometryList);
\trwFree(frmlst.frames);
\tif(s_plglist.streamRead(stream, clump))
\t\treturn clump;

failgeo:""",
"""\tif(!s_plglist.streamRead(stream, clump))
\t\tgoto failgeo;
\tfor(int32 i = 0; i < numGeometries; i++)
\t\tif(geometryList[i])
\t\t\tgeometryList[i]->destroy();
\trwFree(geometryList);
\trwFree(frmlst.frames);
\treturn clump;

failgeo:"""
)
path.write_text(source, encoding="utf-8", newline="")

path = Path("vendor/librw/src/geometry.cpp")
source = path.read_text(encoding="utf-8")
replace_once(
"""void
Geometry::allocateData(void)
{
	// Geometry data
	// Pretty much copy pasted from ::create above
	int32 sz = this->numTriangles*sizeof(Triangle);
	if(this->flags & PRELIT)
		sz += this->numVertices*sizeof(RGBA);
	sz += this->numTexCoordSets*this->numVertices*sizeof(TexCoords);

	uint8 *data = (uint8*)rwNew(sz, MEMDUR_EVENT | ID_GEOMETRY);
	this->triangles = (Triangle*)data;
	data += this->numTriangles*sizeof(Triangle);
	for(int32 i = 0; i < this->numTriangles; i++)
		this->triangles[i].matId = 0xFFFF;
	if(this->flags & PRELIT){
		this->colors = (RGBA*)data;
		data += this->numVertices*sizeof(RGBA);
	}
	for(int32 i = 0; i < this->numTexCoordSets; i++){
		this->texCoords[i] = (TexCoords*)data;
		data += this->numVertices*sizeof(TexCoords);
	}

	// MorphTarget data
	// Bounding sphere is copied by realloc.
	sz = sizeof(MorphTarget) + this->numVertices*sizeof(V3d);
	if(this->flags & NORMALS)
		sz += this->numVertices*sizeof(V3d);

	MorphTarget *mt = (MorphTarget*)rwResize(this->morphTargets,
		sz*this->numMorphTargets, MEMDUR_EVENT | ID_GEOMETRY);
	this->morphTargets = mt;
	V3d *vdata = (V3d*)&mt[this->numMorphTargets];
	for(int32 i = 0; i < this->numMorphTargets; i++){
		mt->parent = this;
		mt->vertices = nil;
		mt->normals = nil;
		if(this->numVertices){
			mt->vertices = vdata;
			vdata += this->numVertices;
			if(this->flags & NORMALS){
				mt->normals = vdata;
				vdata += this->numVertices;
			}
		}
		mt++;
	}
}""",
"""void
Geometry::allocateData(void)
{
	if(this->triangles != nil)
		return;
	if(this->numVertices < 0 || this->numVertices > 65535 ||
	   this->numTriangles < 0 || this->numTriangles > 65535 ||
	   this->numTexCoordSets < 0 || this->numTexCoordSets > 8 ||
	   this->numMorphTargets <= 0 || this->numMorphTargets > 16)
		return;

	uint64 dataSize = (uint64)this->numTriangles*sizeof(Triangle);
	if(this->flags & PRELIT)
		dataSize += (uint64)this->numVertices*sizeof(RGBA);
	dataSize += (uint64)this->numTexCoordSets*this->numVertices*sizeof(TexCoords);
	uint64 morphStride = sizeof(MorphTarget) + (uint64)this->numVertices*sizeof(V3d);
	if(this->flags & NORMALS)
		morphStride += (uint64)this->numVertices*sizeof(V3d);
	uint64 morphSize = morphStride*this->numMorphTargets;
	if(dataSize > 0x7FFFFFFFu || morphStride > 0x7FFFFFFFu ||
	   morphSize > 0x7FFFFFFFu)
		return;

	uint8 *data = dataSize ? (uint8*)rwNew((int32)dataSize, MEMDUR_EVENT | ID_GEOMETRY) : nil;
	if(dataSize && data == nil)
		return;
	MorphTarget *mt = (MorphTarget*)rwResize(this->morphTargets,
		(int32)morphSize, MEMDUR_EVENT | ID_GEOMETRY);
	if(mt == nil){
		rwFree(data);
		return;
	}

	this->triangles = (Triangle*)data;
	this->colors = nil;
	for(int32 i = 0; i < 8; i++)
		this->texCoords[i] = nil;
	if(data)
		data += this->numTriangles*sizeof(Triangle);
	for(int32 i = 0; i < this->numTriangles; i++)
		this->triangles[i].matId = 0xFFFF;
	if((this->flags & PRELIT) && this->numVertices){
		this->colors = (RGBA*)data;
		data += this->numVertices*sizeof(RGBA);
	}
	if(this->numVertices)
		for(int32 i = 0; i < this->numTexCoordSets; i++){
			this->texCoords[i] = (TexCoords*)data;
			data += this->numVertices*sizeof(TexCoords);
		}

	this->morphTargets = mt;
	V3d *vdata = (V3d*)&mt[this->numMorphTargets];
	for(int32 i = 0; i < this->numMorphTargets; i++){
		mt[i].parent = this;
		mt[i].vertices = nil;
		mt[i].normals = nil;
		if(this->numVertices){
			mt[i].vertices = vdata;
			vdata += this->numVertices;
			if(this->flags & NORMALS){
				mt[i].normals = vdata;
				vdata += this->numVertices;
			}
		}
	}
}"""
)
path.write_text(source, encoding="utf-8", newline="")

path = Path("vendor/librw/src/texture.cpp")
source = path.read_text(encoding="utf-8")
replace_once(
"""Texture*
Texture::streamRead(Stream *stream)
{
	uint32 length;
	char name[128], mask[128];
	if(!findChunk(stream, ID_STRUCT, nil, nil)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	uint32 filterAddressing = stream->readU32();
	// if V addressing is 0, copy U
	if((filterAddressing & 0xF000) == 0)
		filterAddressing |= (filterAddressing&0xF00) << 4;

	// if using mipmap filter mode, set automipmapping,
	// if 0x10000 is set, set mipmapping

	if(!findChunk(stream, ID_STRING, &length, nil)){
		RWERROR((ERR_CHUNK, "STRING"));
		return nil;
	}
	stream->read8(name, length);

	if(!findChunk(stream, ID_STRING, &length, nil)){
		RWERROR((ERR_CHUNK, "STRING"));
		return nil;
	}
	stream->read8(mask, length);

	bool32 mipState = getMipmapping();""",
"""Texture*
Texture::streamRead(Stream *stream)
{
	uint32 length, structSize;
	char name[128] = {};
	char mask[128] = {};
	if(stream == nil || !findChunk(stream, ID_STRUCT, &structSize, nil) ||
	   structSize != sizeof(uint32)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	uint32 filterAddressing = 0;
	if(stream->read32(&filterAddressing, sizeof(filterAddressing)) != sizeof(filterAddressing))
		return nil;
	if((filterAddressing & 0xF000) == 0)
		filterAddressing |= (filterAddressing&0xF00) << 4;

	if(!findChunk(stream, ID_STRING, &length, nil) || length >= sizeof(name) ||
	   stream->read8(name, length) != length){
		RWERROR((ERR_CHUNK, "STRING"));
		return nil;
	}
	name[length] = '\\0';

	if(!findChunk(stream, ID_STRING, &length, nil) || length >= sizeof(mask) ||
	   stream->read8(mask, length) != length){
		RWERROR((ERR_CHUNK, "STRING"));
		return nil;
	}
	mask[length] = '\\0';

	bool32 mipState = getMipmapping();"""
)

replace_once(
"""Texture*
Texture::streamReadNative(Stream *stream)
{
	if(!findChunk(stream, ID_STRUCT, nil, nil)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	uint32 platform = stream->readU32();
	stream->seek(-16);""",
"""Texture*
Texture::streamReadNative(Stream *stream)
{
	uint32 structSize = 0;
	if(stream == nil || !findChunk(stream, ID_STRUCT, &structSize, nil) ||
	   structSize < sizeof(uint32)){
		RWERROR((ERR_CHUNK, "STRUCT"));
		return nil;
	}
	uint32 platform = 0;
	if(stream->read32(&platform, sizeof(platform)) != sizeof(platform))
		return nil;
	stream->seek(-16);"""
)

replace_once(
"""\tassert(0 && "unsupported platform");
\treturn nil;""",
"""\treturn nil;"""
)
path.write_text(source, encoding="utf-8", newline="")
