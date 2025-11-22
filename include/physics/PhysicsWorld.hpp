#pragma once

#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <threepp/threepp.hpp>
#include "Car.hpp"
#include "scene/Environment.hpp"

// Forward declarations for Bullet
class btDefaultCollisionConfiguration;
class btCollisionDispatcher;
class btBroadphaseInterface;
class btSequentialImpulseConstraintSolver;
class btDiscreteDynamicsWorld;
class btCollisionShape;
class btRigidBody;
class btMotionState;

// PhysicsWorld
// -------------
// Physics simulation manager using Bullet Physics for the driving game.
//
// Features:
//   - Dynamic car physics with realistic mass and inertia
//   - Static collision bodies for obstacles (objects with "OBST_" prefix)
//   - Arcade-style driving controls (acceleration, braking, steering)
//   - Collision detection and response
//   - Height-based terrain following (curbs and sidewalks)
//   - Constrained to 2D driving (XZ plane movement, Y-axis rotation)
//
// Usage:
//   1. Create with scene and environment config
//   2. Call setCarMesh() to setup car physics
//   3. Each frame: updateIndex() (occasional), applyInput(), step()
//   4. Car visual mesh is automatically synced with physics
class PhysicsWorld {
public:
    explicit PhysicsWorld(std::shared_ptr<threepp::Scene> scene, const EnvironmentConfig& cfg);
    ~PhysicsWorld();

    /// Update physics bodies for obstacles in the scene
    /// Incrementally adds/removes bodies as terrain streams in/out
    void updateIndex();

    /// Set the visual car mesh and create matching physics body
    /// @param carMesh The car's visual representation (Group containing meshes)
    void setCarMesh(const std::shared_ptr<threepp::Group>& carMesh);

    /// Reset car to origin with zero velocity
    /// Position is adjusted for terrain height (curbs/sidewalks)
    void resetCar();

    /// Apply player input to car physics (call before step())
    /// @param input Current input state (forward/backward/left/right)
    /// @param dt Delta time in seconds
    void applyInput(const CarInput& input, float dt);

    /// Advance physics simulation and sync visual mesh
    /// @param dt Delta time in seconds (typically 1/60)
    void step(float dt);

    /// Set powerup manager for effect integration
    /// @param powerupMgr Pointer to powerup manager (can be null)
    void setPowerupManager(class PowerupManager* powerupMgr) { powerupManager_ = powerupMgr; }

    /// Apply jump force to car (for jump powerup)
    /// @param force Upward force to apply
    void applyJumpForce(float force);

    /// Set callback for collision events (e.g., for crash sounds)
    /// @param callback Function called when car collides with obstacle
    void setCollisionCallback(std::function<void()> callback) { onCollision_ = std::move(callback); }

    /// Get the current transform of the car for line following
    /// @param out Transform object to be filled with the car's world transform
    /// @return True if the transform was successfully retrieved, false if the car body doesn't exist
    bool getCarTransform(class btTransform& out) const;

private:
    std::shared_ptr<threepp::Scene> scene_;
    EnvironmentConfig cfg_{};

    // Bullet core
    btDefaultCollisionConfiguration* collisionCfg_{};
    btCollisionDispatcher* dispatcher_{};
    btBroadphaseInterface* broadphase_{};
    btSequentialImpulseConstraintSolver* solver_{};
    btDiscreteDynamicsWorld* world_{};

    // Static ground (for raycast suspension)
    btCollisionShape* groundShape_{};
    btRigidBody* groundBody_{};

    // Static obstacle bookkeeping (by Mesh* address)
    struct StaticEntry {
        const threepp::Mesh* mesh{}; // non-owning
        btCollisionShape* shape{};
        btRigidBody* body{};
    };
    std::unordered_map<const threepp::Mesh*, StaticEntry> statics_;

    // Car body and visual
    std::shared_ptr<threepp::Group> carMesh_;
    btCollisionShape* carShape_{};
    btRigidBody* carBody_{};
    float carHalfHeight_{0.5f};

    // Car tuning parameters
    float carMass_{1200.f};
    float carMaxSpeed_{120.f};
    float carAccel_{100.f};
    float carBrake_{30.f};
    float carTurnRate_{2.5f};

    // Collision cooldown timer
    float knockCooldown_{0.f};

    // Powerup integration
    class PowerupManager* powerupManager_{nullptr};

    // Simple raycast suspension (visual tilt)
    struct WheelRay {
        threepp::Vector3 localPos{0,0,0};
        float radius{0.35f};
        float restLength{0.35f};
        float compression{0.0f};
    };
    WheelRay wheels_[4]{}; // FL, FR, RL, RR
    bool wheelsInit_{false};

    // Cache last input/speed for visual tilt
    CarInput lastInput_{};
    float lastLongSpeed_{0.f};

    // Collision callback (for sound effects)
    std::function<void()> onCollision_;

    // Helpers
    static bool isObstacle(const threepp::Object3D& obj);
    void ensureStaticBody(threepp::Mesh& mesh);
    void pruneMissingStatics(const std::unordered_set<const threepp::Mesh*>& current);

    // Car helpers
    void destroyCar();
    void createCarBodyFromMesh();
    void setupWheelRaysFromBounds();

    // Physics helpers
    float heightAt(float x, float z) const;
    void handleCollisions();
    void adjustCarHeight(float dt);
    void syncCarVisuals(float dt);
    void updateSuspensionTilt(float dt);
};
