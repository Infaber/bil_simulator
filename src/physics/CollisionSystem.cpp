#include "physics/CollisionSystem.hpp"

using namespace threepp;

namespace {
    bool startsWith(const std::string& s, const char* prefix) {
        return s.rfind(prefix, 0) == 0;
    }
}

CollisionSystem::CollisionSystem(std::shared_ptr<Scene> scene)
    : scene_(std::move(scene)) {}

bool CollisionSystem::isObstacle(const Object3D& obj) {
    return startsWith(obj.name, "OBST_");
}

void CollisionSystem::ensureEntry(Mesh& mesh) {
    const Mesh* key = &mesh;
    if (entries_.find(key) != entries_.end()) return;
    auto geom = mesh.geometry();
    if (!geom) return;
    auto bvh = std::make_unique<BVH>();
    bvh->build(*geom);
    entries_.emplace(key, Entry{key, std::move(bvh)});
}

void CollisionSystem::pruneMissing(const std::unordered_set<const Mesh*>& current) {
    for (auto it = entries_.begin(); it != entries_.end(); ) {
        if (!current.count(it->first)) it = entries_.erase(it); else ++it;
    }
}

void CollisionSystem::updateIndex() {
    std::unordered_set<const Mesh*> current;
    scene_->traverseType<Mesh>([&](Mesh& mesh){
        if (isObstacle(mesh)) {
            current.insert(&mesh);
            ensureEntry(mesh);
        }
    });
    pruneMissing(current);
}

bool CollisionSystem::testSphereCollision(const Vector3& center, float radius) const {
    if (entries_.empty()) return false;
    Sphere s(center, radius);
    for (const auto& [key, entry] : entries_) {
        if (!entry.bvh) continue;
        const Mesh* mesh = entry.mesh;
        if (!mesh || !mesh->matrixWorld) continue;
        const auto hits = entry.bvh->intersect(s, *mesh->matrixWorld);
        if (!hits.empty()) return true;
    }
    return false;
}

