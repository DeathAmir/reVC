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
"""		stream->read32(&m->boundingSphere, 4*4);
		int32 hasVertices = stream->readI32();
		int32 hasNormals = stream->readI32();
		if(hasVertices)
			stream->read32(m->vertices, 3*geo->numVertices*4);
		if(hasNormals)
			stream->read32(m->normals, 3*geo->numVertices*4);""",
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

