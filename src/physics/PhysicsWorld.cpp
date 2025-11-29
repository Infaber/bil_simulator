#include "physics/PhysicsWorld.hpp"
#include "game/PowerupManager.hpp"
#include <string>
#include <btBulletDynamicsCommon.h>
#include <threepp/math/Box3.hpp>
#include <threepp/math/Euler.hpp>
#include <iostream>
#include <cmath>
#include <algorithm>

// Local helpers
namespace {
    inline bool startsWith(const std::string& s, const char* prefix) {
        return s.rfind(prefix, 0) == 0;
    }

    inline float yawFromBasis(const btMatrix3x3& basis) {
        const btVector3 forward = basis.getColumn(2);
        return std::atan2(static_cast<float>(forward.x()),
                         static_cast<float>(forward.z()));
    }
}

using namespace threepp;


PhysicsWorld::PhysicsWorld(std::shared_ptr<Scene> scene, const EnvironmentConfig& cfg)
    : scene_(std::move(scene)), cfg_(cfg) {

    // Initialize Bullet Physics components
    collisionCfg_ = new btDefaultCollisionConfiguration();
    dispatcher_ = new btCollisionDispatcher(collisionCfg_);
    broadphase_ = new btDbvtBroadphase();
    solver_ = new btSequentialImpulseConstraintSolver();

    // Create dynamics world
    world_ = new btDiscreteDynamicsWorld(
        dispatcher_, broadphase_, solver_, collisionCfg_
    );

    // Set realistic gravity
    constexpr float earthGravity = -9.81f;
    world_->setGravity(btVector3(0, earthGravity, 0));

    // Create infinite static ground plane at y=0 for raycasting support
    groundShape_ = new btStaticPlaneShape(btVector3(0, 1, 0), 0.0f);
    {
        btTransform tr;
        tr.setIdentity();
        auto* motion = new btDefaultMotionState(tr);
        btRigidBody::btRigidBodyConstructionInfo info(0.0f, motion, groundShape_);
        groundBody_ = new btRigidBody(info);
        groundBody_->setFriction(1.0f);
        groundBody_->setRestitution(0.0f);
        world_->addRigidBody(groundBody_);
    }
}

PhysicsWorld::~PhysicsWorld() {
    destroyCar();

    // Clean up static obstacles
    for (auto& [meshPtr, entry] : statics_) {
        if (entry.body) {
            world_->removeRigidBody(entry.body);
            delete entry.body->getMotionState();
            delete entry.body;
        }
        delete entry.shape;
    }
    statics_.clear();

    // Remove ground
    if (groundBody_) {
        world_->removeRigidBody(groundBody_);
        delete groundBody_->getMotionState();
        delete groundBody_;
        groundBody_ = nullptr;
    }
    if (groundShape_) {
        delete groundShape_;
        groundShape_ = nullptr;
    }

    // Clean up Bullet Physics (order matters)
    delete world_;
    delete solver_;
    delete broadphase_;
    delete dispatcher_;
    delete collisionCfg_;
}

bool PhysicsWorld::isObstacle(const Object3D& obj) {
    return startsWith(obj.name, "OBST_");
}

void PhysicsWorld::ensureStaticBody(Mesh& mesh) {
    const Mesh* meshKey = &mesh;
    if (statics_.find(meshKey) != statics_.end()) return;

    // Calculate bounding box
    Box3 boundingBox;
    boundingBox.setFromObject(mesh);
    Vector3 size;
    boundingBox.getSize(size);
    Vector3 center;
    boundingBox.getCenter(center);

    btCollisionShape* collisionShape = nullptr;
    btTransform transform;
    transform.setIdentity();

    // Special handling for trees - use cylinder collision for trunk only
    if (mesh.name == "OBST_TREE") {
        // Fixed thin trunk regardless of canopy width
        const float trunkRadius = 0.22f;          // ~22 cm trunk radius
        const float trunkHeight = std::max(0.8f, size.y * 0.55f);

        // Cylinder: radius and half-height
        collisionShape = new btCylinderShape(
            btVector3(trunkRadius, trunkHeight * 0.5f, trunkRadius)
        );

        // Position at base of tree (ground level), centered in XZ
        const float baseY = boundingBox.min().y + trunkHeight * 0.5f;
        transform.setOrigin(btVector3(center.x, baseY, center.z));
    } else {
        // Default box collision for buildings and other obstacles
        constexpr float minHalfExtent = 0.05f;
        const float halfWidth = std::max(minHalfExtent, size.x * 0.5f);
        const float halfHeight = std::max(minHalfExtent, size.y * 0.5f);
        const float halfDepth = std::max(minHalfExtent, size.z * 0.5f);

        collisionShape = new btBoxShape(btVector3(halfWidth, halfHeight, halfDepth));
        transform.setOrigin(btVector3(center.x, center.y, center.z));
    }

    // Create static rigid body (mass = 0)
    auto* motionState = new btDefaultMotionState(transform);
    btRigidBody::btRigidBodyConstructionInfo rigidBodyInfo(0.0f, motionState, collisionShape);
    auto* rigidBody = new btRigidBody(rigidBodyInfo);

    // Set material properties
    rigidBody->setFriction(0.9f);
    rigidBody->setRestitution(0.0f);

    world_->addRigidBody(rigidBody);

    statics_.emplace(meshKey, StaticEntry{meshKey, collisionShape, rigidBody});
}

void PhysicsWorld::pruneMissingStatics(const std::unordered_set<const Mesh*>& current) {
    for (auto it = statics_.begin(); it != statics_.end(); ) {
        if (!current.count(it->first)) {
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
    std::unordered_set<const Mesh*> current;
    scene_->traverseType<Mesh>([&](Mesh& mesh){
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
    delete carShape_;
    carShape_ = nullptr;
}

void PhysicsWorld::createCarBodyFromMesh() {
    if (!carMesh_) return;

    Box3 box;
    box.setFromObject(*carMesh_);
    Vector3 size, center;
    box.getSize(size);
    box.getCenter(center);

    // Create collision box
    btVector3 halfExt(
        std::max(0.5f, size.x * 0.5f),
        std::max(0.3f, size.y * 0.5f),
        std::max(1.0f, size.z * 0.5f)
    );
    carHalfHeight_ = halfExt.y();
    carShape_ = new btBoxShape(halfExt);

    // Spawn on ground
    btTransform tr;
    tr.setIdentity();
    tr.setOrigin(btVector3(0, carHalfHeight_, 0));

    // Create rigid body
    btVector3 inertia(0, 0, 0);
    carShape_->calculateLocalInertia(carMass_, inertia);

    auto* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo info(carMass_, motion, carShape_, inertia);
    carBody_ = new btRigidBody(info);

    // Arcade-style constraints: allow XYZ movement, only yaw rotation
    carBody_->setLinearFactor(btVector3(1, 1, 1));
    carBody_->setAngularFactor(btVector3(0, 1, 0));
    carBody_->setFriction(1.0f);
    carBody_->setRollingFriction(0.2f);
    carBody_->setRestitution(0.0f);
    carBody_->setActivationState(DISABLE_DEACTIVATION);

    world_->addRigidBody(carBody_);
    setupWheelRaysFromBounds();
}

void PhysicsWorld::setCarMesh(const std::shared_ptr<Group>& carMesh) {
    carMesh_ = carMesh;
    destroyCar();
    createCarBodyFromMesh();
}

void PhysicsWorld::resetCar() {
    if (!carBody_) return;

    btTransform tr;
    tr.setIdentity();
    tr.setOrigin(btVector3(0, heightAt(0, 0) + carHalfHeight_, 0));

    carBody_->setWorldTransform(tr);
    carBody_->getMotionState()->setWorldTransform(tr);
    carBody_->setLinearVelocity(btVector3(0, 0, 0));
    carBody_->setAngularVelocity(btVector3(0, 0, 0));
}

void PhysicsWorld::applyInput(const CarInput& input, const float dt) {
    if (!carBody_) return;

    // Get car orientation and velocity
    btTransform transform;
    carBody_->getMotionState()->getWorldTransform(transform);
    btVector3 forward = transform.getBasis().getColumn(2);
    forward.setY(0);
    forward.normalize();

    btVector3 velocity = carBody_->getLinearVelocity();
    float currentSpeed = velocity.dot(forward);

    // Get powerup modifiers
    float speedMult = 1.0f;
    float nitroBoost = 0.0f;
    if (powerupManager_) {
        speedMult = powerupManager_->getSpeedMultiplier();
        nitroBoost = powerupManager_->getNitroForce();
    }

    // Calculate speed change
    float speedChange = nitroBoost * dt;
    if (input.forward) {
        speedChange += carAccel_ * speedMult * dt;
    } else if (input.backward) {
        speedChange -= carBrake_ * dt;
    } else {
        speedChange -= std::copysign(
            std::min(10.f * dt, std::abs(currentSpeed)),
            currentSpeed
        );
    }

    float targetSpeed = std::clamp(
        currentSpeed + speedChange,
        -carMaxSpeed_ * 0.5f * speedMult,
        carMaxSpeed_ * speedMult
    );
    carBody_->setLinearVelocity(btVector3(
        forward.x() * targetSpeed,
        velocity.y(),
        forward.z() * targetSpeed
    ));

    // Apply steering
    float yawRate = 0.f;
    if (input.left) yawRate += carTurnRate_;
    if (input.right) yawRate -= carTurnRate_;

    // Scale by speed
    float speedFactor = std::min(1.f, std::abs(targetSpeed) / carMaxSpeed_);
    yawRate *= speedFactor;

    // Drift increases turn rate
    if (input.drift) {
        yawRate *= 1.5f;
        carBody_->setFriction(0.4f);
    } else {
        carBody_->setFriction(1.0f);
    }

    carBody_->setAngularVelocity(btVector3(0, yawRate, 0));


    lastInput_ = input;
    lastLongSpeed_ = targetSpeed;
}

void PhysicsWorld::applyJumpForce(float force) {
    if (!carBody_) return;
    // Upward impulse; linear factor already allows Y
    btVector3 currentVel = carBody_->getLinearVelocity();
    currentVel.setY(force);
    carBody_->setLinearVelocity(currentVel);
}

float PhysicsWorld::heightAt(const float x, const float z) const {
    // Calculate road centerline position at this Z coordinate
    const float roadCenterX = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);

    // Calculate lateral distance from road center
    const float lateralDistance = x - roadCenterX;
    const float absLateralDistance = std::abs(lateralDistance);

    // Calculate terrain feature dimensions
    const float halfRoadWidth = cfg_.roadWidth * 0.5f;
    const float curbHeight = std::max(0.0f, cfg_.curbHeight);

    // On the road surface (ground level)
    if (absLateralDistance <= halfRoadWidth) {
        return 0.0f;
    }

    // Smooth transition band at road edge to avoid abrupt height changes
    constexpr float transitionBand = 0.05f;
    const float transitionEdge = halfRoadWidth + transitionBand;

    if (absLateralDistance <= transitionEdge) {
        // Interpolate height smoothly from road to curb
        const float t = std::clamp(
            (absLateralDistance - halfRoadWidth) / transitionBand,
            0.0f, 1.0f
        );
        return curbHeight * t;
    }

    // On curb or sidewalk (elevated)
    return curbHeight;
}

void PhysicsWorld::step(float dt) {
    if (!world_) return;

    world_->stepSimulation(dt, 2, 1.0f / 120.0f);

    if (!carBody_) return;

    // Handle collisions
    if (knockCooldown_ > 0.f) {
        knockCooldown_ -= dt;
    } else if (!powerupManager_ || !powerupManager_->isShieldActive()) {
        handleCollisions();
    }

    // Keep car on ground
    adjustCarHeight(dt);

    // Sync visual
    syncCarVisuals(dt);
}

void PhysicsWorld::handleCollisions() {
    btVector3 collisionNormal(0, 0, 0);
    int contactCount = 0;

    btDispatcher* disp = world_->getDispatcher();
    for (int i = 0; i < disp->getNumManifolds(); ++i) {
        btPersistentManifold* manifold = disp->getManifoldByIndexInternal(i);
        if (manifold->getBody0() != carBody_ && manifold->getBody1() != carBody_) continue;

        for (int j = 0; j < manifold->getNumContacts(); ++j) {
            const btManifoldPoint& pt = manifold->getContactPoint(j);
            if (pt.getDistance() < -0.05f) {
                btVector3 normal = pt.m_normalWorldOnB;
                if (manifold->getBody1() == carBody_) normal = -normal;
                normal.setY(0);
                if (normal.length2() > 0.01f) {
                    collisionNormal += normal.normalized();
                    contactCount++;
                }
            }
        }
    }

    if (contactCount > 0) {
        collisionNormal.normalize();
        btVector3 vel = carBody_->getLinearVelocity();
        float impactSpeed = vel.dot(collisionNormal);

        if (impactSpeed > 0.1f) {
            // Trigger crash callback (for sound effects)
            if (onCollision_) {
                onCollision_();
            }

            // Bounce back
            vel -= collisionNormal * impactSpeed;
            carBody_->setLinearVelocity(btVector3(vel.x(), 0, vel.z()));

            // Push away
            btTransform tr;
            carBody_->getMotionState()->getWorldTransform(tr);
            tr.setOrigin(tr.getOrigin() + collisionNormal * 0.1f);
            carBody_->setWorldTransform(tr);
            carBody_->getMotionState()->setWorldTransform(tr);

            knockCooldown_ = 0.15f;
        }
    }
}

void PhysicsWorld::adjustCarHeight(float dt) {
    if (!carBody_) return;

    btTransform tr;
    carBody_->getMotionState()->getWorldTransform(tr);
    btVector3 pos = tr.getOrigin();

    // Fix 3: snap directly to terrain height each frame
    float targetY = heightAt(pos.x(), pos.z()) + carHalfHeight_;
    pos.setY(targetY);
    tr.setOrigin(pos);
    carBody_->setWorldTransform(tr);
    carBody_->getMotionState()->setWorldTransform(tr);
}


void PhysicsWorld::syncCarVisuals(float dt) {
    if (!carMesh_) return;

    btTransform tr;
    carBody_->getMotionState()->getWorldTransform(tr);
    const btVector3& pos = tr.getOrigin();


    carMesh_->position.set(pos.x(), pos.y(), pos.z());
    carMesh_->rotation.y = yawFromBasis(tr.getBasis());

    updateSuspensionTilt(dt);
}

void PhysicsWorld::setupWheelRaysFromBounds() {
    if (!carMesh_) return;

    // Compute local corners from mesh bounds
    Box3 box; box.setFromObject(*carMesh_);
    Vector3 size; box.getSize(size);
    Vector3 center; box.getCenter(center);

    const float halfX = size.x * 0.5f;
    const float halfZ = size.z * 0.5f;

    const float rest = 0.45f; // suspension rest length (increased for more travel)
    const float radius = 0.35f;
    const float localY = -size.y * 0.5f + radius + 0.06f;

    // FL, FR, RL, RR
    wheels_[0].localPos = Vector3(-halfX * 0.7f, localY,  halfZ * 0.7f);
    wheels_[1].localPos = Vector3( halfX * 0.7f, localY,  halfZ * 0.7f);
    wheels_[2].localPos = Vector3(-halfX * 0.7f, localY, -halfZ * 0.7f);
    wheels_[3].localPos = Vector3( halfX * 0.7f, localY, -halfZ * 0.7f);

    for (auto& w : wheels_) {
        w.radius = radius;
        w.restLength = rest;
        w.compression = 0.0f;
    }

    wheelsInit_ = true;
}

void PhysicsWorld::updateSuspensionTilt(float dt) {
    if (!wheelsInit_ || !carMesh_ || !carBody_) return;

    btTransform tr;
    carBody_->getMotionState()->getWorldTransform(tr);

    // Raycast 4 wheel positions to ground
    float hitY[4] = {0, 0, 0, 0};
    for (int i = 0; i < 4; ++i) {
        btVector3 wheelWorld = tr * btVector3(
            wheels_[i].localPos.x,
            wheels_[i].localPos.y,
            wheels_[i].localPos.z
        );
        btVector3 from = wheelWorld + btVector3(0, 0.5f, 0);
        btVector3 to = wheelWorld - btVector3(0, 1.5f, 0);

        btCollisionWorld::ClosestRayResultCallback cb(from, to);
        world_->rayTest(from, to, cb);

        hitY[i] = cb.hasHit()
            ? from.lerp(to, cb.m_closestHitFraction).y()
            : 0.0f;
    }

    // Calculate pitch and roll from wheel heights
    float frontY = (hitY[0] + hitY[1]) * 0.5f;
    float rearY = (hitY[2] + hitY[3]) * 0.5f;
    float leftY = (hitY[0] + hitY[2]) * 0.5f;
    float rightY = (hitY[1] + hitY[3]) * 0.5f;

    float wheelbase = std::abs(
        wheels_[0].localPos.z - wheels_[2].localPos.z
    );
    float track = std::abs(
        wheels_[1].localPos.x - wheels_[0].localPos.x
    );

    float pitch = std::atan2(frontY - rearY, wheelbase) * 1.2f;
    float roll = std::atan2(leftY - rightY, track) * 1.2f;

    // Add input-based tilt
    float speedRatio = lastLongSpeed_ / carMaxSpeed_;
    pitch += -speedRatio * 0.05f;

    if (lastInput_.left) roll += 0.05f;
    if (lastInput_.right) roll -= 0.05f;

    // Smooth filter
    static float smoothPitch = 0.0f, smoothRoll = 0.0f;
    float blend = std::clamp(10.0f * dt, 0.0f, 1.0f);
    smoothPitch += (pitch - smoothPitch) * blend;
    smoothRoll += (roll - smoothRoll) * blend;

    carMesh_->rotation.x = smoothPitch;
    carMesh_->rotation.z = smoothRoll;
}

bool PhysicsWorld::getCarTransform(btTransform& out) const {
    if (!carBody_ || !carBody_->getMotionState()) return false;
    carBody_->getMotionState()->getWorldTransform(out);
    return true;
}

bool PhysicsWorld::raycast(const btVector3& from, const btVector3& to, btVector3& hitPoint, float& fraction) const {
    if (!world_) return false;
    btCollisionWorld::ClosestRayResultCallback cb(from, to);
    world_->rayTest(from, to, cb);
    if (cb.hasHit()) {
        btVector3 p = from.lerp(to, cb.m_closestHitFraction);
        hitPoint = p;
        fraction = cb.m_closestHitFraction;
        return true;
    }
    return false;
}

void PhysicsWorld::addSensorBody(btRigidBody* body) {
    if (!world_ || !body) return;
    world_->addRigidBody(body);
    sensorBodies_.push_back(body);
}

void PhysicsWorld::removeSensorBody(btRigidBody* body) {
    if (!world_ || !body) return;
    world_->removeRigidBody(body);
    auto it = std::find(sensorBodies_.begin(), sensorBodies_.end(), body);
    if (it != sensorBodies_.end()) sensorBodies_.erase(it);
    delete body->getMotionState();
    delete body->getCollisionShape();
    delete body;
}

int PhysicsWorld::raycastDownTag(const btVector3& origin, float maxDist) const {
    if (!world_) return -1;
    btVector3 from = origin + btVector3(0, 0.5f, 0);
    btVector3 to = origin - btVector3(0, maxDist, 0);
    btCollisionWorld::ClosestRayResultCallback cb(from, to);
    world_->rayTest(from, to, cb);
    if (cb.hasHit()) {
        const btCollisionObject* obj = cb.m_collisionObject;
        return obj ? obj->getUserIndex() : -1;
    }
    return -1;
}
