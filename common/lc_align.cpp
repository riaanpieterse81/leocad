#include "lc_global.h"
#include "lc_align.h"

namespace
{
constexpr float gAlignEpsilon = 1.0e-6f;

bool NormalizeVector(const lcVector3& Vector, lcVector3& Normalized)
{
	const float LengthSquared = Vector.LengthSquared();

	if (LengthSquared <= gAlignEpsilon * gAlignEpsilon)
		return false;

	Normalized = Vector / sqrtf(LengthSquared);
	return true;
}

bool ProjectTangent(const lcVector3& Tangent, const lcVector3& Normal, lcVector3& Projected)
{
	return NormalizeVector(Tangent - Normal * lcDot(Tangent, Normal), Projected);
}

lcVector3 FindPerpendicular(const lcVector3& Normal)
{
	lcVector3 Basis;

	if (fabsf(Normal.x) <= fabsf(Normal.y) && fabsf(Normal.x) <= fabsf(Normal.z))
		Basis = lcVector3(1.0f, 0.0f, 0.0f);
	else if (fabsf(Normal.y) <= fabsf(Normal.z))
		Basis = lcVector3(0.0f, 1.0f, 0.0f);
	else
		Basis = lcVector3(0.0f, 0.0f, 1.0f);

	return lcNormalize(lcCross(Normal, Basis));
}

lcMatrix33 RotationBetween(const lcVector3& From, const lcVector3& To, const lcVector3* PreferredAxis)
{
	const float Dot = lcClamp(lcDot(From, To), -1.0f, 1.0f);

	if (Dot >= 1.0f - gAlignEpsilon)
		return lcMatrix33Identity();

	if (Dot <= -1.0f + gAlignEpsilon)
	{
		lcVector3 Axis;

		if (!PreferredAxis || !ProjectTangent(*PreferredAxis, From, Axis))
			Axis = FindPerpendicular(From);

		return lcMatrix33FromAxisAngle(Axis, LC_PI);
	}

	return lcMatrix33FromAxisAngle(lcCross(From, To), acosf(Dot));
}

void AddPointAnchor(std::vector<lcAlignAnchor>& Anchors, lcAlignAnchorType Type, const lcVector3& Position)
{
	lcAlignAnchor Anchor;
	Anchor.Type = Type;
	Anchor.Position = Position;
	Anchors.emplace_back(Anchor);
}

void AddPlaneAnchor(std::vector<lcAlignAnchor>& Anchors, const lcVector3& Position, const lcVector3& Normal, const lcVector3& Tangent)
{
	lcAlignAnchor Anchor;
	Anchor.Type = lcAlignAnchorType::BoundingBoxFace;
	Anchor.Orientation = lcAlignAnchorOrientation::Plane;
	Anchor.Position = Position;
	Anchor.Normal = Normal;
	Anchor.Tangent = Tangent;
	Anchors.emplace_back(Anchor);
}
}

lcAlignAnchor lcTransformAlignAnchor(const lcAlignAnchor& Anchor, const lcMatrix44& Transform)
{
	lcAlignAnchor Transformed = Anchor;
	Transformed.Position = lcMul31(Anchor.Position, Transform);

	if (Anchor.Orientation != lcAlignAnchorOrientation::Point)
	{
		NormalizeVector(lcMul30(Anchor.Normal, Transform), Transformed.Normal);
		ProjectTangent(lcMul30(Anchor.Tangent, Transform), Transformed.Normal, Transformed.Tangent);
	}

	return Transformed;
}

void lcAddMeshAlignAnchors(const lcMesh& Mesh, std::vector<lcAlignAnchor>& Anchors)
{
	AddPointAnchor(Anchors, lcAlignAnchorType::Origin, lcVector3(0.0f, 0.0f, 0.0f));

	const lcVector3& Min = Mesh.mBoundingBox.Min;
	const lcVector3& Max = Mesh.mBoundingBox.Max;
	const lcVector3 Center = (Min + Max) * 0.5f;
	AddPointAnchor(Anchors, lcAlignAnchorType::BoundingBoxCenter, Center);

	AddPlaneAnchor(Anchors, lcVector3(Min.x, Center.y, Center.z), lcVector3(-1.0f, 0.0f, 0.0f), lcVector3(0.0f, 1.0f, 0.0f));
	AddPlaneAnchor(Anchors, lcVector3(Max.x, Center.y, Center.z), lcVector3(1.0f, 0.0f, 0.0f), lcVector3(0.0f, 1.0f, 0.0f));
	AddPlaneAnchor(Anchors, lcVector3(Center.x, Min.y, Center.z), lcVector3(0.0f, -1.0f, 0.0f), lcVector3(1.0f, 0.0f, 0.0f));
	AddPlaneAnchor(Anchors, lcVector3(Center.x, Max.y, Center.z), lcVector3(0.0f, 1.0f, 0.0f), lcVector3(1.0f, 0.0f, 0.0f));
	AddPlaneAnchor(Anchors, lcVector3(Center.x, Center.y, Min.z), lcVector3(0.0f, 0.0f, -1.0f), lcVector3(1.0f, 0.0f, 0.0f));
	AddPlaneAnchor(Anchors, lcVector3(Center.x, Center.y, Max.z), lcVector3(0.0f, 0.0f, 1.0f), lcVector3(1.0f, 0.0f, 0.0f));

	lcVector3 Corners[8];
	lcGetBoxCorners(Mesh.mBoundingBox, Corners);

	for (const lcVector3& Corner : Corners)
		AddPointAnchor(Anchors, lcAlignAnchorType::BoundingBoxCorner, Corner);

	for (const lcPartConnection& Connection : Mesh.mConnections)
	{
		lcVector3 Axis;

		if (!NormalizeVector(Connection.End - Connection.Start, Axis))
			continue;

		lcVector3 Tangent;
		if (!ProjectTangent(Connection.Tangent, Axis, Tangent))
			Tangent = FindPerpendicular(Axis);

		for (int EndIndex = 0; EndIndex < 2; EndIndex++)
		{
			lcAlignAnchor Anchor;
			Anchor.Type = lcAlignAnchorType::Connection;
			Anchor.Orientation = lcAlignAnchorOrientation::Axis;
			Anchor.Position = EndIndex == 0 ? Connection.Start : Connection.End;
			Anchor.Normal = EndIndex == 0 ? -Axis : Axis;
			Anchor.Tangent = Tangent;
			Anchor.ConnectionType = Connection.Type;
			Anchor.ConnectionGender = Connection.Gender;
			Anchors.emplace_back(Anchor);
		}
	}
}

bool lcCalculateAlignTransform(const lcMatrix44& OriginalTransform, const lcAlignAnchor& SourceAnchor, const lcAlignAnchor& TargetAnchor,
	bool AlignOrientation, float RollDegrees, lcMatrix44& ResultTransform)
{
	lcMatrix33 NewRotation(OriginalTransform);

	if (AlignOrientation)
	{
		if (SourceAnchor.Orientation == lcAlignAnchorOrientation::Point || TargetAnchor.Orientation == lcAlignAnchorOrientation::Point)
			return false;

		lcVector3 SourceNormal;
		lcVector3 TargetNormal;

		if (!NormalizeVector(lcMul(SourceAnchor.Normal, NewRotation), SourceNormal) || !NormalizeVector(TargetAnchor.Normal, TargetNormal))
			return false;

		const lcVector3 DesiredNormal = -TargetNormal;
		lcVector3 SourceTangent;
		const bool HasSourceTangent = ProjectTangent(lcMul(SourceAnchor.Tangent, NewRotation), SourceNormal, SourceTangent);
		const lcMatrix33 AxisRotation = RotationBetween(SourceNormal, DesiredNormal, HasSourceTangent ? &SourceTangent : nullptr);
		lcMatrix33 DeltaRotation = AxisRotation;

		lcVector3 RotatedSourceTangent;
		lcVector3 TargetTangent;
		const bool HasRotatedSourceTangent = HasSourceTangent && ProjectTangent(lcMul(SourceTangent, AxisRotation), DesiredNormal, RotatedSourceTangent);
		const bool HasTargetTangent = ProjectTangent(TargetAnchor.Tangent, DesiredNormal, TargetTangent);
		float Roll = RollDegrees * LC_PI / 180.0f;

		if (HasRotatedSourceTangent && HasTargetTangent)
			Roll += atan2f(lcDot(lcCross(RotatedSourceTangent, TargetTangent), DesiredNormal), lcDot(RotatedSourceTangent, TargetTangent));

		if (fabsf(Roll) > gAlignEpsilon)
			DeltaRotation = lcMul(DeltaRotation, lcMatrix33FromAxisAngle(DesiredNormal, Roll));

		NewRotation = lcMul(NewRotation, DeltaRotation);
		NewRotation.Orthonormalize();
	}

	const lcVector3 NewTranslation = TargetAnchor.Position - lcMul(SourceAnchor.Position, NewRotation);
	ResultTransform = lcMatrix44(NewRotation, NewTranslation);
	return true;
}
