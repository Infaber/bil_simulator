/**
 * Physics simulation using Bullet Physics engine.
 *
 * Manages:
 * Rigid body dynamics (car, obstacles, ground)
 * Collision detection and response
 * Performance optimization
 * Car physics (friction, drag, steering, terrain-following)
 * Damage calculation from collision
 *
 * Architecture:
 * Bullet's btDiscreteDynamicsWorld runs the simulation
 * Static meshes (trees, buildings) get box/cylinder colliders
 * Car is a single box rigidbody with simple physics
 * Terrain height-following keeps car on procedural road surface
 */

#include "physics/PhysicsWorld.hpp"
#include "game/PowerupManager.hpp"
#include <btBulletDynamicsCommon.h>
#include <threepp/math/Box3.hpp>
#include <cmath>
#include <algorithm>

namespace {
// Helper: check if object name starts with given prefix
inline bool startsWith(const std::string& s, const char* p) { return s.rfind(p,0)==0; }

// Extract yaw rotation from Bullet's rotation matrix
inline float yawFromBasis(const btMatrix3x3& basis) {
    const btVector3 fwd = basis.getColumn(2);  // Forward vector is column 2
    return std::atan2(static_cast<float>(fwd.x()), static_cast<float>(fwd.z()));
}
}

using namespace threepp;

/**
 * Initialize the Bullet Physics world with gravity and collision detection.
 * Creates an infinite ground plane for the base terrain.
 */
PhysicsWorld::PhysicsWorld(std::shared_ptr<Scene> scene, const EnvironmentConfig& cfg)
    : scene_(std::move(scene)), cfg_(cfg) {

    // Bullet Physics setup - standard dynamics
    collisionCfg_ = new btDefaultCollisionConfiguration();
    dispatcher_ = new btCollisionDispatcher(collisionCfg_);
    broadphase_ = new btDbvtBroadphase();  // Dynamic AABB tree for broad-phase collision detection
    solver_ = new btSequentialImpulseConstraintSolver();  // Iterative constraint solver
    world_ = new btDiscreteDynamicsWorld(dispatcher_, broadphase_, solver_, collisionCfg_);
    world_->setGravity(btVector3(0, -9.81f, 0));  // Earth gravity in m/s²

    // Ground plane (infinite horizontal plane at y=0)
    groundShape_ = new btStaticPlaneShape(btVector3(0,1,0), 0.0f);  // Normal pointing up, d=0
    btTransform tr; tr.setIdentity();
    auto* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo info(0.0f, motion, groundShape_);  // Mass=0 for static
    groundBody_ = new btRigidBody(info);
    groundBody_->setFriction(1.0f); groundBody_->setRestitution(0.0f); groundBody_->setUserIndex(10);  // Tag for identification
    world_->addRigidBody(groundBody_);

    ensureEdgeBarriers();
}

PhysicsWorld::~PhysicsWorld() {
    destroyCar();

    // Remove and delete any sensor bodies we created (line sensors, triggers, etc.)
    for (auto* body : sensorBodies_) {
        if (!body) continue;
        if (world_) world_->removeRigidBody(body);
        // MotionState and Shape are owned alongside the body
        if (auto* ms = body->getMotionState()) delete ms;
        if (auto* sh = body->getCollisionShape()) delete sh;
        delete body;
    }
    sensorBodies_.clear();

    for (auto& [meshPtr, entry] : statics_) {
        if (entry.body) { world_->removeRigidBody(entry.body); delete entry.body->getMotionState(); delete entry.body; }
        delete entry.shape;
    }
    statics_.clear();
    if (groundBody_) { world_->removeRigidBody(groundBody_); delete groundBody_->getMotionState(); delete groundBody_; }
    delete groundShape_; delete world_; delete solver_; delete broadphase_; delete dispatcher_; delete collisionCfg_;
}

/**
 * Check if a 3D object should be treated as a physics obstacle.
 * Objects with names starting with "OBST_" get collision detection.
 */
bool PhysicsWorld::isObstacle(const Object3D& obj) { return startsWith(obj.name, "OBST_"); }

/**
 * Create a static collision body for a mesh if it doesn't already exist.
 * Buildings: oriented box (OBB) with slight shrink, aligned to mesh world transform.
 * Trees: small cylinder trunk positioned from world-space bbox min().y.
 */
void PhysicsWorld::ensureStaticBody(Mesh& mesh) {
    const Mesh* meshKey = &mesh;
    if (statics_.count(meshKey)) return;

    // World-space bounding box of this mesh (includes hierarchy)
    Box3 box; box.setFromObject(mesh);
    Vector3 size, center; box.getSize(size); box.getCenter(center);

    // Extract world transform (position/rotation/scale)
    mesh.updateMatrixWorld();
    Vector3 worldPos, worldScale; Quaternion worldRot;
    mesh.getWorldPosition(worldPos);
    mesh.getWorldQuaternion(worldRot);
    mesh.getWorldScale(worldScale);

    btCollisionShape* shape = nullptr;
    btTransform tr; tr.setIdentity();
    tr.setOrigin(btVector3(worldPos.x, worldPos.y, worldPos.z));
    tr.setRotation(btQuaternion(worldRot.x, worldRot.y, worldRot.z, worldRot.w));

    if (mesh.name == "OBST_TREE") {
        // Cylinder for trunk only
        const float trunkR = 0.20f;
        const float trunkH = std::max(0.8f, size.y * 0.5f);
        shape = new btCylinderShape(btVector3(trunkR, trunkH * 0.5f, trunkR));

        // Place at half-height above ground using bbox min.y
        const float trunkCenterY = box.min().y + trunkH * 0.5f;
        tr.setOrigin(btVector3(center.x, trunkCenterY, center.z));

    } else {
        // Oriented box collider for buildings and other obstacles (slightly shrunken)
        constexpr float minHalf = 0.05f;
        const float shrink = 0.90f;
        const float hx = std::max(minHalf, size.x * 0.5f * shrink);
        const float hy = std::max(minHalf, size.y * 0.5f * shrink);
        const float hz = std::max(minHalf, size.z * 0.5f * shrink);
        shape = new btBoxShape(btVector3(hx, hy, hz));
    }

    auto* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo info(0.0f, motion, shape);
    auto* body = new btRigidBody(info);
    body->setFriction(0.9f);
    body->setRestitution(0.0f);
    body->setUserIndex(11);

    world_->addRigidBody(body);
    statics_.emplace(meshKey, StaticEntry{meshKey, shape, body});
}

/**
 * Remove physics bodies for meshes that no longer exist in the scene.
 * This happens when terrain chunks are unloaded as player drives away.
 */
void PhysicsWorld::pruneMissingStatics(const std::unordered_set<const Mesh*>& current) {
    for (auto it = statics_.begin(); it != statics_.end(); ) {
        if (!current.count(it->first)) {
            // Mesh removed from scene - clean up physics body
            if (it->second.body) { world_->removeRigidBody(it->second.body); delete it->second.body->getMotionState(); delete it->second.body; }
            delete it->second.shape; it = statics_.erase(it);
        } else { ++it; }
    }
}

/**
 * Update spatial index by scanning scene for obstacles.
 * This is called periodically to add/remove collision bodies
 * as the terrain streaming system loads/unloads chunks around the player.
 */
void PhysicsWorld::updateIndex() {
    std::unordered_set<const Mesh*> current;
    scene_->traverseType<Mesh>([&](Mesh& mesh){ if (isObstacle(mesh)) { current.insert(&mesh); ensureStaticBody(mesh); } });
    pruneMissingStatics(current);
}

void PhysicsWorld::destroyCar() {
    if (carBody_) { world_->removeRigidBody(carBody_); delete carBody_->getMotionState(); delete carBody_; carBody_=nullptr; }
    delete carShape_; carShape_=nullptr;
}

/**
 * Create the car's physics rigid body from its 3D mesh bounding box.
 *
 * Car is a single box collider
 * Rotation locked to Y-axis only
 * Suspension simulated via raycasting
 */
void PhysicsWorld::createCarBodyFromMesh() {
    if (!carMesh_) return;
    Box3 box; box.setFromObject(*carMesh_); Vector3 size, center; box.getSize(size); box.getCenter(center);

    btVector3 halfExt(std::max(0.5f,size.x*0.5f), std::max(0.3f,size.y*0.5f), std::max(1.0f,size.z*0.5f));
    carHalfHeight_ = halfExt.y(); carShape_ = new btBoxShape(halfExt);

    // Initial spawn position at world origin (lowered: 20% of box height above ground)
    btTransform tr; tr.setIdentity();
    tr.setOrigin(btVector3(0, carHalfHeight_ * 0.2f, 0));
    btVector3 inertia(0,0,0); carShape_->calculateLocalInertia(carMass_, inertia);

    auto* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo info(carMass_, motion, carShape_, inertia);
    carBody_ = new btRigidBody(info);

    // Physics constraints for more game-like car driving
    carBody_->setLinearFactor(btVector3(1,1,1));   // Allow all linear movement (including jumps)
    carBody_->setAngularFactor(btVector3(0,1,0));  // Only allow rotation around Y-axis (yaw), no pitch/roll from physics
    carBody_->setFriction(1.0f);                   // High friction for grip
    carBody_->setRollingFriction(0.2f);            // Some rolling resistance
    carBody_->setRestitution(0.0f);                // No bouncing on collision (car just bounces if not constrained)
    carBody_->setActivationState(DISABLE_DEACTIVATION);  // Never let car "sleep"

    world_->addRigidBody(carBody_);
    setupWheelRaysFromBounds();  // suspension raycasts
}

void PhysicsWorld::setCarMesh(const std::shared_ptr<Group>& carMesh) {
    carMesh_ = carMesh;
    if (carMesh_) {
        // Cache original visual scale to preserve normal size when powerup inactive
        baseCarScale_ = carMesh_->scale;
    }
    destroyCar(); createCarBodyFromMesh();
}

void PhysicsWorld::resetCar() {
    if (!carBody_) return;
    // Spawn car lower on ground (20% of box height above terrain surface)
    float groundY = heightAt(0, 0);
    btTransform tr; tr.setIdentity();
    tr.setOrigin(btVector3(0, groundY + carHalfHeight_ * 0.2f, 0));
    carBody_->setWorldTransform(tr);
    carBody_->getMotionState()->setWorldTransform(tr);
    carBody_->setLinearVelocity(btVector3(0,0,0));
    carBody_->setAngularVelocity(btVector3(0,0,0));
}

/**
 * Apply player input to the car's physics body.
 * Acceleration tapers off as car approaches max speed (feels more natural than linear)
 * Steering effectiveness scales with speed (can't turn sharply when stopped)
 * Drift mode reduces friction for sliding turns
 * Powerups (nitro, speed boost) modify acceleration/max speed dynamically
 */
void PhysicsWorld::applyInput(const CarInput& input, float dt) {
    if (!carBody_) return;

    // Get car's current forward direction and speed along that axis
    btTransform transform;
    carBody_->getMotionState()->getWorldTransform(transform);
    btVector3 forward = transform.getBasis().getColumn(2);
    forward.setY(0);
    forward.normalize();
    btVector3 velocity = carBody_->getLinearVelocity();
    float currentSpeed = velocity.dot(forward);  // Positive = moving forward, negative = reverse

    // Active powerups for speed/acceleration
    float speedMult = 1.0f, nitroBoost = 0.0f;
    if (powerupManager_) {
        speedMult = powerupManager_->getSpeedMultiplier();
        nitroBoost = powerupManager_->getNitroForce();
    }

    const float vmax = carMaxSpeed_ * speedMult;
    float speedChange = nitroBoost * dt;  // Constant boost from nitro powerup

    if (input.forward) {
        float norm = std::clamp(std::abs(currentSpeed) / std::max(1e-3f, vmax), 0.0f, 1.0f);
        float accelAvail = std::max(0.0f, carAccel_ * (1.0f - norm));
        speedChange += accelAvail * dt;
    } else if (input.backward) {
        speedChange -= carBrake_ * dt;  // Braking/reverse
    } else {
        // Light rolling resistance bringing speed toward zero
        speedChange -= std::copysign(std::min(8.0f * dt, std::abs(currentSpeed)), currentSpeed);
    }

    // Apply speed change and clamp to max speed (allow small reverse speed)
    float targetSpeed = std::clamp(currentSpeed + speedChange, -0.5f * vmax, vmax);

    carBody_->setLinearVelocity(btVector3(forward.x()*targetSpeed, velocity.y(), forward.z()*targetSpeed));

    // Steering: yaw rate (rotation speed) scales with forward speed
    float yawRate = 0.f;
    if (input.left) yawRate += carTurnRate_;
    if (input.right) yawRate -= carTurnRate_;
    float speedFactor = std::min(1.f, std::abs(targetSpeed)/std::max(1e-3f, carMaxSpeed_));
    yawRate *= speedFactor;  // Can't turn when stopped, full turn rate at max speed


    carBody_->setFriction(1.0f);

    carBody_->setAngularVelocity(btVector3(0, yawRate, 0));
    lastInput_ = input; lastLongSpeed_ = targetSpeed;
}

void PhysicsWorld::applyJumpForce(float force) {
    if (!carBody_ || force <= 0.f) return;

    // Ensure Bullet simulates the car right now
    carBody_->activate(true);

    // Temporarily allow vertical motion if Y was locked
    const btVector3 oldLinearFactor = carBody_->getLinearFactor();
    btVector3 lf = oldLinearFactor;
    if (lf.getY() == 0) {
        lf.setY(1);
        carBody_->setLinearFactor(lf);
    }

    // Clear downward velocity so jump is responsive
    btVector3 vel = carBody_->getLinearVelocity();
    if (vel.getY() < 0) vel.setY(0);
    carBody_->setLinearVelocity(vel);

    // Apply a strong upward impulse
    carBody_->applyCentralImpulse(btVector3(0, force, 0));

    // Disable ground snapping for jump duration (allows proper arc)
    jumpTimer_ = 0.6f;  // Longer window for big jumps
}

/**
 * Calculate terrain height at a given world position.
 * The road follows a sinusoidal curve, with raised curbs on the sides.
 */
float PhysicsWorld::heightAt(float x, float z) const {
    // Road centerline follows sine wave: x_center = amplitude * sin(frequency * z)
    const float roadCenterX = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
    const float lateralDistance = x - roadCenterX, absLateralDistance = std::abs(lateralDistance);
    const float halfRoadWidth = cfg_.roadWidth*0.5f, curbHeight = std::max(0.0f, cfg_.curbHeight);

    // On road surface: flat at y=0
    if (absLateralDistance <= halfRoadWidth) return 0.0f;

    // Transition band for smooth curb ramp (prevents harsh step)
    constexpr float transitionBand = 0.05f; const float transitionEdge = halfRoadWidth + transitionBand;
    if (absLateralDistance <= transitionEdge) {
        const float t = std::clamp((absLateralDistance - halfRoadWidth)/transitionBand, 0.0f, 1.0f);
        return curbHeight * t;
    }
    return curbHeight;  // Off-road: raised curb height
}

/**
 * Main physics step, advances simulation and handles car-specific logic.
 * Called once per frame from App::run().
 */
void PhysicsWorld::step(float dt) {
    if (!world_) return;
    world_->stepSimulation(dt, 2, 1.0f/120.0f);  // 120Hz internal timestep for stability
    if (!carBody_) return;

    // Decrement jump timer
    if (jumpTimer_ > 0.f) jumpTimer_ -= dt;

    // Collision damage cooldown
    if (knockCooldown_ > 0.f) knockCooldown_ -= dt;
    else handleCollisions();

    // Only snap to ground when not in active jump
    if (jumpTimer_ <= 0.f) {
        adjustCarHeight(dt);
    }

    syncCarVisuals(dt);    // Update 3D mesh position/rotation from physics body
}
/**
 * Check for collisions involving the car and apply damage/knockback.
 * Ignores collisions with ground and non-damaging sensors.
 * Tracks the most severe collision in the current frame.
 */
void PhysicsWorld::handleCollisions() {
    constexpr int TAG_GROUND=10, TAG_SENSOR=42;  // Ignore ground and line-follower sensors
    btVector3 bestNormal(0,0,0); float bestAlong=0.f;

    // Scan all collision
    btDispatcher* disp = world_->getDispatcher();
    for (int i=0; i<disp->getNumManifolds(); ++i) {
        btPersistentManifold* manifold = disp->getManifoldByIndexInternal(i);
        const btCollisionObject* a=manifold->getBody0(), *b=manifold->getBody1();
        if (a!=carBody_ && b!=carBody_) continue;  // Only care about car collisions

        const btCollisionObject* other = (a==carBody_)?b:a;
        if (!other || !other->hasContactResponse()) continue;
        const int tag = other->getUserIndex();
        if (tag==TAG_GROUND || tag==TAG_SENSOR) continue;  // Ignore non-damaging collisions

        // Check contact points for penetration depth
        for (int j=0; j<manifold->getNumContacts(); ++j) {
            const btManifoldPoint& pt = manifold->getContactPoint(j);
            if (pt.getDistance() < -0.015f) {  // Negative distance = penetration
                btVector3 n = pt.m_normalWorldOnB; if (b==carBody_) n=-n;  // Normal pointing away from car
                n.setY(0); const btScalar nlen2=n.length2(); if(nlen2<1e-4f) continue;  // Ignore vertical collisions
                n /= btSqrt(nlen2);  // Normalize

                btVector3 vel = carBody_->getLinearVelocity(); const float along = vel.dot(n);
                if (along>0.3f && along>bestAlong) { bestAlong=along; bestNormal=n; }  // Track worst collision
            }
        }
    }

    // Apply damage and knockback if collision was significant
    if (bestAlong > 0.3f) {
        const float shieldFactor = (powerupManager_ && powerupManager_->isShieldActive()) ? 0.f : 1.f;
        const float dmg = shieldFactor * std::clamp(bestAlong*8.0f, 2.0f, 25.0f);  // Scale impact speed to damage
        if (dmg > 0.5f) {
            if (onCollision_) onCollision_();  // Trigger audio/visual effects
            pendingDamage_ += dmg;

            btVector3 vel = carBody_->getLinearVelocity(); vel -= bestNormal*bestAlong;
            carBody_->setLinearVelocity(btVector3(vel.x(), 0, vel.z()));

            // Push car slightly away from obstacle to prevent sticking
            btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
            tr.setOrigin(tr.getOrigin() + bestNormal*0.06f);
            carBody_->setWorldTransform(tr); carBody_->getMotionState()->setWorldTransform(tr);
            knockCooldown_ = 0.2f;  // Brief immunity to prevent double-damage
        }
    }
}


void PhysicsWorld::adjustCarHeight(float dt) {
    if (!carBody_) return;
    btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
    btVector3 pos = tr.getOrigin();

    // Calculate exact ground position (lowered to sit closer to ground)
    float groundY = heightAt(pos.x(), pos.z());
    float targetY = groundY + carHalfHeight_ * 0.2f;  // Lower: use 20% of box height

    // Always snap to ground unless jumping high (> 1.0 unit above ground)
    if (pos.y() < targetY + 1.0f) {
        pos.setY(targetY);
        tr.setOrigin(pos);
        carBody_->setWorldTransform(tr);
        carBody_->getMotionState()->setWorldTransform(tr);
    }
}

void PhysicsWorld::syncCarVisuals(float dt) {
    if (!carMesh_) return;
    btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
    const btVector3& pos = tr.getOrigin();
    carMesh_->position.set(pos.x(), pos.y(), pos.z()); carMesh_->rotation.y = yawFromBasis(tr.getBasis());
    // Apply visual scale if SizeUp powerup is active; multiply original scale
    if (powerupManager_) {
        float s = powerupManager_->getSizeMultiplier();
        if (s <= 0.f) s = 1.f;
        carMesh_->scale.set(baseCarScale_.x * s, baseCarScale_.y * s, baseCarScale_.z * s);
    }
    updateSuspensionTilt(dt);
}

void PhysicsWorld::setupWheelRaysFromBounds() {
    if (!carMesh_) return;
    Box3 box; box.setFromObject(*carMesh_); Vector3 size, center; box.getSize(size); box.getCenter(center);

    const float halfX=size.x*0.5f, halfZ=size.z*0.5f, rest=0.45f, radius=0.35f, localY=-size.y*0.5f+radius+0.06f;

    wheels_[0].localPos = Vector3(-halfX*0.7f, localY,  halfZ*0.7f);
    wheels_[1].localPos = Vector3( halfX*0.7f, localY,  halfZ*0.7f);
    wheels_[2].localPos = Vector3(-halfX*0.7f, localY, -halfZ*0.7f);
    wheels_[3].localPos = Vector3( halfX*0.7f, localY, -halfZ*0.7f);

    for (auto& w : wheels_) { w.radius=radius; w.restLength=rest; w.compression=0.0f; }
    wheelsInit_ = true;
}

void PhysicsWorld::updateSuspensionTilt(float dt) {
    if (!wheelsInit_ || !carMesh_ || !carBody_) return;

    btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);

    float hitY[4] = {0,0,0,0};
    for (int i=0; i<4; ++i) {
        btVector3 wheelWorld = tr * btVector3(wheels_[i].localPos.x, wheels_[i].localPos.y, wheels_[i].localPos.z);
        btVector3 from = wheelWorld + btVector3(0,0.5f,0), to = wheelWorld - btVector3(0,1.5f,0);
        btCollisionWorld::ClosestRayResultCallback cb(from, to); world_->rayTest(from, to, cb);
        hitY[i] = cb.hasHit() ? from.lerp(to, cb.m_closestHitFraction).y() : 0.0f;
    }

    float frontY=(hitY[0]+hitY[1])*0.5f, rearY=(hitY[2]+hitY[3])*0.5f;
    float leftY=(hitY[0]+hitY[2])*0.5f, rightY=(hitY[1]+hitY[3])*0.5f;

    float wheelbase=std::abs(wheels_[0].localPos.z - wheels_[2].localPos.z);
    float track=std::abs(wheels_[1].localPos.x - wheels_[0].localPos.x);

    float pitch = std::atan2(frontY-rearY, wheelbase)*1.2f;
    float roll = std::atan2(leftY-rightY, track)*1.2f;

    float speedRatio = lastLongSpeed_ / carMaxSpeed_; pitch += -speedRatio*0.05f;
    if (lastInput_.left) roll += 0.05f; if (lastInput_.right) roll -= 0.05f;

    static float smoothPitch=0.0f, smoothRoll=0.0f;
    float blend = std::clamp(10.0f*dt, 0.0f, 1.0f);
    smoothPitch += (pitch-smoothPitch)*blend; smoothRoll += (roll-smoothRoll)*blend;

    carMesh_->rotation.x = smoothPitch; carMesh_->rotation.z = smoothRoll;
}

bool PhysicsWorld::getCarTransform(btTransform& out) const {
    if (!carBody_ || !carBody_->getMotionState()) return false;
    carBody_->getMotionState()->getWorldTransform(out); return true;
}

bool PhysicsWorld::raycast(const btVector3& from, const btVector3& to, btVector3& hitPoint, float& fraction) const {
    if (!world_) return false;
    btCollisionWorld::ClosestRayResultCallback cb(from, to); world_->rayTest(from, to, cb);
    if (cb.hasHit()) { btVector3 p=from.lerp(to, cb.m_closestHitFraction); hitPoint=p; fraction=cb.m_closestHitFraction; return true; }
    return false;
}

void PhysicsWorld::addSensorBody(btRigidBody* body) {
    if (!world_ || !body) return; world_->addRigidBody(body); sensorBodies_.push_back(body);
}

void PhysicsWorld::removeSensorBody(btRigidBody* body) {
    if (!world_ || !body) return; world_->removeRigidBody(body);
    auto it = std::find(sensorBodies_.begin(), sensorBodies_.end(), body);
    if (it != sensorBodies_.end()) sensorBodies_.erase(it);
    delete body->getMotionState(); delete body->getCollisionShape(); delete body;
}

int PhysicsWorld::raycastDownTag(const btVector3& origin, float maxDist) const {
    if (!world_) return -1;
    btVector3 from = origin + btVector3(0,0.5f,0), to = origin - btVector3(0,maxDist,0);
    btCollisionWorld::ClosestRayResultCallback cb(from, to); world_->rayTest(from, to, cb);
    if (cb.hasHit()) { const btCollisionObject* obj = cb.m_collisionObject; return obj ? obj->getUserIndex() : -1; }
    return -1;
}

btVector3 PhysicsWorld::getCarLinearVelocity() const {
    if (!carBody_) return btVector3(0,0,0);
    return carBody_->getLinearVelocity();
}

void PhysicsWorld::resetWorld() {
    // Remove sensor bodies
    for (auto* body : sensorBodies_) {
        if (!body) continue;
        world_->removeRigidBody(body);
        if (auto* ms = body->getMotionState()) delete ms;
        if (auto* sh = body->getCollisionShape()) delete sh;
        delete body;
    }
    sensorBodies_.clear();

    // Remove statics but keep mapping to be rebuilt lazily by updateIndex
    for (auto& [meshPtr, entry] : statics_) {
        if (entry.body) { world_->removeRigidBody(entry.body); delete entry.body->getMotionState(); delete entry.body; }
        delete entry.shape;
    }
    statics_.clear();

    // Remove car if present
    destroyCar();

    // Recreate car body if we still have a mesh set
    if (carMesh_) {
        createCarBodyFromMesh();
        resetCar();
    }

    // Reset collision damage accumulator and cooldown
    pendingDamage_ = 0.f; knockCooldown_ = 0.f;
}

void PhysicsWorld::ensureEdgeBarriers() {
    if (!world_) return;
    if (leftBarrier_ && rightBarrier_ && barrierShape_) return;

    // Barriers at the edges of the map (big grass plain), not at road edges.
    // Use worldHalfWidth_ plus a configurable margin to move them further out.
    const float maxX = std::max(20.f, worldHalfWidth_ + barrierMargin_);

    const float barrierHalfX = 0.25f;
    const float barrierHalfY = 50.f;   // tall enough
    const float barrierHalfZ = 5000.f; // long along Z to cover streamed terrain range

    barrierShape_ = new btBoxShape(btVector3(barrierHalfX, barrierHalfY, barrierHalfZ));

    auto makeBarrier = [&](float xSign) -> btRigidBody* {
        btTransform tr; tr.setIdentity();
        tr.setOrigin(btVector3(xSign * maxX, barrierHalfY, 0));
        auto* motion = new btDefaultMotionState(tr);
        btRigidBody::btRigidBodyConstructionInfo info(0.0, motion, barrierShape_);
        auto* body = new btRigidBody(info);
        body->setCollisionFlags(body->getCollisionFlags() | btCollisionObject::CF_STATIC_OBJECT);
        world_->addRigidBody(body);
        return body;
    };

    leftBarrier_  = makeBarrier(-1.f);
    rightBarrier_ = makeBarrier( 1.f);
}
