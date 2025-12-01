#include "physics/PhysicsWorld.hpp"
#include "game/PowerupManager.hpp"
#include <btBulletDynamicsCommon.h>
#include <threepp/math/Box3.hpp>
#include <cmath>
#include <algorithm>

namespace {
inline bool startsWith(const std::string& s, const char* p) { return s.rfind(p,0)==0; }
inline float yawFromBasis(const btMatrix3x3& basis) {
    const btVector3 fwd = basis.getColumn(2);
    return std::atan2(static_cast<float>(fwd.x()), static_cast<float>(fwd.z()));
}
}

using namespace threepp;

PhysicsWorld::PhysicsWorld(std::shared_ptr<Scene> scene, const EnvironmentConfig& cfg)
    : scene_(std::move(scene)), cfg_(cfg) {
    collisionCfg_ = new btDefaultCollisionConfiguration();
    dispatcher_ = new btCollisionDispatcher(collisionCfg_);
    broadphase_ = new btDbvtBroadphase();
    solver_ = new btSequentialImpulseConstraintSolver();
    world_ = new btDiscreteDynamicsWorld(dispatcher_, broadphase_, solver_, collisionCfg_);
    world_->setGravity(btVector3(0, -9.81f, 0));

    // Ground plane
    groundShape_ = new btStaticPlaneShape(btVector3(0,1,0), 0.0f);
    btTransform tr; tr.setIdentity();
    auto* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo info(0.0f, motion, groundShape_);
    groundBody_ = new btRigidBody(info);
    groundBody_->setFriction(1.0f); groundBody_->setRestitution(0.0f); groundBody_->setUserIndex(10);
    world_->addRigidBody(groundBody_);
}

PhysicsWorld::~PhysicsWorld() {
    destroyCar();
    for (auto& [meshPtr, entry] : statics_) {
        if (entry.body) { world_->removeRigidBody(entry.body); delete entry.body->getMotionState(); delete entry.body; }
        delete entry.shape;
    }
    statics_.clear();
    if (groundBody_) { world_->removeRigidBody(groundBody_); delete groundBody_->getMotionState(); delete groundBody_; }
    delete groundShape_; delete world_; delete solver_; delete broadphase_; delete dispatcher_; delete collisionCfg_;
}

bool PhysicsWorld::isObstacle(const Object3D& obj) { return startsWith(obj.name, "OBST_"); }

void PhysicsWorld::ensureStaticBody(Mesh& mesh) {
    const Mesh* meshKey = &mesh;
    if (statics_.find(meshKey) != statics_.end()) return;

    Box3 boundingBox; boundingBox.setFromObject(mesh); Vector3 size, center;
    boundingBox.getSize(size); boundingBox.getCenter(center);

    btCollisionShape* collisionShape = nullptr; btTransform transform; transform.setIdentity();

    if (mesh.name == "OBST_TREE") {
        const float trunkR=0.22f, trunkH=std::max(0.8f, size.y*0.55f);
        collisionShape = new btCylinderShape(btVector3(trunkR, trunkH*0.5f, trunkR));
        transform.setOrigin(btVector3(center.x, boundingBox.min().y + trunkH*0.5f, center.z));
    } else {
        constexpr float minHalfExtent = 0.05f;
        const float hW=std::max(minHalfExtent, size.x*0.5f), hH=std::max(minHalfExtent, size.y*0.5f), hD=std::max(minHalfExtent, size.z*0.5f);
        collisionShape = new btBoxShape(btVector3(hW, hH, hD));
        transform.setOrigin(btVector3(center.x, center.y, center.z));
    }

    auto* motionState = new btDefaultMotionState(transform);
    btRigidBody::btRigidBodyConstructionInfo rigidBodyInfo(0.0f, motionState, collisionShape);
    auto* rigidBody = new btRigidBody(rigidBodyInfo);
    rigidBody->setFriction(0.9f); rigidBody->setRestitution(0.0f); rigidBody->setUserIndex(11);
    world_->addRigidBody(rigidBody);
    statics_.emplace(meshKey, StaticEntry{meshKey, collisionShape, rigidBody});
}

void PhysicsWorld::pruneMissingStatics(const std::unordered_set<const Mesh*>& current) {
    for (auto it = statics_.begin(); it != statics_.end(); ) {
        if (!current.count(it->first)) {
            if (it->second.body) { world_->removeRigidBody(it->second.body); delete it->second.body->getMotionState(); delete it->second.body; }
            delete it->second.shape; it = statics_.erase(it);
        } else { ++it; }
    }
}

void PhysicsWorld::updateIndex() {
    std::unordered_set<const Mesh*> current;
    scene_->traverseType<Mesh>([&](Mesh& mesh){ if (isObstacle(mesh)) { current.insert(&mesh); ensureStaticBody(mesh); } });
    pruneMissingStatics(current);
}

void PhysicsWorld::destroyCar() {
    if (carBody_) { world_->removeRigidBody(carBody_); delete carBody_->getMotionState(); delete carBody_; carBody_=nullptr; }
    delete carShape_; carShape_=nullptr;
}

void PhysicsWorld::createCarBodyFromMesh() {
    if (!carMesh_) return;
    Box3 box; box.setFromObject(*carMesh_); Vector3 size, center; box.getSize(size); box.getCenter(center);

    btVector3 halfExt(std::max(0.5f,size.x*0.5f), std::max(0.3f,size.y*0.5f), std::max(1.0f,size.z*0.5f));
    carHalfHeight_ = halfExt.y(); carShape_ = new btBoxShape(halfExt);

    btTransform tr; tr.setIdentity(); tr.setOrigin(btVector3(0, carHalfHeight_, 0));
    btVector3 inertia(0,0,0); carShape_->calculateLocalInertia(carMass_, inertia);

    auto* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo info(carMass_, motion, carShape_, inertia);
    carBody_ = new btRigidBody(info);

    carBody_->setLinearFactor(btVector3(1,1,1)); carBody_->setAngularFactor(btVector3(0,1,0));
    carBody_->setFriction(1.0f); carBody_->setRollingFriction(0.2f); carBody_->setRestitution(0.0f);
    carBody_->setActivationState(DISABLE_DEACTIVATION);

    world_->addRigidBody(carBody_); setupWheelRaysFromBounds();
}

void PhysicsWorld::setCarMesh(const std::shared_ptr<Group>& carMesh) {
    carMesh_ = carMesh; destroyCar(); createCarBodyFromMesh();
}

void PhysicsWorld::resetCar() {
    if (!carBody_) return;
    btTransform tr; tr.setIdentity(); tr.setOrigin(btVector3(0, heightAt(0,0)+carHalfHeight_, 0));
    carBody_->setWorldTransform(tr); carBody_->getMotionState()->setWorldTransform(tr);
    carBody_->setLinearVelocity(btVector3(0,0,0)); carBody_->setAngularVelocity(btVector3(0,0,0));
}

void PhysicsWorld::applyInput(const CarInput& input, float dt) {
    if (!carBody_) return;

    btTransform transform; carBody_->getMotionState()->getWorldTransform(transform);
    btVector3 forward = transform.getBasis().getColumn(2); forward.setY(0); forward.normalize();
    btVector3 velocity = carBody_->getLinearVelocity(); float currentSpeed = velocity.dot(forward);

    float speedMult=1.0f, nitroBoost=0.0f;
    if (powerupManager_) { speedMult=powerupManager_->getSpeedMultiplier(); nitroBoost=powerupManager_->getNitroForce(); }

    const float vmax = carMaxSpeed_ * speedMult;
    float speedChange = nitroBoost*dt;

    if (input.forward) {
        // Taper acceleration as we approach vmax for more natural feel
        float norm = std::clamp(std::abs(currentSpeed) / std::max(1e-3f, vmax), 0.0f, 1.0f);
        float accelAvail = std::max(0.0f, carAccel_ * (1.0f - norm));
        speedChange += accelAvail * dt;
    } else if (input.backward) {
        speedChange -= carBrake_ * dt;
    } else {
        // Coasting: light rolling resistance bringing speed toward zero
        speedChange -= std::copysign(std::min(8.0f*dt, std::abs(currentSpeed)), currentSpeed);
    }

    float targetSpeed = std::clamp(currentSpeed + speedChange, -0.5f * vmax, vmax);
    carBody_->setLinearVelocity(btVector3(forward.x()*targetSpeed, velocity.y(), forward.z()*targetSpeed));

    float yawRate = 0.f;
    if (input.left) yawRate += carTurnRate_;
    if (input.right) yawRate -= carTurnRate_;
    float speedFactor = std::min(1.f, std::abs(targetSpeed)/std::max(1e-3f, carMaxSpeed_));
    yawRate *= speedFactor;

    if (input.drift) { yawRate *= 1.5f; carBody_->setFriction(0.4f); }
    else { carBody_->setFriction(1.0f); }

    carBody_->setAngularVelocity(btVector3(0, yawRate, 0));
    lastInput_ = input; lastLongSpeed_ = targetSpeed;
}

void PhysicsWorld::applyJumpForce(float force) {
    if (!carBody_) return;
    btVector3 currentVel = carBody_->getLinearVelocity(); currentVel.setY(force);
    carBody_->setLinearVelocity(currentVel);
}

float PhysicsWorld::heightAt(float x, float z) const {
    const float roadCenterX = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
    const float lateralDistance = x - roadCenterX, absLateralDistance = std::abs(lateralDistance);
    const float halfRoadWidth = cfg_.roadWidth*0.5f, curbHeight = std::max(0.0f, cfg_.curbHeight);

    if (absLateralDistance <= halfRoadWidth) return 0.0f;

    constexpr float transitionBand = 0.05f; const float transitionEdge = halfRoadWidth + transitionBand;
    if (absLateralDistance <= transitionEdge) {
        const float t = std::clamp((absLateralDistance - halfRoadWidth)/transitionBand, 0.0f, 1.0f);
        return curbHeight * t;
    }
    return curbHeight;
}

void PhysicsWorld::step(float dt) {
    if (!world_) return;
    world_->stepSimulation(dt, 2, 1.0f/120.0f);
    if (!carBody_) return;

    if (knockCooldown_ > 0.f) knockCooldown_ -= dt;
    else handleCollisions();

    adjustCarHeight(dt); syncCarVisuals(dt);
}

void PhysicsWorld::handleCollisions() {
    constexpr int TAG_GROUND=10, TAG_SENSOR=42;
    btVector3 bestNormal(0,0,0); float bestAlong=0.f;

    btDispatcher* disp = world_->getDispatcher();
    for (int i=0; i<disp->getNumManifolds(); ++i) {
        btPersistentManifold* manifold = disp->getManifoldByIndexInternal(i);
        const btCollisionObject* a=manifold->getBody0(), *b=manifold->getBody1();
        if (a!=carBody_ && b!=carBody_) continue;

        const btCollisionObject* other = (a==carBody_)?b:a;
        if (!other || !other->hasContactResponse()) continue;
        const int tag = other->getUserIndex();
        if (tag==TAG_GROUND || tag==TAG_SENSOR) continue;

        for (int j=0; j<manifold->getNumContacts(); ++j) {
            const btManifoldPoint& pt = manifold->getContactPoint(j);
            if (pt.getDistance() < -0.015f) {
                btVector3 n = pt.m_normalWorldOnB; if (b==carBody_) n=-n;
                n.setY(0); const btScalar nlen2=n.length2(); if(nlen2<1e-4f) continue;
                n /= btSqrt(nlen2);

                btVector3 vel = carBody_->getLinearVelocity(); const float along = vel.dot(n);
                if (along>0.3f && along>bestAlong) { bestAlong=along; bestNormal=n; }
            }
        }
    }

    if (bestAlong > 0.3f) {
        const float shieldFactor = (powerupManager_ && powerupManager_->isShieldActive()) ? 0.f : 1.f;
        const float dmg = shieldFactor * std::clamp(bestAlong*8.0f, 2.0f, 25.0f);
        if (dmg > 0.5f) {
            if (onCollision_) onCollision_(); pendingDamage_ += dmg;

            btVector3 vel = carBody_->getLinearVelocity(); vel -= bestNormal*bestAlong;
            carBody_->setLinearVelocity(btVector3(vel.x(), 0, vel.z()));

            btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
            tr.setOrigin(tr.getOrigin() + bestNormal*0.06f);
            carBody_->setWorldTransform(tr); carBody_->getMotionState()->setWorldTransform(tr);
            knockCooldown_ = 0.2f;
        }
    }
}

void PhysicsWorld::adjustCarHeight(float dt) {
    if (!carBody_) return;
    btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
    btVector3 pos = tr.getOrigin();
    float targetY = heightAt(pos.x(), pos.z()) + carHalfHeight_;

    // Only snap to ground if car is at or below ground level (allows jumping)
    if (pos.y() <= targetY + 0.01f) {
        pos.setY(targetY); tr.setOrigin(pos);
        carBody_->setWorldTransform(tr); carBody_->getMotionState()->setWorldTransform(tr);
    }
}

void PhysicsWorld::syncCarVisuals(float dt) {
    if (!carMesh_) return;
    btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
    const btVector3& pos = tr.getOrigin();
    carMesh_->position.set(pos.x(), pos.y(), pos.z()); carMesh_->rotation.y = yawFromBasis(tr.getBasis());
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
