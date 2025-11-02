#include "physics/PhysicsWorld.hpp"

#include <btBulletDynamicsCommon.h>
#include <threepp/math/Box3.hpp>
#include <threepp/math/Matrix4.hpp>
#include <threepp/math/Euler.hpp>
#include <iostream>
#include <cmath>
#include <algorithm>

using namespace threepp;

namespace {
    bool startsWith(const std::string& s, const char* prefix) {
        return s.rfind(prefix, 0) == 0;
    }

    btVector3 toBt(const Vector3& v) { return btVector3(v.x, v.y, v.z); }

    // Extract yaw from a btTransform basis (assuming yaw-pitch-roll order and mostly upright)
    float yawFromBasis(const btMatrix3x3& m) {
        // yaw (around Y): atan2(m02, m00) in a XZ forward convention
        btScalar y = btAtan2(m[0][2], m[2][2]);
        (void)y;
        btVector3 fwd = m.getColumn(2); // Z column
        return std::atan2((float)fwd.x(), (float)fwd.z());
    }
}

PhysicsWorld::PhysicsWorld(std::shared_ptr<threepp::Scene> scene, const EnvironmentConfig& cfg)
    : scene_(std::move(scene)), cfg_(cfg) {
    collisionCfg_ = new btDefaultCollisionConfiguration();
    dispatcher_ = new btCollisionDispatcher(collisionCfg_);
    broadphase_ = new btDbvtBroadphase();
    solver_ = new btSequentialImpulseConstraintSolver();
    world_ = new btDiscreteDynamicsWorld(dispatcher_, broadphase_, solver_, collisionCfg_);
    world_->setGravity(btVector3(0, -9.81f, 0));
}

PhysicsWorld::~PhysicsWorld() {
    // Remove and delete car body/shape
    destroyCar();
    // ...existing code...
    for (auto& kv : statics_) {
        if (kv.second.body) {
            world_->removeRigidBody(kv.second.body);
            delete kv.second.body->getMotionState();
            delete kv.second.body;
        }
        delete kv.second.shape;
    }
    statics_.clear();

    delete world_; world_ = nullptr;
    delete solver_; solver_ = nullptr;
    delete broadphase_; broadphase_ = nullptr;
    delete dispatcher_; dispatcher_ = nullptr;
    delete collisionCfg_; collisionCfg_ = nullptr;
}

bool PhysicsWorld::isObstacle(const threepp::Object3D& obj) {
    const std::string& n = obj.name;
    return startsWith(n, "OBST_");
}

void PhysicsWorld::computeWorldAABB(threepp::Object3D& obj, threepp::Box3& outBox) {
    outBox.setFromObject(obj);
}

void PhysicsWorld::ensureStaticBody(threepp::Mesh& mesh) {
    const threepp::Mesh* key = &mesh;
    if (statics_.find(key) != statics_.end()) return;

    // Compute world-space AABB for this mesh
    threepp::Box3 box; computeWorldAABB(mesh, box);
    threepp::Vector3 size; box.getSize(size);
    threepp::Vector3 center; box.getCenter(center);

    // Avoid degenerate shapes
    const float hx = std::max(0.05f, size.x * 0.5f);
    const float hy = std::max(0.05f, size.y * 0.5f);
    const float hz = std::max(0.05f, size.z * 0.5f);

    auto* shape = new btBoxShape(btVector3(hx, hy, hz));

    btTransform tr; tr.setIdentity();
    tr.setOrigin(btVector3(center.x, center.y, center.z));

    btDefaultMotionState* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo rbInfo(0.0, motion, shape);
    btRigidBody* body = new btRigidBody(rbInfo);
    body->setFriction(0.9f);
    body->setRestitution(0.0f);

    world_->addRigidBody(body);

    statics_.emplace(key, StaticEntry{key, shape, body});
}

void PhysicsWorld::pruneMissingStatics(const std::unordered_set<const threepp::Mesh*>& current) {
    for (auto it = statics_.begin(); it != statics_.end(); ) {
        if (!current.count(it->first)) {
            // remove
            if (it->second.body) {
                world_->removeRigidBody(it->second.body);
                delete it->second.body->getMotionState();
                delete it->second.body;
            }
            delete it->second.shape;
            it = statics_.erase(it);
        } else {
            ++it;
        }
    }
}

void PhysicsWorld::updateIndex() {
    std::unordered_set<const threepp::Mesh*> current;
    scene_->traverseType<threepp::Mesh>([&](threepp::Mesh& mesh){
        if (isObstacle(mesh)) {
            current.insert(&mesh);
            ensureStaticBody(mesh);
        }
    });
    pruneMissingStatics(current);
}

void PhysicsWorld::destroyCar() {
    if (carBody_) {
        world_->removeRigidBody(carBody_);
        delete carBody_->getMotionState();
        delete carBody_;
        carBody_ = nullptr;
    }
    if (carShape_) {
        delete carShape_;
        carShape_ = nullptr;
    }
}

void PhysicsWorld::createCarBodyFromMesh() {
    if (!carMesh_) return;

    // Compute bounds to size the car collision shape
    threepp::Box3 box; box.setFromObject(*carMesh_);
    threepp::Vector3 size; box.getSize(size);
    threepp::Vector3 center; box.getCenter(center);

    // Use a box shape sized from the mesh; ensure non-degenerate
    const btVector3 halfExtents(std::max(0.5f, size.x * 0.5f),
                                std::max(0.3f, size.y * 0.5f),
                                std::max(1.0f, size.z * 0.5f));

    carHalfHeight_ = halfExtents.getY();

    carShape_ = new btBoxShape(halfExtents);

    btTransform tr; tr.setIdentity();
    tr.setOrigin(btVector3(center.x, center.y, center.z));

    btVector3 inertia(0,0,0);
    carShape_->calculateLocalInertia(carMass_, inertia);

    btDefaultMotionState* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo rbInfo(carMass_, motion, carShape_, inertia);
    carBody_ = new btRigidBody(rbInfo);

    // Lock to XZ plane: no Y translation; only yaw rotation
    carBody_->setLinearFactor(btVector3(1, 0, 1));
    carBody_->setAngularFactor(btVector3(0, 1, 0));

    carBody_->setFriction(1.0f);
    carBody_->setRollingFriction(0.2f);
    carBody_->setRestitution(0.0f);

    world_->addRigidBody(carBody_);
}

void PhysicsWorld::setCarMesh(const std::shared_ptr<threepp::Group>& carMesh) {
    carMesh_ = carMesh;
    destroyCar();
    createCarBodyFromMesh();
}

void PhysicsWorld::resetCar() {
    if (!carBody_) return;
    btTransform tr; tr.setIdentity();
    // Place at origin X/Z with proper height based on road/curb profile
    const float baseY = heightAt(0.0f, 0.0f) + carHalfHeight_;
    tr.setOrigin(btVector3(0, baseY, 0));
    carBody_->setWorldTransform(tr);
    carBody_->getMotionState()->setWorldTransform(tr);
    carBody_->setLinearVelocity(btVector3(0,0,0));
    carBody_->setAngularVelocity(btVector3(0,0,0));
}

void PhysicsWorld::applyInput(const CarInput& input, float dt) {
    if (!carBody_) return;

    // Read current transform
    btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
    const btMatrix3x3& basis = tr.getBasis();
    btVector3 forward = basis.getColumn(2); // +Z forward in our render
    forward.setY(0); forward.normalize();

    // Current velocity projected on XZ
    btVector3 vel = carBody_->getLinearVelocity();
    vel.setY(0);
    const float speed = (float)vel.dot(forward);

    float targetSpeed = speed;
    if (input.forward) targetSpeed += carAccel_ * dt;
    else if (input.backward) targetSpeed -= carBrake_ * dt;
    else {
        // friction toward 0
        const float kFric = 10.f;
        if (targetSpeed > 0) targetSpeed = std::max(0.f, targetSpeed - kFric * dt);
        else if (targetSpeed < 0) targetSpeed = std::min(0.f, targetSpeed + kFric * dt);
    }
    targetSpeed = std::clamp(targetSpeed, -carMaxSpeed_ * 0.5f, carMaxSpeed_);

    // Build new velocity vector along forward plus keep any lateral drift damped
    btVector3 newVel = forward * targetSpeed;
    // Dampen lateral component
    btVector3 right = basis.getColumn(0); right.setY(0); right.normalize();
    float lateral = (float)vel.dot(right);
    newVel += right * (lateral * 0.2f); // small preservation

    carBody_->setLinearVelocity(btVector3(newVel.x(), 0, newVel.z()));

    // Turning: angular velocity around Y depending on input and speed fraction
    float turnFactor = std::min(1.f, std::abs(targetSpeed) / carMaxSpeed_);
    float yawRate = 0.f;
    if (input.left) yawRate += carTurnRate_ * turnFactor;
    if (input.right) yawRate -= carTurnRate_ * turnFactor;
    carBody_->setAngularVelocity(btVector3(0, yawRate, 0));
}

float PhysicsWorld::heightAt(float x, float z) const {
    // Road centerline x at z
    const float xRoad = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
    const float lateral = x - xRoad;
    const float absL = std::abs(lateral);

    const float halfRoad = cfg_.roadWidth * 0.5f;
    const float curbW = std::max(0.0f, cfg_.curbWidth);
    const float curbH = std::max(0.0f, cfg_.curbHeight);

    if (absL <= halfRoad) {
        // On road
        return 0.0f;
    }
    // On or beyond curb (including sidewalk): curb top height
    // Optional small smoothing band at road edge to avoid hard pop
    const float band = 0.05f;
    if (absL <= halfRoad + band) {
        const float t = std::clamp((absL - halfRoad) / band, 0.0f, 1.0f);
        return curbH * t;
    }
    return curbH;
}

void PhysicsWorld::step(float dt) {
    if (!world_) return;

    // Update knockback cooldown timer
    if (knockCooldown_ > 0.f) {
        knockCooldown_ = std::max(0.f, knockCooldown_ - dt);
    }

    // Step Bullet simulation
    world_->stepSimulation(dt, 2, 1.0f / 120.0f);

    // Collision knockback handling for the car
    if (carBody_) {
        bool collided = false;
        btVector3 accumNormal(0, 0, 0);

        btDispatcher* disp = world_->getDispatcher();
        const int numManifolds = disp ? disp->getNumManifolds() : 0;
        for (int i = 0; i < numManifolds; ++i) {
            btPersistentManifold* manifold = disp->getManifoldByIndexInternal(i);
            const btCollisionObject* a = manifold->getBody0();
            const btCollisionObject* b = manifold->getBody1();
            if (a != carBody_ && b != carBody_) continue;

            const int numContacts = manifold->getNumContacts();
            for (int j = 0; j < numContacts; ++j) {
                const btManifoldPoint& pt = manifold->getContactPoint(j);
                if (pt.getDistance() <= 0.02f) { // in contact or slightly penetrating
                    // Require actual penetration to avoid spurious slowdowns from grazing contacts
                    if (pt.getDistance() >= 0.0f) continue;
                     btVector3 n = pt.m_normalWorldOnB; // points from B -> A
                     // For separation: move A along +n, move B along -n
                     if (b == carBody_) n = -n; // car is B => use -n; car is A => use +n
                     n.setY(0);
                     if (n.length2() > 1e-6) {
                         n.normalize();
                         accumNormal += n;
                     }
                     collided = true;
                 }
            }
        }

        if (collided && knockCooldown_ <= 0.f) {
            btVector3 backDir(0, 0, 0);
            if (accumNormal.length2() > 1e-6) {
                backDir = accumNormal.normalized();
            } else {
                // Fallback: opposite of current planar velocity, else opposite forward
                btVector3 vel = carBody_->getLinearVelocity();
                vel.setY(0);
                if (vel.length2() > 1e-6) backDir = -vel.normalized();
                else {
                    btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
                    btVector3 fwd = tr.getBasis().getColumn(2); fwd.setY(0);
                    backDir = (-fwd).normalized();
                }
            }

            // Compute reverse speed based on incoming speed, clamped
            btVector3 vel = carBody_->getLinearVelocity();
            vel.setY(0);
            float incoming = std::sqrt((float)vel.length2());

            // Ignore tiny bumps to avoid random slowdowns
            if (incoming >= 0.8f) {
                float backSpeed = std::clamp(incoming * knockbackFactor_, knockbackMin_, knockbackMax_);

                // Apply reverse planar velocity and small positional nudge
                btVector3 newVel = backDir * backSpeed;
                carBody_->setLinearVelocity(btVector3(newVel.x(), 0, newVel.z()));

                btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
                btVector3 pos = tr.getOrigin();
                pos += backDir * knockNudge_;
                tr.setOrigin(pos);
                carBody_->setWorldTransform(tr);
                carBody_->getMotionState()->setWorldTransform(tr);

                // Short cooldown to avoid repeated knockbacks while resting against an obstacle
                knockCooldown_ = 0.35f;
            }
        }

        // Adjust Y to follow curb/sidewalk height profile so the car climbs up/down
        btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
        btVector3 pos = tr.getOrigin();
        float targetY = heightAt((float)pos.x(), (float)pos.z()) + carHalfHeight_;
        // Snap (or smooth) to target height; snap is fine due to tiny band smoothing
        pos.setY(targetY);
        tr.setOrigin(pos);
        carBody_->setWorldTransform(tr);
        carBody_->getMotionState()->setWorldTransform(tr);
    }

    // Sync car mesh from physics
    if (carBody_ && carMesh_) {
        btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
        const btVector3 p = tr.getOrigin();
        carMesh_->position.set((float)p.x(), (float)p.y(), (float)p.z());

        const btMatrix3x3& b = tr.getBasis();
        float yaw = yawFromBasis(b);
        carMesh_->rotation.y = yaw;
    }
}
