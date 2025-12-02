#include "scene/RoadGenerator.hpp"
#include <threepp/math/Vector3.hpp>

namespace {
// Calculate vector in XZ plane
// Used to find left/right offsets from road centerline
inline threepp::Vector3 perpendicular2D(const threepp::Vector3& tangent) {
    threepp::Vector3 perp(-tangent.z, 0, tangent.x); perp.normalize(); return perp;
}

// Compute forward direction at each point along the road curve
// Uses central difference for smooth tangents
inline threepp::Vector3 computeTangent(const threepp::Vector3* points, size_t count, size_t index) {
    if (count < 2) return {1.f,0.f,0.f};
    threepp::Vector3 tangent;
    if (index == 0) tangent = points[1] - points[0];  // Forward difference at start
    else if (index == count-1) tangent = points[index] - points[index-1];  // Backward difference at end
    else tangent = points[index+1] - points[index-1];  // Central difference
    tangent.y = 0.f;  // Flatten to XZ plane
    if (tangent.length() < 1e-5f) tangent.set(1.f,0.f,0.f);  // Fallback for degenerate case
    tangent.normalize(); return tangent;
}
}

using namespace threepp;

RoadGenerator::RoadGenerator(RoadMaterials materials) : materials_(std::move(materials)) {}

std::vector<Vector3> RoadGenerator::computeTangents(const std::vector<Vector3>& centers) {
    std::vector<Vector3> tangents(centers.size());
    for (size_t i=0; i<centers.size(); ++i) tangents[i] = computeTangent(centers.data(), centers.size(), i);
    return tangents;
}

/**
 * Create a flat ribbon mesh following the centerline path.
 * Used for road surface, curbs, and sidewalks.
 */
std::shared_ptr<Mesh> RoadGenerator::createRoadRibbon(const std::vector<Vector3>& centers, float width,
                                                       const std::shared_ptr<MeshPhongMaterial>& material) {
    if (centers.size() < 2) return nullptr;

    const float half = width*0.5f;
    std::vector<float> positions, normals, uvs;
    auto tangents = computeTangents(centers);
    float vCoord = 0.f;  // Accumulated V coordinate for texture mapping

    // Build segment-by-segment
    for (size_t i=0; i+1<centers.size(); ++i) {
        const Vector3& c0=centers[i], &c1=centers[i+1];

        // Calculate offsets at each endpoint
        const Vector3 p0=perpendicular2D(tangents[i])*half, p1=perpendicular2D(tangents[i+1])*half;

        // Four corners of this segment: L=left, R=right, 0=start, 1=end
        const Vector3 L0=c0+p0, R0=c0-p0, L1=c1+p1, R1=c1-p1;

        const float segLen=(c1-c0).length(), v0=vCoord, v1=vCoord+segLen;

        // Helper for pushing a triangle's data
        auto pushTri = [&](const Vector3& a, const Vector3& b, const Vector3& c,
                          float ua, float va, float ub, float vb, float uc, float vc) {
            positions.insert(positions.end(), {a.x,a.y,a.z, b.x,b.y,b.z, c.x,c.y,c.z});
            normals.insert(normals.end(), {0,1,0, 0,1,0, 0,1,0});  // Up-facing normals
            uvs.insert(uvs.end(), {ua,va, ub,vb, uc,vc});
        };

        // Two triangles form a kvadrat: (L0,L1,R1) and (L0,R1,R0)
        pushTri(L0,L1,R1, 0.f,v0, 0.f,v1, 1.f,v1);
        pushTri(L0,R1,R0, 0.f,v0, 1.f,v1, 1.f,v0);
        vCoord = v1;  // Advance texture V coordinate
    }

    auto geom = std::make_shared<BufferGeometry>();
    geom->setAttribute("position", FloatBufferAttribute::create(positions,3));
    geom->setAttribute("normal", FloatBufferAttribute::create(normals,3));
    geom->setAttribute("uv", FloatBufferAttribute::create(uvs,2));

    auto mesh = Mesh::create(geom, material); mesh->receiveShadow = true;
    return mesh;
}

/**
 * Create vertical wall mesh along a path (used for curbs/sidewalk edges).
 * sideSign determines normal direction: +1 = outward facing, -1 = inward facing
 */
std::shared_ptr<Mesh> RoadGenerator::createVerticalWall(const std::vector<Vector3>& centers, float y0, float y1,
                                                         const std::shared_ptr<MeshPhongMaterial>& material, int sideSign) {
    if (centers.size() < 2) return nullptr;

    std::vector<float> positions, normals, uvs;
    auto tangents = computeTangents(centers);
    float vCoord = 0.f;

    for (size_t i=0; i+1<centers.size(); ++i) {
        const Vector3& c0=centers[i], &c1=centers[i+1];
        const float segLen=(c1-c0).length(), v0=vCoord, v1=vCoord+segLen;

        Vector3 top0=c0, bot0=c0, top1=c1, bot1=c1;
        top0.y=y1; bot0.y=y0; top1.y=y1; bot1.y=y0;

        auto pushTri = [&](const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& n,
                           float ua, float va, float ub, float vb, float uc, float vc) {
            positions.insert(positions.end(), {a.x,a.y,a.z, b.x,b.y,b.z, c.x,c.y,c.z});
            normals.insert(normals.end(), {n.x,n.y,n.z, n.x,n.y,n.z, n.x,n.y,n.z});
            uvs.insert(uvs.end(), {ua,va, ub,vb, uc,vc});
        };

        Vector3 n = perpendicular2D(tangents[i]) * static_cast<float>(sideSign);
        pushTri(top0,bot0,bot1, n, 0.f,v0, 0.f,v1, 1.f,v1);
        pushTri(top0,bot1,top1, n, 0.f,v0, 1.f,v1, 1.f,v0);
        vCoord = v1;
    }

    auto geom = std::make_shared<BufferGeometry>();
    geom->setAttribute("position", FloatBufferAttribute::create(positions,3));
    geom->setAttribute("normal", FloatBufferAttribute::create(normals,3));
    geom->setAttribute("uv", FloatBufferAttribute::create(uvs,2));

    auto mesh = Mesh::create(geom, material); mesh->receiveShadow = true;
    return mesh;
}

void RoadGenerator::generateRoad(Group& parent, const std::vector<Vector3>& centerline,
                                 float roadWidth, float curbWidth, float curbHeight, float sidewalkWidth) {
    auto road = createRoadRibbon(centerline, roadWidth, materials_.road);
    if (road) parent.add(road);

    createLaneMarkings(parent, centerline, 0.01f);

    if (curbWidth < 0.05f && sidewalkWidth < 0.05f) return;

    auto tangents = computeTangents(centerline);
    const float halfRoad=roadWidth*0.5f, halfCurbTop=std::max(0.0f,curbWidth)*0.5f, halfSidewalk=std::max(0.0f,sidewalkWidth)*0.5f;

    std::vector<Vector3> leftCurbTop, rightCurbTop, leftInner, rightInner, leftSidewalk, rightSidewalk;

    for (size_t i=0; i<centerline.size(); ++i) {
        Vector3 p = perpendicular2D(tangents[i]);
        Vector3 li=centerline[i]+p*halfRoad, ri=centerline[i]-p*halfRoad; li.y=ri.y=0.0f;
        leftInner.push_back(li); rightInner.push_back(ri);

        Vector3 lt=centerline[i]+p*(halfRoad+halfCurbTop), rt=centerline[i]-p*(halfRoad+halfCurbTop);
        lt.y=rt.y=curbHeight+0.001f;
        leftCurbTop.push_back(lt); rightCurbTop.push_back(rt);

        Vector3 ls=centerline[i]+p*(halfRoad+curbWidth+halfSidewalk), rs=centerline[i]-p*(halfRoad+curbWidth+halfSidewalk);
        ls.y=rs.y=curbHeight+0.0015f;
        leftSidewalk.push_back(ls); rightSidewalk.push_back(rs);
    }

    if (curbWidth > 0.05f) {
        auto leftTop = createRoadRibbon(leftCurbTop, curbWidth, materials_.sidewalk);
        auto rightTop = createRoadRibbon(rightCurbTop, curbWidth, materials_.sidewalk);
        if (leftTop) parent.add(leftTop); if (rightTop) parent.add(rightTop);
    }

    if (curbHeight > 0.01f) {
        auto leftWall = createVerticalWall(leftInner, 0.0f, curbHeight, materials_.curbSide, +1);
        auto rightWall = createVerticalWall(rightInner, 0.0f, curbHeight, materials_.curbSide, -1);
        if (leftWall) parent.add(leftWall); if (rightWall) parent.add(rightWall);
    }

    if (sidewalkWidth > 0.05f) {
        auto leftSW = createRoadRibbon(leftSidewalk, sidewalkWidth, materials_.sidewalk);
        auto rightSW = createRoadRibbon(rightSidewalk, sidewalkWidth, materials_.sidewalk);
        if (leftSW) parent.add(leftSW); if (rightSW) parent.add(rightSW);
    }
}

void RoadGenerator::createLaneMarkings(Group& parent, const std::vector<Vector3>& centerline, float roadHeight) {
    if (centerline.size() < 2) return;

    const float dashLength=3.0f, gapLength=2.0f, markingWidth=0.2f, halfWidth=markingWidth*0.5f, heightOffset=0.02f;

    auto markingMaterial = MeshPhongMaterial::create();
    markingMaterial->color = {1.f,1.f,1.f}; markingMaterial->emissive = {0.9f,0.9f,0.9f};
    markingMaterial->emissiveIntensity=0.5f; markingMaterial->shininess=50; markingMaterial->side=Side::Double;
    markingMaterial->depthTest=markingMaterial->depthWrite=true;

    auto tangents = computeTangents(centerline);
    std::vector<float> positions, normals, uvs;
    bool inDash=true; float dashProgress=0.f;

    for (size_t i=0; i+1<centerline.size(); ++i) {
        const Vector3& c0=centerline[i], &c1=centerline[i+1];
        const float segmentLength=(c1-c0).length();
        const Vector3 p0=perpendicular2D(tangents[i]), p1=perpendicular2D(tangents[i+1]);

        float traveled=0.f;
        while (traveled < segmentLength) {
            float remainingInSegment=segmentLength-traveled;
            float currentCycleLength=inDash?dashLength:gapLength, remainingInCycle=currentCycleLength-dashProgress;
            float stepDistance=std::min(remainingInSegment, remainingInCycle);

            float t0=traveled/segmentLength, t1=(traveled+stepDistance)/segmentLength;
            Vector3 pos0=c0*(1.0f-t0)+c1*t0, pos1=c0*(1.0f-t1)+c1*t1;
            Vector3 perp0=p0*(1.0f-t0)+p1*t0, perp1=p0*(1.0f-t1)+p1*t1;
            pos0.y+=heightOffset; pos1.y+=heightOffset;

            if (inDash) {
                Vector3 L0=pos0+perp0*halfWidth, R0=pos0-perp0*halfWidth, L1=pos1+perp1*halfWidth, R1=pos1-perp1*halfWidth;
                auto pushTri = [&](const Vector3& a, const Vector3& b, const Vector3& c) {
                    positions.insert(positions.end(), {a.x,a.y,a.z, b.x,b.y,b.z, c.x,c.y,c.z});
                    normals.insert(normals.end(), {0,1,0, 0,1,0, 0,1,0});
                    uvs.insert(uvs.end(), {0,0, 0,1, 1,1});
                };
                pushTri(L0,L1,R1); pushTri(L0,R1,R0);
            }

            traveled+=stepDistance; dashProgress+=stepDistance;
            if (dashProgress >= currentCycleLength) { inDash=!inDash; dashProgress=0.f; }
        }
    }

    if (!positions.empty()) {
        auto geom = std::make_shared<BufferGeometry>();
        geom->setAttribute("position", FloatBufferAttribute::create(positions,3));
        geom->setAttribute("normal", FloatBufferAttribute::create(normals,3));
        geom->setAttribute("uv", FloatBufferAttribute::create(uvs,2));
        auto mesh = Mesh::create(geom, markingMaterial);
        mesh->receiveShadow=mesh->castShadow=false;
        parent.add(mesh);
    }
}