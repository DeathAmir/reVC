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

path.write_text(source, encoding="utf-8", newline="")

