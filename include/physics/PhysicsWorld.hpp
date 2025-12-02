#pragma once
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <threepp/threepp.hpp>
#include "Car.hpp"
#include "scene/Environment.hpp"
#include <btBulletDynamicsCommon.h>

// Bullet physics world: car body, obstacles, arcade driving
class PhysicsWorld {
public:
    explicit PhysicsWorld(std::shared_ptr<threepp::Scene> scene, const EnvironmentConfig& cfg);
    ~PhysicsWorld();

    void updateIndex();
    void setCarMesh(const std::shared_ptr<threepp::Group>& carMesh);
    void resetCar();
    void applyInput(const CarInput& input, float dt);
    void step(float dt);
    void setPowerupManager(class PowerupManager* pm) { powerupManager_ = pm; }
    void applyJumpForce(float force);
    void setCollisionCallback(std::function<void()> cb) { onCollision_ = std::move(cb); }
    [[nodiscard]] bool getCarTransform(btTransform& out) const;
    bool raycast(const btVector3& from, const btVector3& to, btVector3& hitPoint, float& fraction) const;
    void addSensorBody(btRigidBody* body);
    void removeSensorBody(btRigidBody* body);
    int raycastDownTag(const btVector3& origin, float maxDist) const;
    float popCollisionDamage() { float d = pendingDamage_; pendingDamage_ = 0.f; return d; }
    btVector3 getCarLinearVelocity() const;
    // Test-only helper to query ground height without exposing internals
    float debugHeightAt(float x, float z) const { return heightAt(x, z); }
    void resetWorld(); // Reset dynamic state (car, sensors, statics index) without destroying world
    // Set map half-width (X extent of the grass plain); barriers will be placed at ±worldHalfWidth
    void setWorldHalfWidth(float w) { worldHalfWidth_ = std::max(1.0f, w); }
    void setBarrierMargin(float m) { barrierMargin_ = std::max(0.0f, m); }

private:
    std::shared_ptr<threepp::Scene> scene_;
    EnvironmentConfig cfg_;

    // Bullet core
    btDefaultCollisionConfiguration* collisionCfg_{};
    btCollisionDispatcher* dispatcher_{};
    btBroadphaseInterface* broadphase_{};
    btSequentialImpulseConstraintSolver* solver_{};
    btDiscreteDynamicsWorld* world_{};

    // Ground
    btCollisionShape* groundShape_{}; btRigidBody* groundBody_{};

    // Static obstacles
    struct StaticEntry { const threepp::Mesh* mesh{}; btCollisionShape* shape{}; btRigidBody* body{}; };
    std::unordered_map<const threepp::Mesh*, StaticEntry> statics_;

    // Car
    std::shared_ptr<threepp::Group> carMesh_{};
    btCollisionShape* carShape_{};
    btRigidBody* carBody_{};
    float carHalfHeight_{0.5f};
    // Cache the original visual scale of the car so SizeUp multiplies it instead of overwriting
    threepp::Vector3 baseCarScale_{1,1,1};

    float carMass_{1200.f}, carMaxSpeed_{140.f}, carAccel_{45.f}, carBrake_{30.f}, carTurnRate_{4.5f};
    float knockCooldown_{};

    // Powerups
    class PowerupManager* powerupManager_{};

    // Suspension
    struct WheelRay { threepp::Vector3 localPos{}; float radius{0.35f}, restLength{0.35f}, compression{}; };
    WheelRay wheels_[4];
    bool wheelsInit_{};
    CarInput lastInput_{};
    float lastLongSpeed_{};

    std::function<void()> onCollision_;
    float pendingDamage_{};
    float jumpTimer_{};  // Disables ground snapping during active jump
    float worldHalfWidth_{120.0f}; // X extent of the grass plain from center
    float barrierMargin_{0.0f};    // Extra distance to push barriers beyond the grass edge
    std::vector<btRigidBody*> sensorBodies_;

    // Invisible X-edge barriers
    btRigidBody* leftBarrier_{};
    btRigidBody* rightBarrier_{};
    btCollisionShape* barrierShape_{}; // shared box shape

    static bool isObstacle(const threepp::Object3D& obj);
    void ensureStaticBody(threepp::Mesh& mesh);
    void pruneMissingStatics(const std::unordered_set<const threepp::Mesh*>& current);
    void destroyCar();
    void createCarBodyFromMesh();
    void setupWheelRaysFromBounds();
    [[nodiscard]] float heightAt(float x, float z) const;
    void handleCollisions();
    void adjustCarHeight(float dt);
    void syncCarVisuals(float dt);
    void updateSuspensionTilt(float dt);

    // Build invisible physics-only barriers at ±X to prevent leaving the map
    void ensureEdgeBarriers();
};
