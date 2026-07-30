#include "lc_global.h"
#include "lc_partconnection.h"

namespace
{
struct lcPrimitiveConnectionInfo
{
	const char* FileName;
	lcPartConnectionType Type;
	lcPartConnectionGender Gender;
	lcVector3 Start;
	lcVector3 End;
};

const lcPrimitiveConnectionInfo gPrimitiveConnections[] =
{
	{ "AXLEHOLE.DAT", lcPartConnectionType::Axle, lcPartConnectionGender::Female, lcVector3(0.0f, 0.0f, 0.0f), lcVector3(0.0f, 1.0f, 0.0f) },
	{ "AXL3HOLE.DAT", lcPartConnectionType::Axle, lcPartConnectionGender::Female, lcVector3(0.0f, 0.0f, 0.0f), lcVector3(0.0f, 1.0f, 0.0f) },
	{ "AXLEHOL4.DAT", lcPartConnectionType::Axle, lcPartConnectionGender::Female, lcVector3(0.0f, 0.0f, 0.0f), lcVector3(0.0f, 1.0f, 0.0f) },
	{ "AXLEHOL8.DAT", lcPartConnectionType::Axle, lcPartConnectionGender::Male, lcVector3(0.0f, 0.0f, 0.0f), lcVector3(0.0f, 1.0f, 0.0f) },
	{ "CONFRIC4.DAT", lcPartConnectionType::Pin, lcPartConnectionGender::Male, lcVector3(0.0f, 0.0f, 0.0f), lcVector3(0.0f, -20.0f, 0.0f) },
	{ "CONNHOLE.DAT", lcPartConnectionType::Pin, lcPartConnectionGender::Female, lcVector3(0.0f, -10.0f, 0.0f), lcVector3(0.0f, 10.0f, 0.0f) },
	{ "BEAMHOLE.DAT", lcPartConnectionType::Pin, lcPartConnectionGender::Female, lcVector3(0.0f, -10.0f, 0.0f), lcVector3(0.0f, 10.0f, 0.0f) },
	{ "PEGHOLE.DAT", lcPartConnectionType::Pin, lcPartConnectionGender::Female, lcVector3(0.0f, 0.0f, 0.0f), lcVector3(0.0f, 10.0f, 0.0f) }
};
}

bool lcGetPrimitiveConnection(const char* FileName, lcPartConnection& Connection)
{
	for (const lcPrimitiveConnectionInfo& PrimitiveConnection : gPrimitiveConnections)
	{
		if (strcmp(FileName, PrimitiveConnection.FileName))
			continue;

		Connection = lcPartConnection
		{
			PrimitiveConnection.Type,
			PrimitiveConnection.Gender,
			PrimitiveConnection.Start,
			PrimitiveConnection.End,
			lcVector3(1.0f, 0.0f, 0.0f)
		};
		return true;
	}

	return false;
}
