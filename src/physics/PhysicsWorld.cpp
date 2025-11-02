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
}

PhysicsWorld::~PhysicsWorld() {
    // Clean up car physics
    destroyCar();

    // Clean up all static obstacles
    for (auto& [meshPtr, entry] : statics_) {
        if (entry.body) {
            world_->removeRigidBody(entry.body);
            delete entry.body->getMotionState();
            delete entry.body;
        }
        delete entry.shape;
    }
    statics_.clear();

    // Clean up Bullet Physics components (order matters!)
    delete world_;
    delete solver_;
    delete broadphase_;
    delete dispatcher_;
    delete collisionCfg_;

    world_ = nullptr;
    solver_ = nullptr;
    broadphase_ = nullptr;
    dispatcher_ = nullptr;
    collisionCfg_ = nullptr;
}

bool PhysicsWorld::isObstacle(const threepp::Object3D& obj) {
    return utils::startsWith(obj.name, "OBST_");
}

void PhysicsWorld::computeWorldAABB(threepp::Object3D& obj, threepp::Box3& outBox) {
    outBox.setFromObject(obj);
}

void PhysicsWorld::ensureStaticBody(threepp::Mesh& mesh) {
    const threepp::Mesh* meshKey = &mesh;

    // Skip if already has a physics body
    if (statics_.find(meshKey) != statics_.end()) return;

    // Calculate world-space bounding box
    threepp::Box3 boundingBox;
    computeWorldAABB(mesh, boundingBox);

    threepp::Vector3 size;
    boundingBox.getSize(size);
    threepp::Vector3 center;
    boundingBox.getCenter(center);

    // Create box collision shape with minimum size to avoid degenerate shapes
    constexpr float minHalfExtent = 0.05f;
    const float halfWidth = std::max(minHalfExtent, size.x * 0.5f);
    const float halfHeight = std::max(minHalfExtent, size.y * 0.5f);
    const float halfDepth = std::max(minHalfExtent, size.z * 0.5f);

    auto* collisionShape = new btBoxShape(btVector3(halfWidth, halfHeight, halfDepth));

    // Position at mesh center
    btTransform transform;
    transform.setIdentity();
    transform.setOrigin(btVector3(center.x, center.y, center.z));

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

    // Calculate car dimensions from visual mesh
    threepp::Box3 boundingBox;
    boundingBox.setFromObject(*carMesh_);

    threepp::Vector3 meshSize;
    boundingBox.getSize(meshSize);
    threepp::Vector3 meshCenter;
    boundingBox.getCenter(meshCenter);

    // Create collision shape with minimum sizes to avoid degenerate cases
    constexpr float minWidth = 0.5f;
    constexpr float minHeight = 0.3f;
    constexpr float minLength = 1.0f;

    const btVector3 halfExtents(
        std::max(minWidth, meshSize.x * 0.5f),
        std::max(minHeight, meshSize.y * 0.5f),
        std::max(minLength, meshSize.z * 0.5f)
    );

    carHalfHeight_ = static_cast<float>(halfExtents.getY());
    carShape_ = new btBoxShape(halfExtents);

    // Initial transform at mesh center
    btTransform initialTransform;
    initialTransform.setIdentity();
    initialTransform.setOrigin(btVector3(meshCenter.x, meshCenter.y, meshCenter.z));

    // Calculate inertia tensor for realistic rotation
    btVector3 localInertia(0, 0, 0);
    carShape_->calculateLocalInertia(carMass_, localInertia);

    // Create dynamic rigid body with mass
    auto* motionState = new btDefaultMotionState(initialTransform);
    btRigidBody::btRigidBodyConstructionInfo rigidBodyInfo(carMass_, motionState, carShape_, localInertia);
    carBody_ = new btRigidBody(rigidBodyInfo);

    // Constrain to 2D driving (XZ plane movement, Y-axis rotation only)
    carBody_->setLinearFactor(btVector3(1, 0, 1));  // Move in X and Z only
    carBody_->setAngularFactor(btVector3(0, 1, 0)); // Rotate around Y-axis only

    carBody_->setFriction(1.0f);
    carBody_->setRollingFriction(0.2f);
    carBody_->setRestitution(0.0f);

    // Ensure the car never sleeps; avoids "won't move" when applying input at spawn
    carBody_->setActivationState(DISABLE_DEACTIVATION);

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

void PhysicsWorld::applyInput(const CarInput& input, const float dt) {
    if (!carBody_) return;

    // Keep car body active to respond to input
    carBody_->activate(true);

    // Get car's forward direction in world space
    btTransform carTransform;
    carBody_->getMotionState()->getWorldTransform(carTransform);
    const btMatrix3x3& rotationMatrix = carTransform.getBasis();

    btVector3 forwardDirection = rotationMatrix.getColumn(2); // Z-axis is forward
    forwardDirection.setY(0);
    forwardDirection.normalize();

    // Calculate current speed along forward direction
    btVector3 velocity = carBody_->getLinearVelocity();
    velocity.setY(0); // Ignore vertical component
    const float currentSpeed = static_cast<float>(velocity.dot(forwardDirection));

    // Get powerup modifiers
    float speedMultiplier = 1.0f;
    float nitroForce = 0.0f;
    if (powerupManager_) {
        speedMultiplier = powerupManager_->getSpeedMultiplier();
        nitroForce = powerupManager_->getNitroForce();
    }

    // Apply acceleration, braking, or friction
    float targetSpeed = currentSpeed;

    // Apply nitro boost if active
    if (nitroForce > 0.0f) {
        targetSpeed += nitroForce * dt;
    }

    if (input.forward) {
        targetSpeed += (carAccel_ * speedMultiplier) * dt;
    } else if (input.backward) {
        targetSpeed -= carBrake_ * dt;
    } else {
        // Apply friction when no input
        constexpr float frictionDecel = 10.f;
        if (targetSpeed > 0.f) {
            targetSpeed = std::max(0.f, targetSpeed - frictionDecel * dt);
        } else if (targetSpeed < 0.f) {
            targetSpeed = std::min(0.f, targetSpeed + frictionDecel * dt);
        }
    }

    // Clamp to maximum speeds (reverse is slower, speed boost affects max)
    constexpr float reverseSpeedFactor = 0.5f;
    const float effectiveMaxSpeed = carMaxSpeed_ * speedMultiplier;
    targetSpeed = std::clamp(targetSpeed, -effectiveMaxSpeed * reverseSpeedFactor, effectiveMaxSpeed);

    // Calculate new velocity with lateral drift damping
    btVector3 newVelocity = forwardDirection * targetSpeed;

    // Get right direction and preserve small amount of lateral drift for realism
    btVector3 rightDirection = rotationMatrix.getColumn(0); // X-axis is right
    rightDirection.setY(0);
    rightDirection.normalize();

    const float lateralSpeed = static_cast<float>(velocity.dot(rightDirection));
    constexpr float lateralDampingFactor = 0.2f; // Preserve 20% of lateral drift
    newVelocity += rightDirection * (lateralSpeed * lateralDampingFactor);

    // Preserve Y velocity (don't force to 0 if jumping/in air)
    btVector3 currentVelocity = carBody_->getLinearVelocity();
    carBody_->setLinearVelocity(btVector3(newVelocity.x(), currentVelocity.y(), newVelocity.z()));

    // Apply steering (angular velocity scales with speed for realistic handling)
    const float speedFraction = std::min(1.f, std::abs(targetSpeed) / carMaxSpeed_);
    float yawRate = 0.f;

    if (input.left) {
        yawRate += carTurnRate_ * speedFraction;
    }
    if (input.right) {
        yawRate -= carTurnRate_ * speedFraction;
    }

    carBody_->setAngularVelocity(btVector3(0, yawRate, 0));
}

void PhysicsWorld::applyJumpForce(float force) {
    std::cout << "[PhysicsWorld] applyJumpForce called with force=" << force << std::endl;

    if (!carBody_) {
        std::cout << "[PhysicsWorld] ERROR: carBody_ is null!\n";
        return;
    }

    std::cout << "[PhysicsWorld] Setting linear factor to allow Y movement\n";
    // Temporarily allow Y movement for jump
    carBody_->setLinearFactor(btVector3(1, 1, 1));

    // Apply upward impulse
    btVector3 currentVel = carBody_->getLinearVelocity();
    std::cout << "[PhysicsWorld] Current velocity: ("
              << currentVel.x() << ", " << currentVel.y() << ", " << currentVel.z() << ")\n";

    currentVel.setY(force);
    carBody_->setLinearVelocity(currentVel);

    btVector3 newVel = carBody_->getLinearVelocity();
    std::cout << "[PhysicsWorld] New velocity: ("
              << newVel.x() << ", " << newVel.y() << ", " << newVel.z() << ")\n";
    std::cout << "[PhysicsWorld] Jump force applied successfully!\n";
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

                // Only process significant penetrating contacts
                // Use stricter threshold to avoid false triggers from curb/ground contacts
                if (pt.getDistance() < -0.05f) { // Require clear penetration
                     btVector3 n = pt.m_normalWorldOnB;
                     if (b == carBody_) n = -n;

                     // Project to horizontal plane (ignore vertical collisions)
                     n.setY(0);

                     // Only process horizontal collisions (obstacles, not ground)
                     if (n.length2() > 0.1f) { // Require substantial horizontal component
                         n.normalize();
                         accumNormal += n;
                         collided = true;
                     }
                 }
            }
        }

        // Check if shield powerup is active
        bool shieldActive = false;
        if (powerupManager_) {
            shieldActive = powerupManager_->isShieldActive();
        }

        // Apply collision response for actual obstacles (not terrain/curbs) if no shield
        if (collided && knockCooldown_ <= 0.f && !shieldActive) {
            btVector3 nDir = (accumNormal.length2() > 1e-6) ? accumNormal.normalized() : btVector3(0,0,0);
            if (nDir.length2() < 1e-6) return; // No valid collision normal

            // Get car forward direction and velocity
            btTransform carTr;
            carBody_->getMotionState()->getWorldTransform(carTr);
            btVector3 carForward = carTr.getBasis().getColumn(2);
            carForward.setY(0);
            if (carForward.length2() > 1e-6) carForward.normalize();

            btVector3 vel = carBody_->getLinearVelocity();
            vel.setY(0);
            const float speed = std::sqrt(static_cast<float>(vel.length2()));

            // Only process collisions with significant speed (avoid false triggers at rest/slow)
            if (speed < 2.0f) return;

            // Calculate how much velocity is going INTO the obstacle
            const float velocityIntoObstacle = vel.dot(nDir);

            // Only respond if moving INTO obstacle (positive dot product)
            if (velocityIntoObstacle > 0.1f) {
                // Check if this is a head-on collision (forward faces obstacle)
                const float headOnDot = (-carForward).dot(nDir);
                const bool isHeadOn = headOnDot > 0.5f;

                if (isHeadOn && speed >= 3.0f) {
                    // Significant head-on collision: reflect velocity along collision normal
                    // Remove component going into obstacle, preserve sliding component
                    btVector3 newVel = vel - nDir * velocityIntoObstacle;
                    carBody_->setLinearVelocity(btVector3(newVel.x(), 0, newVel.z()));

                    // Small separation nudge to prevent sticking
                    btTransform tr;
                    carBody_->getMotionState()->getWorldTransform(tr);
                    btVector3 pos = tr.getOrigin();
                    pos += nDir * 0.05f; // Small nudge away
                    tr.setOrigin(pos);
                    carBody_->setWorldTransform(tr);
                    carBody_->getMotionState()->setWorldTransform(tr);

                    knockCooldown_ = 0.2f; // Cooldown to avoid repeat triggers
                } else if (!isHeadOn && velocityIntoObstacle > speed * 0.3f) {
                    // Glancing collision: just remove the component going into obstacle
                    btVector3 newVel = vel - nDir * (velocityIntoObstacle * 0.8f);
                    carBody_->setLinearVelocity(btVector3(newVel.x(), 0, newVel.z()));
                    knockCooldown_ = 0.1f;
                }
            }
        }

        // Smoothly adjust Y to follow curb/sidewalk height profile
        btTransform tr;
        carBody_->getMotionState()->getWorldTransform(tr);
        btVector3 pos = tr.getOrigin();
        const float currentY = static_cast<float>(pos.y());
        const float targetY = heightAt(static_cast<float>(pos.x()), static_cast<float>(pos.z())) + carHalfHeight_;

        // Check if car has landed from jump (Y velocity is downward and near ground)
        btVector3 vel = carBody_->getLinearVelocity();
        const bool isInAir = currentY > targetY + 0.5f;
        const bool hasLanded = !isInAir && vel.y() < -0.5f; // Falling down, not just slightly moving

        static int landingDebugCounter = 0;
        if ((landingDebugCounter++ % 60) == 0) { // Print every ~1 second
            std::cout << "[Physics] currentY=" << currentY << " targetY=" << targetY
                      << " velY=" << vel.y() << " isInAir=" << isInAir
                      << " hasLanded=" << hasLanded << std::endl;
        }

        // Re-constrain to 2D if landed from jump
        if (hasLanded) {
            std::cout << "[PhysicsWorld] CAR LANDED! Re-constraining to 2D\n";
            carBody_->setLinearFactor(btVector3(1, 0, 1));
            vel.setY(0);
            carBody_->setLinearVelocity(vel);
        }

        // Smooth interpolation to target height (prevents sudden snaps)
        const float heightDiff = targetY - currentY;
        constexpr float maxHeightChange = 2.0f; // Max height change per frame

        if (std::abs(heightDiff) > 0.01f && !isInAir) {
            // Clamp height change to prevent physics explosions (only when on ground)
            const float actualChange = std::clamp(heightDiff, -maxHeightChange * dt, maxHeightChange * dt);
            pos.setY(currentY + actualChange);
            tr.setOrigin(pos);
            carBody_->setWorldTransform(tr);
            carBody_->getMotionState()->setWorldTransform(tr);
        }
    }

    // Sync car mesh from physics
    if (carBody_ && carMesh_) {
        btTransform tr; carBody_->getMotionState()->getWorldTransform(tr);
        const btVector3 p = tr.getOrigin();
        carMesh_->position.set((float)p.x(), (float)p.y(), (float)p.z());

        const btMatrix3x3& b = tr.getBasis();
        float yaw = utils::yawFromBasis(b);
        carMesh_->rotation.y = yaw;
    }
}