#pragma once

#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <threepp/threepp.hpp>
#include "Car.hpp"
#include "scene/Environment.hpp"
#include <btBulletDynamicsCommon.h>

// PhysicsWorld: manages Bullet world, car body, obstacles & simple arcade driving.
class PhysicsWorld {
public:
    explicit PhysicsWorld(std::shared_ptr<threepp::Scene> scene, const EnvironmentConfig& cfg);
    ~PhysicsWorld();

    void updateIndex();                // refresh static obstacle bodies
    void setCarMesh(const std::shared_ptr<threepp::Group>& carMesh);
    void resetCar();                   // place car at origin, zero velocity
    void applyInput(const CarInput& input, float dt); // throttle / brake / steering
    void step(float dt);               // advance simulation & sync visuals

    void setPowerupManager(class PowerupManager* powerupMgr) { powerupManager_ = powerupMgr; }
    void applyJumpForce(float force);  // upward impulse
    void setCollisionCallback(std::function<void()> cb) { onCollision_ = std::move(cb); }
    [[nodiscard]] bool getCarTransform(btTransform& out) const; // fetch rigid body transform

    // Simple raycast: returns true if hit, and outputs hit point & fraction [0..1]
    bool raycast(const btVector3& from, const btVector3& to, btVector3& hitPoint, float& fraction) const;

    // Sensor colliders management
    void addSensorBody(btRigidBody* body);
    void removeSensorBody(btRigidBody* body);

    // Raycast straight down from position; returns hit user index or -1 if none
    int raycastDownTag(const btVector3& origin, float maxDist) const;

private:
    std::shared_ptr<threepp::Scene> scene_;
    EnvironmentConfig cfg_{};

    // Bullet core
    btDefaultCollisionConfiguration* collisionCfg_{}; btCollisionDispatcher* dispatcher_{}; btBroadphaseInterface* broadphase_{}; btSequentialImpulseConstraintSolver* solver_{}; btDiscreteDynamicsWorld* world_{};

    // Ground plane
    btCollisionShape* groundShape_{}; btRigidBody* groundBody_{};

    // Static obstacles (by Mesh address)
    struct StaticEntry { const threepp::Mesh* mesh{}; btCollisionShape* shape{}; btRigidBody* body{}; };
    std::unordered_map<const threepp::Mesh*, StaticEntry> statics_;

    // Car
    std::shared_ptr<threepp::Group> carMesh_{}; btCollisionShape* carShape_{}; btRigidBody* carBody_{}; float carHalfHeight_{0.5f};
    float carMass_{1200.f}; float carMaxSpeed_{100.f}; float carAccel_{50.f}; float carBrake_{30.f}; float carTurnRate_{3.f};
    float knockCooldown_{0.f};

    // Powerups
    class PowerupManager* powerupManager_{nullptr};

    // Suspension (visual only)
    struct WheelRay { threepp::Vector3 localPos{0,0,0}; float radius{0.35f}; float restLength{0.35f}; float compression{0.f}; };
    WheelRay wheels_[4]{}; bool wheelsInit_{false};
    CarInput lastInput_{}; float lastLongSpeed_{0.f};

    std::function<void()> onCollision_{};

    // Helpers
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

    std::vector<btRigidBody*> sensorBodies_{};
};
