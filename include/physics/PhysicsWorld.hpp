#pragma once

#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <threepp/threepp.hpp>
#include "Car.hpp"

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
// Thin wrapper around Bullet to:
// - Maintain a dynamics world
// - Create static collision bodies for streamed obstacles (by name prefix "OBST_")
// - Simulate a single dynamic car body constrained to the XZ plane (yaw allowed)
// - Apply simple car controls from CarInput (accelerate/brake/turn)
class PhysicsWorld {
public:
    explicit PhysicsWorld(std::shared_ptr<threepp::Scene> scene);
    ~PhysicsWorld();

    // Discover obstacles under the scene and keep a matching set of static rigid bodies.
    // Safe to call every frame (incremental update).
    void updateIndex();

    // Create/replace the car rigid body to follow the provided mesh/group (visual).
    void setCarMesh(const std::shared_ptr<threepp::Group>& carMesh);

    // Reset car pose and velocities to origin, keep current mesh reference.
    void resetCar();

    // Apply input for this frame; uses simple velocities. Call before step().
    void applyInput(const CarInput& input, float dt);

    // Step Bullet simulation and sync carMesh transform from physics.
    void step(float dt);

private:
    std::shared_ptr<threepp::Scene> scene_;

    // Bullet core
    btDefaultCollisionConfiguration* collisionCfg_{};
    btCollisionDispatcher* dispatcher_{};
    btBroadphaseInterface* broadphase_{};
    btSequentialImpulseConstraintSolver* solver_{};
    btDiscreteDynamicsWorld* world_{};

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

    // Tuning parameters
    float carMass_{1200.f};
    float carMaxSpeed_{40.f};
    float carAccel_{50.f};
    float carBrake_{30.f};
    float carTurnRate_{2.0f}; // rad/s at full speed

    // Knockback behavior on collision
    float knockbackFactor_{0.35f};   // fraction of incoming speed applied backwards
    float knockbackMin_{1.2f};       // minimum reverse speed
    float knockbackMax_{7.0f};       // maximum reverse speed
    float knockNudge_{0.06f};        // immediate separation distance (meters)
    float knockCooldown_{0.f};       // seconds until next knockback allowed

    // Helpers
    static bool isObstacle(const threepp::Object3D& obj);
    static void computeWorldAABB(threepp::Object3D& obj, threepp::Box3& outBox);
    void ensureStaticBody(threepp::Mesh& mesh);
    void pruneMissingStatics(const std::unordered_set<const threepp::Mesh*>& current);

    // Car helpers
    void destroyCar();
    void createCarBodyFromMesh();
};
