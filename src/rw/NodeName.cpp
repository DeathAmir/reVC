#include "common.h"

#include "NodeName.h"

static int32 gPluginOffset;

enum
{
	ID_NODENAME = MAKECHUNKID(rwVENDORID_ROCKSTAR, 0xFE),
};

#define NODENAMEEXT(o) (RWPLUGINOFFSET(char, o, gPluginOffset))

void*
NodeNameConstructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
	if(gPluginOffset >= 0)
		memset(NODENAMEEXT(object), 0, 24);
	return object;
}

void*
NodeNameDestructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
	return object;
}

void*
NodeNameCopy(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
	if(gPluginOffset >= 0 && dstObject && srcObject){
		strncpy(NODENAMEEXT(dstObject), NODENAMEEXT(srcObject), 23);
		NODENAMEEXT(dstObject)[23] = '\0';
	}
	return nil;
}

RwStream*
NodeNameStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
	if(stream == nil || object == nil || gPluginOffset < 0 || binaryLength < 0)
		return nil;
	char *name = NODENAMEEXT(object);
	memset(name, 0, 24);
	RwInt32 copyLength = binaryLength > 23 ? 23 : binaryLength;
	if(copyLength > 0 && RwStreamRead(stream, name, copyLength) != (RwUInt32)copyLength)
		return nil;
	if(binaryLength > copyLength)
		RwStreamSkip(stream, binaryLength - copyLength);
	name[copyLength] = '\0';
	name[23] = '\0';
	return stream;
}

RwStream*
NodeNameStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
	RwStreamWrite(stream, NODENAMEEXT(object), binaryLength);
	return stream;
}

RwInt32
NodeNameStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
	if(object == nil || gPluginOffset < 0)
		return 0;
	const char *name = NODENAMEEXT(object);
	RwInt32 length = 0;
	while(length < 23 && name[length] != '\0')
		length++;
	return length;
}

bool
NodeNamePluginAttach(void)
{
	gPluginOffset = RwFrameRegisterPlugin(24, ID_NODENAME,
                                NodeNameConstructor,
                                NodeNameDestructor,
                                NodeNameCopy);
	RwFrameRegisterPluginStream(ID_NODENAME,
		NodeNameStreamRead,
		NodeNameStreamWrite,
		NodeNameStreamGetSize);
	return gPluginOffset != -1;
}

char*
GetFrameNodeName(RwFrame *frame)
{
	if(frame == nil || gPluginOffset < 0)
		return nil;
	return NODENAMEEXT(frame);
}
