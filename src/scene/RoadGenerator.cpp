#include "scene/RoadGenerator.hpp"
#include <string>
#include <threepp/math/Vector3.hpp>

// Local copies of the small math helpers previously provided by utils/MathUtils.hpp.
// Keeping them local so we can remove the shared header safely.
namespace {
    inline threepp::Vector3 perpendicular2D(const threepp::Vector3& tangent) {
        threepp::Vector3 perpendicular(-tangent.z, 0, tangent.x);
        perpendicular.normalize();
        return perpendicular;
    }

    inline threepp::Vector3 computeTangent(const threepp::Vector3* points, size_t count, size_t index) {
        threepp::Vector3 tangent;
        if (count < 2) return threepp::Vector3(1.f, 0.f, 0.f);

        if (index == 0) {
            tangent = points[1] - points[0];
        } else if (index == count - 1) {
            tangent = points[index] - points[index - 1];
        } else {
            tangent = points[index + 1] - points[index - 1];
        }

        tangent.y = 0.f;
        if (tangent.length() < 1e-5f) {
            tangent.set(1.f, 0.f, 0.f);
        }
        tangent.normalize();
        return tangent;
    }
} // anonymous namespace

using namespace threepp;

RoadGenerator::RoadGenerator(RoadMaterials materials)
    : materials_(std::move(materials)) {}

std::vector<Vector3> RoadGenerator::computeTangents(const std::vector<Vector3>& centers) {
    std::vector<Vector3> tangents(centers.size());
    for (size_t i = 0; i < centers.size(); ++i) {
        tangents[i] = computeTangent(centers.data(), centers.size(), i);
    }
    return tangents;
}

std::shared_ptr<Mesh> RoadGenerator::createRoadRibbon(
    const std::vector<Vector3>& centers,
    float width,
    const std::shared_ptr<MeshPhongMaterial>& material) {

    if (centers.size() < 2) return nullptr;

    const float half = width * 0.5f;
    std::vector<float> positions, normals, uvs;

    auto tangents = computeTangents(centers);

    float vCoord = 0.f;
    for (size_t i = 0; i + 1 < centers.size(); ++i) {
        const Vector3& c0 = centers[i];
        const Vector3& c1 = centers[i + 1];
        const Vector3 p0 = perpendicular2D(tangents[i]) * half;
        const Vector3 p1 = perpendicular2D(tangents[i + 1]) * half;

        const Vector3 L0 = c0 + p0;
        const Vector3 R0 = c0 - p0;
        const Vector3 L1 = c1 + p1;
        const Vector3 R1 = c1 - p1;

        const float segLen = (c1 - c0).length();
        const float v0 = vCoord;
        const float v1 = vCoord + segLen;

        auto pushTri = [&](const Vector3& a, const Vector3& b, const Vector3& c,
                           float ua, float va, float ub, float vb, float uc, float vc) {
            positions.insert(positions.end(), {a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z});
            normals.insert(normals.end(), {0, 1, 0, 0, 1, 0, 0, 1, 0});
            uvs.insert(uvs.end(), {ua, va, ub, vb, uc, vc});
        };

        pushTri(L0, L1, R1, 0.f, v0, 0.f, v1, 1.f, v1);
        pushTri(L0, R1, R0, 0.f, v0, 1.f, v1, 1.f, v0);
        vCoord = v1;
    }

    auto geom = std::make_shared<BufferGeometry>();
    geom->setAttribute("position", FloatBufferAttribute::create(positions, 3));
    geom->setAttribute("normal", FloatBufferAttribute::create(normals, 3));
    geom->setAttribute("uv", FloatBufferAttribute::create(uvs, 2));

    auto mesh = Mesh::create(geom, material);
    mesh->receiveShadow = true;
    return mesh;
}

std::shared_ptr<Mesh> RoadGenerator::createVerticalWall(
    const std::vector<Vector3>& centers,
    float y0, float y1,
    const std::shared_ptr<MeshPhongMaterial>& material,
    int sideSign) {

    if (centers.size() < 2) return nullptr;

    std::vector<float> positions, normals, uvs;
    auto tangents = computeTangents(centers);

    float vCoord = 0.f;
    for (size_t i = 0; i + 1 < centers.size(); ++i) {
        const Vector3& c0 = centers[i];
        const Vector3& c1 = centers[i + 1];
        const float segLen = (c1 - c0).length();
        const float v0 = vCoord;
        const float v1 = vCoord + segLen;

        Vector3 top0 = c0; top0.y = y1;
        Vector3 bot0 = c0; bot0.y = y0;
        Vector3 top1 = c1; top1.y = y1;
        Vector3 bot1 = c1; bot1.y = y0;

        auto pushTri = [&](const Vector3& a, const Vector3& b, const Vector3& c,
                           const Vector3& n, float ua, float va, float ub, float vb, float uc, float vc) {
            positions.insert(positions.end(), {a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z});
            normals.insert(normals.end(), {n.x, n.y, n.z, n.x, n.y, n.z, n.x, n.y, n.z});
            uvs.insert(uvs.end(), {ua, va, ub, vb, uc, vc});
        };

        Vector3 n = perpendicular2D(tangents[i]) * static_cast<float>(sideSign);

        pushTri(top0, bot0, bot1, n, 0.f, v0, 0.f, v1, 1.f, v1);
        pushTri(top0, bot1, top1, n, 0.f, v0, 1.f, v1, 1.f, v0);

        vCoord = v1;
    }

    auto geom = std::make_shared<BufferGeometry>();
    geom->setAttribute("position", FloatBufferAttribute::create(positions, 3));
    geom->setAttribute("normal", FloatBufferAttribute::create(normals, 3));
    geom->setAttribute("uv", FloatBufferAttribute::create(uvs, 2));

    auto mesh = Mesh::create(geom, material);
    mesh->receiveShadow = true;
    return mesh;
}

void RoadGenerator::generateRoad(
    Group& parent,
    const std::vector<Vector3>& centerline,
    float roadWidth,
    float curbWidth,
    float curbHeight,
    float sidewalkWidth) {

    // Main road surface
    auto road = createRoadRibbon(centerline, roadWidth, materials_.road);
    if (road) parent.add(road);

    // Add lane markings (dashed white lines in the center)
    createLaneMarkings(parent, centerline, 0.01f);

    // Early return if no curbs/sidewalks
    if (curbWidth < 0.05f && sidewalkWidth < 0.05f) return;

    // Compute offset paths for curbs and sidewalks
    auto tangents = computeTangents(centerline);
    const float halfRoad = roadWidth * 0.5f;
    const float halfCurbTop = std::max(0.0f, curbWidth) * 0.5f;
    const float halfSidewalk = std::max(0.0f, sidewalkWidth) * 0.5f;

    std::vector<Vector3> leftCurbTop, rightCurbTop, leftInner, rightInner;
    std::vector<Vector3> leftSidewalk, rightSidewalk;

    for (size_t i = 0; i < centerline.size(); ++i) {
        Vector3 p = perpendicular2D(tangents[i]);

        // Inner road edge
        Vector3 li = centerline[i] + p * halfRoad; li.y = 0.0f;
        Vector3 ri = centerline[i] - p * halfRoad; ri.y = 0.0f;
        leftInner.push_back(li);
        rightInner.push_back(ri);

        // Curb top
        Vector3 lt = centerline[i] + p * (halfRoad + halfCurbTop); lt.y = curbHeight + 0.001f;
        Vector3 rt = centerline[i] - p * (halfRoad + halfCurbTop); rt.y = curbHeight + 0.001f;
        leftCurbTop.push_back(lt);
        rightCurbTop.push_back(rt);

        // Sidewalk
        Vector3 ls = centerline[i] + p * (halfRoad + curbWidth + halfSidewalk); ls.y = curbHeight + 0.0015f;
        Vector3 rs = centerline[i] - p * (halfRoad + curbWidth + halfSidewalk); rs.y = curbHeight + 0.0015f;
        leftSidewalk.push_back(ls);
        rightSidewalk.push_back(rs);
    }

    // Curb top surfaces
    if (curbWidth > 0.05f) {
        auto leftTop = createRoadRibbon(leftCurbTop, curbWidth, materials_.sidewalk);
        auto rightTop = createRoadRibbon(rightCurbTop, curbWidth, materials_.sidewalk);
        if (leftTop) parent.add(leftTop);
        if (rightTop) parent.add(rightTop);
    }

    // Vertical curb faces
    if (curbHeight > 0.01f) {
        auto leftWall = createVerticalWall(leftInner, 0.0f, curbHeight, materials_.curbSide, +1);
        auto rightWall = createVerticalWall(rightInner, 0.0f, curbHeight, materials_.curbSide, -1);
        if (leftWall) parent.add(leftWall);
        if (rightWall) parent.add(rightWall);
    }

    // Sidewalk surfaces
    if (sidewalkWidth > 0.05f) {
        auto leftSW = createRoadRibbon(leftSidewalk, sidewalkWidth, materials_.sidewalk);
        auto rightSW = createRoadRibbon(rightSidewalk, sidewalkWidth, materials_.sidewalk);
        if (leftSW) parent.add(leftSW);
        if (rightSW) parent.add(rightSW);
    }
}

void RoadGenerator::createLaneMarkings(
    Group& parent,
    const std::vector<Vector3>& centerline,
    float roadHeight) {

    if (centerline.size() < 2) return;

    // Configuration for dashed lane markings
    const float dashLength = 3.0f;      // Length of each dash
    const float gapLength = 2.0f;       // Gap between dashes
    const float markingWidth = 0.2f;    // Width of the lane marking (made wider)
    const float halfWidth = markingWidth * 0.5f;
    const float heightOffset = 0.02f;   // Offset above road to prevent z-fighting

    // Create white emissive material for lane markings
    auto markingMaterial = MeshPhongMaterial::create();
    markingMaterial->color = Color(1.0f, 1.0f, 1.0f); // White
    markingMaterial->emissive = Color(0.9f, 0.9f, 0.9f); // Bright emissive white
    markingMaterial->emissiveIntensity = 0.5f;
    markingMaterial->shininess = 50;
    markingMaterial->side = Side::Double; // Render both sides
    markingMaterial->depthTest = true;
    markingMaterial->depthWrite = true;

    auto tangents = computeTangents(centerline);

    std::vector<float> positions, normals, uvs;
    bool inDash = true;
    float dashProgress = 0.0f;

    for (size_t i = 0; i + 1 < centerline.size(); ++i) {
        const Vector3& c0 = centerline[i];
        const Vector3& c1 = centerline[i + 1];
        const float segmentLength = (c1 - c0).length();

        const Vector3 p0 = perpendicular2D(tangents[i]);
        const Vector3 p1 = perpendicular2D(tangents[i + 1]);

        // Traverse this segment and create dashes
        float traveled = 0.0f;
        while (traveled < segmentLength) {
            float remainingInSegment = segmentLength - traveled;
            float currentCycleLength = inDash ? dashLength : gapLength;
            float remainingInCycle = currentCycleLength - dashProgress;
            float stepDistance = std::min(remainingInSegment, remainingInCycle);

            // Interpolate positions along the segment
            float t0 = traveled / segmentLength;
            float t1 = (traveled + stepDistance) / segmentLength;

            Vector3 pos0 = c0 * (1.0f - t0) + c1 * t0;
            Vector3 pos1 = c0 * (1.0f - t1) + c1 * t1;
            Vector3 perp0 = p0 * (1.0f - t0) + p1 * t0;
            Vector3 perp1 = p0 * (1.0f - t1) + p1 * t1;

            // Add height offset above the road surface
            pos0.y += heightOffset;
            pos1.y += heightOffset;

            // Only create geometry if we're in a dash (not a gap)
            if (inDash) {
                Vector3 L0 = pos0 + perp0 * halfWidth;
                Vector3 R0 = pos0 - perp0 * halfWidth;
                Vector3 L1 = pos1 + perp1 * halfWidth;
                Vector3 R1 = pos1 - perp1 * halfWidth;

                // Create two triangles for this dash segment
                auto pushTri = [&](const Vector3& a, const Vector3& b, const Vector3& c) {
                    positions.insert(positions.end(), {a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z});
                    normals.insert(normals.end(), {0, 1, 0, 0, 1, 0, 0, 1, 0});
                    uvs.insert(uvs.end(), {0, 0, 0, 1, 1, 1});
                };

                pushTri(L0, L1, R1);
                pushTri(L0, R1, R0);
            }

            // Update progress
            traveled += stepDistance;
            dashProgress += stepDistance;

            // Check if we completed this dash/gap cycle
            if (dashProgress >= currentCycleLength) {
                inDash = !inDash;
                dashProgress = 0.0f;
            }
        }
    }

    // Create the mesh if we have any geometry
    if (!positions.empty()) {
        auto geom = std::make_shared<BufferGeometry>();
        geom->setAttribute("position", FloatBufferAttribute::create(positions, 3));
        geom->setAttribute("normal", FloatBufferAttribute::create(normals, 3));
        geom->setAttribute("uv", FloatBufferAttribute::create(uvs, 2));

        auto mesh = Mesh::create(geom, markingMaterial);
        mesh->receiveShadow = false;
        mesh->castShadow = false;
        parent.add(mesh);
    }
}
