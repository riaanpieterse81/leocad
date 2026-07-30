#pragma once

#include "lc_mesh.h"

enum class lcAlignAnchorType
{
	Surface,
	Vertex,
	EdgeMidpoint,
	Origin,
	BoundingBoxCenter,
	BoundingBoxFace,
	BoundingBoxCorner,
	Connection
};

enum class lcAlignAnchorOrientation
{
	Point,
	Plane,
	Axis
};

struct lcAlignAnchor
{
	lcAlignAnchorType Type = lcAlignAnchorType::Surface;
	lcAlignAnchorOrientation Orientation = lcAlignAnchorOrientation::Point;
	lcVector3 Position;
	lcVector3 Normal;
	lcVector3 Tangent;
	lcPartConnectionType ConnectionType = lcPartConnectionType::Axle;
	lcPartConnectionGender ConnectionGender = lcPartConnectionGender::Male;
};

lcAlignAnchor lcTransformAlignAnchor(const lcAlignAnchor& Anchor, const lcMatrix44& Transform);
void lcAddMeshAlignAnchors(const lcMesh& Mesh, std::vector<lcAlignAnchor>& Anchors);

bool lcCalculateAlignTransform(const lcMatrix44& OriginalTransform, const lcAlignAnchor& SourceAnchor, const lcAlignAnchor& TargetAnchor,
	bool AlignOrientation, float RollDegrees, lcMatrix44& ResultTransform);
