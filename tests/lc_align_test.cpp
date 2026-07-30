#include "lc_global.h"
#include "lc_align.h"
#include "lc_partconnection.h"

namespace
{
bool Near(float First, float Second, float Epsilon = 1.0e-4f)
{
	return fabsf(First - Second) <= Epsilon;
}

bool Near(const lcVector3& First, const lcVector3& Second, float Epsilon = 1.0e-4f)
{
	return Near(First.x, Second.x, Epsilon) && Near(First.y, Second.y, Epsilon) && Near(First.z, Second.z, Epsilon);
}

bool Near(const lcMatrix33& First, const lcMatrix33& Second, float Epsilon = 1.0e-4f)
{
	return Near(First.r[0], Second.r[0], Epsilon) && Near(First.r[1], Second.r[1], Epsilon) && Near(First.r[2], Second.r[2], Epsilon);
}

bool CheckAligned(const lcMatrix44& Transform, const lcAlignAnchor& Source, const lcAlignAnchor& Target, const lcVector3& ExpectedTangent)
{
	const lcAlignAnchor WorldSource = lcTransformAlignAnchor(Source, Transform);
	return Near(WorldSource.Position, Target.Position) && Near(WorldSource.Normal, -Target.Normal) && Near(WorldSource.Tangent, ExpectedTangent);
}

lcAlignAnchor OrientedAnchor(const lcVector3& Position, const lcVector3& Normal, const lcVector3& Tangent)
{
	lcAlignAnchor Anchor;
	Anchor.Orientation = lcAlignAnchorOrientation::Axis;
	Anchor.Position = Position;
	Anchor.Normal = Normal;
	Anchor.Tangent = Tangent;
	return Anchor;
}
}

int main()
{
	int Failures = 0;
	auto Check = [&Failures](bool Result, const char* Name)
	{
		if (!Result)
		{
			fprintf(stderr, "FAILED: %s\n", Name);
			Failures++;
		}
	};

	{
		lcPartConnection Connection;

		Check(lcGetPrimitiveConnection("AXLEHOLE.DAT", Connection), "closed axle-hole primitive connection");
		Check(Connection.Type == lcPartConnectionType::Axle && Connection.Gender == lcPartConnectionGender::Female, "closed axle-hole compatibility");

		Check(lcGetPrimitiveConnection("AXL3HOLE.DAT", Connection), "three-lobe axle-hole primitive connection");
		Check(Connection.Type == lcPartConnectionType::Axle && Connection.Gender == lcPartConnectionGender::Female, "three-lobe axle-hole compatibility");
		Check(lcGetPrimitiveConnection("AXL2HOLE.DAT", Connection), "reduced axle-hole primitive connection");
		Check(lcGetPrimitiveConnection("AXLEHOL5.DAT", Connection), "two-sided open axle-hole primitive connection");

		Check(lcGetPrimitiveConnection("AXLEHOL4.DAT", Connection), "open axle-hole primitive connection");
		Check(Connection.Type == lcPartConnectionType::Axle && Connection.Gender == lcPartConnectionGender::Female, "open axle-hole compatibility");
		Check(Near(Connection.Start, lcVector3(0.0f, 0.0f, 0.0f)) && Near(Connection.End, lcVector3(0.0f, 1.0f, 0.0f)), "open axle-hole axis");

		Check(lcGetPrimitiveConnection("AXLEHOL8.DAT", Connection), "axle perimeter primitive connection");
		Check(Connection.Type == lcPartConnectionType::Axle && Connection.Gender == lcPartConnectionGender::Male, "axle perimeter compatibility");

		Check(lcGetPrimitiveConnection("CONFRIC4.DAT", Connection), "friction-pin primitive connection");
		Check(Connection.Type == lcPartConnectionType::Pin && Connection.Gender == lcPartConnectionGender::Male, "friction-pin compatibility");
		Check(Near(Connection.Start, lcVector3(0.0f, 0.0f, 0.0f)) && Near(Connection.End, lcVector3(0.0f, -20.0f, 0.0f)), "friction-pin axis");
		Check(lcGetPrimitiveConnection("CONNECT.DAT", Connection), "pin primitive connection");
		Check(Connection.Type == lcPartConnectionType::Pin && Connection.Gender == lcPartConnectionGender::Male, "pin compatibility");
		Check(Near(Connection.Start, lcVector3(0.0f, 0.0f, 0.0f)) && Near(Connection.End, lcVector3(0.0f, -20.0f, 0.0f)), "pin axis");
		Check(lcGetPrimitiveConnection("CONNECT7.DAT", Connection), "thin-rib pin primitive connection");

		Check(lcGetPrimitiveConnection("CONNHOLE.DAT", Connection), "connector-hole primitive connection");
		Check(Connection.Type == lcPartConnectionType::Pin && Connection.Gender == lcPartConnectionGender::Female, "connector-hole compatibility");
		Check(lcGetPrimitiveConnection("CONNHOL2.DAT", Connection), "extended connector-hole primitive connection");
		Check(lcGetPrimitiveConnection("CONNHOL3.DAT", Connection), "one-sided connector-hole primitive connection");
		Check(Near(Connection.Start, lcVector3(0.0f, -10.0f, 0.0f)) && Near(Connection.End, lcVector3(0.0f, 8.0f, 0.0f)), "one-sided connector-hole axis");

		Check(lcGetPrimitiveConnection("BEAMHOLE.DAT", Connection), "beam-hole primitive connection");
		Check(Connection.Type == lcPartConnectionType::Pin && Connection.Gender == lcPartConnectionGender::Female, "beam-hole compatibility");
		Check(Near(Connection.Start, lcVector3(0.0f, -10.0f, 0.0f)) && Near(Connection.End, lcVector3(0.0f, 10.0f, 0.0f)), "beam-hole axis");
		Check(lcGetPrimitiveConnection("BEAMHOL2.DAT", Connection), "half-width beam-hole primitive connection");
		Check(Near(Connection.Start, lcVector3(0.0f, -5.0f, 0.0f)) && Near(Connection.End, lcVector3(0.0f, 5.0f, 0.0f)), "half-width beam-hole axis");

		Check(lcGetPrimitiveConnection("PEGHOLE.DAT", Connection), "peg-hole entrance primitive connection");
		Check(Connection.Type == lcPartConnectionType::Pin && Connection.Gender == lcPartConnectionGender::Female, "peg-hole compatibility");
		Check(Near(Connection.Start, lcVector3(0.0f, 0.0f, 0.0f)) && Near(Connection.End, lcVector3(0.0f, 10.0f, 0.0f)), "peg-hole entrance-to-center axis");
		Check(lcGetPrimitiveConnection("PEGHOLE2.DAT", Connection), "extended peg-hole primitive connection");
		Check(lcGetPrimitiveConnection("PEGHOLE4.DAT", Connection), "short extended peg-hole primitive connection");
		Check(lcGetPrimitiveConnection("PEGHOLE5.DAT", Connection), "medium extended peg-hole primitive connection");

		Check(!lcGetPrimitiveConnection("RECT.DAT", Connection), "non-connector primitive rejected");
	}

	{
		const lcMatrix33 Rotation = lcMatrix33RotationZ(LC_PI * 0.5f);
		const lcMatrix44 Original(Rotation, lcVector3(3.0f, 4.0f, 5.0f));
		lcAlignAnchor Source;
		Source.Position = lcVector3(2.0f, 0.0f, 0.0f);
		lcAlignAnchor Target;
		Target.Position = lcVector3(10.0f, 20.0f, 30.0f);
		lcMatrix44 Result;

		Check(lcCalculateAlignTransform(Original, Source, Target, false, 0, Result), "position-only calculation");
		Check(Near(lcMul31(Source.Position, Result), Target.Position), "position-only anchor placement");
		Check(Near(lcMatrix33(Result), Rotation), "position-only preserves rotation");
	}

	{
		const lcAlignAnchor Source = OrientedAnchor(lcVector3(1.0f, 2.0f, 3.0f), lcVector3(1.0f, 0.0f, 0.0f), lcVector3(0.0f, 1.0f, 0.0f));
		const lcAlignAnchor Target = OrientedAnchor(lcVector3(20.0f, 30.0f, 40.0f), lcVector3(0.0f, -1.0f, 0.0f), lcVector3(1.0f, 0.0f, 0.0f));
		lcMatrix44 Result;

		Check(lcCalculateAlignTransform(lcMatrix44Identity(), Source, Target, true, 0, Result), "oriented calculation");
		Check(CheckAligned(Result, Source, Target, Target.Tangent), "oriented frame alignment");
	}

	{
		const lcAlignAnchor Source = OrientedAnchor(lcVector3(0.0f, 0.0f, 1.0f), lcVector3(0.0f, 0.0f, 1.0f), lcVector3(1.0f, 0.0f, 0.0f));
		const lcAlignAnchor Target = OrientedAnchor(lcVector3(7.0f, 8.0f, 9.0f), lcVector3(0.0f, 0.0f, 1.0f), lcVector3(1.0f, 0.0f, 0.0f));
		lcMatrix44 Result;

		Check(lcCalculateAlignTransform(lcMatrix44Identity(), Source, Target, true, 0, Result), "opposite-axis calculation");
		Check(CheckAligned(Result, Source, Target, Target.Tangent), "opposite-axis frame alignment");
	}

	{
		const lcAlignAnchor Source = OrientedAnchor(lcVector3(0.0f, 0.0f, 0.0f), lcVector3(0.0f, 0.0f, 1.0f), lcVector3(1.0f, 0.0f, 0.0f));
		const lcAlignAnchor Target = OrientedAnchor(lcVector3(5.0f, 6.0f, 7.0f), lcVector3(0.0f, 0.0f, -1.0f), lcVector3(1.0f, 0.0f, 0.0f));
		lcMatrix44 Result;

		Check(lcCalculateAlignTransform(lcMatrix44Identity(), Source, Target, true, 90.0f, Result), "90-degree roll calculation");
		Check(CheckAligned(Result, Source, Target, lcVector3(0.0f, 1.0f, 0.0f)), "90-degree roll frame alignment");
	}

	{
		const lcAlignAnchor Source = OrientedAnchor(lcVector3(0.0f, 0.0f, 0.0f), lcVector3(0.0f, 0.0f, 1.0f), lcVector3(1.0f, 0.0f, 0.0f));
		const lcAlignAnchor Target = OrientedAnchor(lcVector3(5.0f, 6.0f, 7.0f), lcVector3(0.0f, 0.0f, -1.0f), lcVector3(1.0f, 0.0f, 0.0f));
		lcMatrix44 Result;
		const float Angle = 15.0f * LC_PI / 180.0f;

		Check(lcCalculateAlignTransform(lcMatrix44Identity(), Source, Target, true, 15.0f, Result), "15-degree roll calculation");
		Check(CheckAligned(Result, Source, Target, lcVector3(cosf(Angle), sinf(Angle), 0.0f)), "15-degree roll frame alignment");
	}

	{
		const lcMatrix44 Parent(lcMatrix33RotationY(0.37f), lcVector3(100.0f, -20.0f, 8.0f));
		const lcAlignAnchor Source = OrientedAnchor(lcVector3(4.0f, 5.0f, 6.0f), lcVector3(0.0f, 1.0f, 0.0f), lcVector3(1.0f, 0.0f, 0.0f));
		const lcAlignAnchor Target = OrientedAnchor(lcVector3(-3.0f, 42.0f, 11.0f), lcVector3(1.0f, 0.0f, 0.0f), lcVector3(0.0f, 0.0f, 1.0f));
		lcMatrix44 Result;

		Check(lcCalculateAlignTransform(Parent, Source, Target, true, 0, Result), "rotated-instance calculation");
		Check(CheckAligned(Result, Source, Target, Target.Tangent), "rotated-instance frame alignment");
	}

	{
		lcAlignAnchor Source;
		lcAlignAnchor Target;
		Target.Orientation = lcAlignAnchorOrientation::Axis;
		Target.Normal = lcVector3(0.0f, 0.0f, 1.0f);
		lcMatrix44 Result;

		Check(!lcCalculateAlignTransform(lcMatrix44Identity(), Source, Target, true, 0, Result), "point anchor rejects orientation mode");
	}

	if (!Failures)
		fprintf(stdout, "All lc_align tests passed.\n");

	return Failures ? 1 : 0;
}
