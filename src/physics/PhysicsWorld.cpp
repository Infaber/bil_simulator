#include "physics/PhysicsWorld.hpp"
#include "game/PowerupManager.hpp"
#include "utils/MathUtils.hpp"
#include "utils/BulletUtils.hpp"

#include <btBulletDynamicsCommon.h>
#include <threepp/math/Box3.hpp>
#include <threepp/math/Euler.hpp>
#include <iostream>
#include <cmath>
#include <algorithm>

using namespace threepp;


PhysicsWorld::PhysicsWorld(std::shared_ptr<threepp::Scene> scene, const EnvironmentConfig& cfg)
    : scene_(std::move(scene)), cfg_(cfg) {

    // Initialize Bullet Physics components
    collisionCfg_ = new btDefaultCollisionConfiguration();
    dispatcher_ = new btCollisionDispatcher(collisionCfg_);
    broadphase_ = new btDbvtBroadphase();
    solver_ = new btSequentialImpulseConstraintSolver();

    // Create dynamics world
    world_ = new btDiscreteDynamicsWorld(dispatcher_, broadphase_, solver_, collisionCfg_);

    // Set realistic gravity
    constexpr float earthGravity = -9.81f;
    world_->setGravity(btVector3(0, earthGravity, 0));

    // Create an infinite static ground plane at y=0 for raycasting support
    // Normal (0,1,0), plane constant 0 => y = 0 plane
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

bool PhysicsWorld::isObstacle(const threepp::Object3D& obj) {
    return utils::startsWith(obj.name, "OBST_");
}

void PhysicsWorld::ensureStaticBody(threepp::Mesh& mesh) {
    const threepp::Mesh* meshKey = &mesh;
    if (statics_.find(meshKey) != statics_.end()) return;

    // Calculate bounding box
    threepp::Box3 boundingBox;
    boundingBox.setFromObject(mesh);

    threepp::Vector3 size;
    boundingBox.getSize(size);
    threepp::Vector3 center;
    boundingBox.getCenter(center);

    btCollisionShape* collisionShape = nullptr;
    btTransform transform;
    transform.setIdentity();

    // Special handling for trees - use cylinder collision for trunk only
    if (mesh.name == "OBST_TREE") {
        // Create a thin cylinder collision at the base (trunk only)
        // Typical trunk is about 5-10% of tree width and 50-60% of height
        const float trunkRadius = std::max(0.15f, size.x * 0.08f); // Thin trunk
        const float trunkHeight = std::max(0.5f, size.y * 0.5f);   // Bottom half of tree

        // Cylinder in Bullet: radius and half-height
        collisionShape = new btCylinderShape(btVector3(trunkRadius, trunkHeight * 0.5f, trunkRadius));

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

void PhysicsWorld::pruneMissingStatics(const std::unordered_set<const threepp::Mesh*>& current) {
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

    // Calculate car dimensions from visual mesh
    threepp::Box3 boundingBox;
    boundingBox.setFromObject(*carMesh_);

    threepp::Vector3 meshSize;
    boundingBox.getSize(meshSize);
    threepp::Vector3 meshCenter;
    boundingBox.getCenter(meshCenter);

    // Create collision shape
    const btVector3 halfExtents(
        std::max(0.5f, meshSize.x * 0.5f),
        std::max(0.3f, meshSize.y * 0.5f),
        std::max(1.0f, meshSize.z * 0.5f)
    );

    carHalfHeight_ = static_cast<float>(halfExtents.getY());
    carShape_ = new btBoxShape(halfExtents);

    // Initial transform
    btTransform initialTransform;
    initialTransform.setIdentity();
    initialTransform.setOrigin(btVector3(meshCenter.x, meshCenter.y, meshCenter.z));

    // Calculate inertia
    btVector3 localInertia(0, 0, 0);
    carShape_->calculateLocalInertia(carMass_, localInertia);

    // Create rigid body
    auto* motionState = new btDefaultMotionState(initialTransform);
    btRigidBody::btRigidBodyConstructionInfo rigidBodyInfo(carMass_, motionState, carShape_, localInertia);
    carBody_ = new btRigidBody(rigidBodyInfo);

    // Constrain to 2D driving
    carBody_->setLinearFactor(btVector3(1, 0, 1));
    carBody_->setAngularFactor(btVector3(0, 1, 0));

    carBody_->setFriction(1.0f);
    carBody_->setRollingFriction(0.2f);
    carBody_->setRestitution(0.0f);
    carBody_->setActivationState(DISABLE_DEACTIVATION);

    world_->addRigidBody(carBody_);

    // Initialize visual suspension rays based on current bounds
    setupWheelRaysFromBounds();
}

void PhysicsWorld::setCarMesh(const std::shared_ptr<threepp::Group>& carMesh) {
    carMesh_ = carMesh;
    destroyCar();
    createCarBodyFromMesh();
}

void PhysicsWorld::resetCar() {
    if (!carBody_) return;
    btTransform tr;
    tr.setIdentity();
    const float baseY = heightAt(0.0f, 0.0f) + carHalfHeight_;
    tr.setOrigin(btVector3(0, baseY, 0));
    carBody_->setWorldTransform(tr);
    carBody_->getMotionState()->setWorldTransform(tr);
    carBody_->setLinearVelocity(btVector3(0, 0, 0));
    carBody_->setAngularVelocity(btVector3(0, 0, 0));
}

void PhysicsWorld::applyInput(const CarInput& input, const float dt) {
    if (!carBody_) return;
    carBody_->activate(true);

    // Smooth drift blend (0..1) for nicer transitions
    const float targetDrift = input.drift ? 1.0f : 0.0f;
    const float blendRate = 8.0f; // higher = faster response (was 6)
    driftBlend_ += (targetDrift - driftBlend_) * std::clamp(blendRate * dt, 0.0f, 1.0f);

    btTransform carTransform;
    carBody_->getMotionState()->getWorldTransform(carTransform);
    const btMatrix3x3& rotation = carTransform.getBasis();

    btVector3 forward = rotation.getColumn(2);
    forward.setY(0);
    forward.normalize();

    btVector3 velocity = carBody_->getLinearVelocity();
    const float currentSpeed = static_cast<float>(velocity.x() * forward.x() + velocity.z() * forward.z());

    // Compute lateral speed component for slip metrics
    btVector3 right = rotation.getColumn(0);
    right.setY(0);
    right.normalize();
    const float lateralSpeed = static_cast<float>(velocity.x() * right.x() + velocity.z() * right.z());

    // Get powerup modifiers
    float speedMultiplier = 1.0f;
    float nitroBoost = 0.0f;
    if (powerupManager_) {
        speedMultiplier = powerupManager_->getSpeedMultiplier();
        nitroBoost = powerupManager_->getNitroForce();
    }

    // Calculate target speed
    float targetSpeed = currentSpeed + nitroBoost * dt;

    if (input.forward) {
        // Slightly reduce forward traction with drift
        const float accelScale = 1.0f - 0.25f * driftBlend_;
        targetSpeed += carAccel_ * accelScale * speedMultiplier * dt;
    } else if (input.backward) {
        // Reduce braking aggressiveness during drift for smoothness
        const float brakeScale = 1.0f - 0.7f * driftBlend_; // stronger reduction
        targetSpeed -= carBrake_ * brakeScale * dt;
    } else {
        // Apply friction when coasting
        const float baseFriction = 10.f;
        const float driftFriction = 3.f; // less drag when drifting (was 4)
        const float friction = baseFriction * (1.0f - driftBlend_) + driftFriction * driftBlend_;
        targetSpeed -= std::copysign(std::min(friction * dt, std::abs(targetSpeed)), targetSpeed);
    }

    // Clamp speed (reverse is 50% of forward max)
    const float maxSpeed = carMaxSpeed_ * speedMultiplier;
    targetSpeed = std::clamp(targetSpeed, -maxSpeed * 0.5f, maxSpeed);

    // Keep some sideways motion; more when drifting
    const float lateralKeep = 0.2f + 0.7f * driftBlend_;
    btVector3 newVelocity = forward * targetSpeed + right * (lateralSpeed * lateralKeep);
    carBody_->setLinearVelocity(btVector3(newVelocity.x(), velocity.y(), newVelocity.z()));

    // Apply steering (speed-dependent) with drift gain
    float yawRate = 0.f;
    if (input.left) yawRate += carTurnRate_;
    if (input.right) yawRate -= carTurnRate_;
    float steerScale = std::min(1.f, std::abs(targetSpeed) / carMaxSpeed_);
    steerScale *= (1.0f + 0.6f * driftBlend_); // more yaw when drifting
    yawRate *= steerScale;

    // Simple spin-out model: at high speed with high lateral slip while drifting, add extra yaw
    const float slip = std::abs(lateralSpeed);
    const bool highSpeed = std::abs(targetSpeed) > (0.50f * carMaxSpeed_); // lower threshold
    if (driftBlend_ > 0.5f && highSpeed && slip > 1.2f) { // lower slip threshold
        const float spinGain = std::clamp((slip - 1.2f) / 6.0f, 0.0f, 1.0f); // stronger, kicks in earlier
        const float spinDir = (lateralSpeed > 0.f ? -1.f : 1.f); // slip to the right -> spin left
        yawRate += spinDir * (carTurnRate_ * 1.1f) * spinGain; // stronger effect (was 0.75)
    }

    carBody_->setAngularVelocity(btVector3(0, yawRate, 0));

    // Adjust friction live for drift feel (smoothed)
    const float fric = 1.0f * (1.0f - driftBlend_) + 0.35f * driftBlend_;
    const float rollFric = 0.2f * (1.0f - driftBlend_) + 0.05f * driftBlend_;
    carBody_->setFriction(fric);
    carBody_->setRollingFriction(rollFric);

    lastInput_ = input;
    lastLongSpeed_ = targetSpeed;
}

void PhysicsWorld::applyJumpForce(float force) {
    if (!carBody_) return;

    // Temporarily allow Y movement for jump
    carBody_->setLinearFactor(btVector3(1, 1, 1));

    // Apply upward impulse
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

    // Update knockback cooldown timer
    if (knockCooldown_ > 0.f) {
        knockCooldown_ = std::max(0.f, knockCooldown_ - dt);
    }

    // Step Bullet simulation
    world_->stepSimulation(dt, 2, 1.0f / 120.0f);

    // Handle car collisions with obstacles
    if (carBody_ && knockCooldown_ <= 0.f) {
        bool shieldActive = powerupManager_ && powerupManager_->isShieldActive();

        if (!shieldActive) {
            btVector3 collisionNormal(0, 0, 0);
            bool hasCollision = false;

            // Check all collision manifolds
            btDispatcher* disp = world_->getDispatcher();
            for (int i = 0; i < disp->getNumManifolds(); ++i) {
                btPersistentManifold* manifold = disp->getManifoldByIndexInternal(i);
                const btCollisionObject* a = manifold->getBody0();
                const btCollisionObject* b = manifold->getBody1();

                if (a != carBody_ && b != carBody_) continue;

                for (int j = 0; j < manifold->getNumContacts(); ++j) {
                    const btManifoldPoint& pt = manifold->getContactPoint(j);

                    if (pt.getDistance() < -0.05f) {
                        btVector3 normal = pt.m_normalWorldOnB;
                        if (b == carBody_) normal = -normal;
                        normal.setY(0);

                        if (normal.length2() > 0.1f) {
                            collisionNormal += normal.normalized();
                            hasCollision = true;
                        }
                    }
                }
            }

            if (hasCollision) {
                btVector3 vel = carBody_->getLinearVelocity();
                const float speed = btVector3(vel.x(), 0, vel.z()).length();

                if (speed > 2.0f && collisionNormal.length2() > 0.01f) {
                    collisionNormal.normalize();
                    vel.setY(0);
                    const float impactSpeed = vel.dot(collisionNormal);

                    if (impactSpeed > 0.1f) {
                        // Bounce back from obstacle
                        btVector3 newVel = vel - collisionNormal * impactSpeed;
                        carBody_->setLinearVelocity(btVector3(newVel.x(), 0, newVel.z()));

                        // Nudge away from obstacle
                        btTransform tr;
                        carBody_->getMotionState()->getWorldTransform(tr);
                        tr.setOrigin(tr.getOrigin() + collisionNormal * 0.05f);
                        carBody_->setWorldTransform(tr);
                        carBody_->getMotionState()->setWorldTransform(tr);

                        knockCooldown_ = 0.15f;
                    }
                }
            }
        }

        // Terrain following
        btTransform tr;
        carBody_->getMotionState()->getWorldTransform(tr);
        btVector3 pos = tr.getOrigin();

        const float targetY = heightAt(static_cast<float>(pos.x()), static_cast<float>(pos.z())) + carHalfHeight_;
        const float heightDiff = targetY - pos.y();

        btVector3 vel = carBody_->getLinearVelocity();
        const bool isInAir = pos.y() > targetY + 0.5f;

        // Land from jump
        if (!isInAir && vel.y() < -0.5f) {
            carBody_->setLinearFactor(btVector3(1, 0, 1));
            vel.setY(0);
            carBody_->setLinearVelocity(vel);
        }

        // Smoothly adjust height when on ground
        if (!isInAir && std::abs(heightDiff) > 0.01f) {
            pos.setY(pos.y() + std::clamp(heightDiff, -2.0f * dt, 2.0f * dt));
            tr.setOrigin(pos);
            carBody_->setWorldTransform(tr);
            carBody_->getMotionState()->setWorldTransform(tr);
        }
    }

    // Sync visual mesh with physics
    if (carBody_ && carMesh_) {
        btTransform tr;
        carBody_->getMotionState()->getWorldTransform(tr);
        const btVector3& pos = tr.getOrigin();

        carMesh_->position.set(pos.x(), pos.y(), pos.z());
        carMesh_->rotation.y = utils::yawFromBasis(tr.getBasis());

        // Update visual suspension pitch/roll from raycasts
        updateSuspensionTilt(dt);
    }
}

void PhysicsWorld::setupWheelRaysFromBounds() {
    if (!carMesh_) return;

    // Compute local corners from mesh bounds
    threepp::Box3 box; box.setFromObject(*carMesh_);
    threepp::Vector3 size; box.getSize(size);
    threepp::Vector3 center; box.getCenter(center);

    const float halfX = size.x * 0.5f;
    const float halfZ = size.z * 0.5f;

    const float rest = 0.45f; // suspension rest length (increased for more travel)
    const float radius = 0.35f;
    const float localY = -size.y * 0.5f + radius + 0.06f; // slightly above the wheel bottom

    // FL, FR, RL, RR (assuming +Z is forward, +X is right)
    wheels_[0].localPos = threepp::Vector3(-halfX * 0.7f, localY,  halfZ * 0.7f);
    wheels_[1].localPos = threepp::Vector3( halfX * 0.7f, localY,  halfZ * 0.7f);
    wheels_[2].localPos = threepp::Vector3(-halfX * 0.7f, localY, -halfZ * 0.7f);
    wheels_[3].localPos = threepp::Vector3( halfX * 0.7f, localY, -halfZ * 0.7f);

    for (auto& w : wheels_) {
        w.radius = radius;
        w.restLength = rest;
        w.compression = 0.0f;
    }

    wheelsInit_ = true;
}

void PhysicsWorld::updateSuspensionTilt(float dt) {
    if (!wheelsInit_ || !carMesh_ || !carBody_) return;

    // Transform helper
    btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);

    auto toBt = [](const threepp::Vector3& v){ return btVector3(v.x, v.y, v.z); };

    float hitY[4];
    bool  hitOk[4];

    for (int i = 0; i < 4; ++i) {
        const auto& wr = wheels_[i];
        // Local -> world point for the wheel mount
        btVector3 wp = tr * toBt(wr.localPos);

        // Raycast from above to below
        const btVector3 from = wp + btVector3(0, wr.restLength, 0);
        const btVector3 to   = wp + btVector3(0, -wr.restLength * 3.0f, 0);

        btCollisionWorld::ClosestRayResultCallback cb(from, to);
        world_->rayTest(from, to, cb);

        if (cb.hasHit()) {
            btVector3 hitPoint = from.lerp(to, cb.m_closestHitFraction);
            hitY[i] = hitPoint.y();
            hitOk[i] = true;
            // Compression estimate
            const float dist = static_cast<float>((from - hitPoint).length());
            wheels_[i].compression = std::clamp(wr.restLength - (dist - wr.radius), -wr.restLength, wr.restLength);
        } else {
            // Fallback to plane y=0
            hitY[i] = 0.0f;
            hitOk[i] = false;
            wheels_[i].compression = 0.0f;
        }
    }

    // Compute average front/rear and left/right heights
    const float frontY = 0.5f * (hitY[0] + hitY[1]);
    const float rearY  = 0.5f * (hitY[2] + hitY[3]);
    const float leftY  = 0.5f * (hitY[0] + hitY[2]);
    const float rightY = 0.5f * (hitY[1] + hitY[3]);

    // Estimate wheelbase/track from local positions
    const float wheelbase = std::max(0.5f, std::abs(wheels_[0].localPos.z - wheels_[2].localPos.z));
    const float track     = std::max(0.5f, std::abs(wheels_[1].localPos.x - wheels_[0].localPos.x));

    // Pitch: positive pitches nose up (rotate around X-)
    float pitch = std::atan2(frontY - rearY, wheelbase);
    // Roll: positive rolls right side down (rotate around Z+)
    float roll  = std::atan2(leftY - rightY, track);

    // Amplify suspension effect slightly
    pitch *= 1.20f;
    roll  *= 1.20f;

    // Add simple braking/acceleration pitch bias (stronger)
    const float accelBias = std::clamp(lastLongSpeed_, -carMaxSpeed_, carMaxSpeed_) / carMaxSpeed_;
    const float brakeTilt = (lastInput_.backward ? 1.f : 0.f) - (lastInput_.forward ? 1.f : 0.f);
    pitch += 0.045f * (-accelBias) + 0.03f * brakeTilt;

    // Add dynamic roll bias when turning: combine steering input and yaw rate
    const btVector3 angVel = carBody_->getAngularVelocity();
    const float yawRate = static_cast<float>(angVel.y());

    const float steerInput = (lastInput_.left ? 1.f : 0.f) + (lastInput_.right ? -1.f : 0.f);
    // Normalize yaw to [-1,1] around a reasonable max rate
    const float yawNorm = std::clamp(yawRate / 2.5f, -1.f, 1.f);

    roll += 0.06f * steerInput + 0.04f * yawNorm;

    // Smooth filter (slightly more responsive)
    static float spPitch = 0.0f, spRoll = 0.0f;
    const float blend = std::clamp(12.0f * dt, 0.0f, 1.0f);
    spPitch = spPitch + (pitch - spPitch) * blend;
    spRoll  = spRoll  + (roll  - spRoll)  * blend;

    // Apply to visual mesh (preserve yaw from physics)
    carMesh_->rotation.x = spPitch;
    carMesh_->rotation.z = spRoll;
}
