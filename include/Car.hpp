#pragma once
#include <cmath>

struct CarInput {
    bool forward{false};
    bool backward{false};
    bool left{false};
    bool right{false};
};

class Car {
public:
    // --- Tilstand ---
    float x{0.f};      // posisjon på x-aksen
    float z{0.f};      // posisjon på z-aksen
    float yaw{0.f};    // rotasjon i radianer (rundt Y-aksen)
    float speed{0.f};  // nåværende hastighet

    // --- Parametre ---
    float maxSpeed{12.f};   // maks hastighet (m/s)
    float accel{18.f};      // akselerasjon (m/s^2)
    float brake{24.f};      // bremsing (m/s^2)
    float friction{4.f};    // hvor raskt bilen bremser naturlig
    float turnRate{2.f};    // hvor raskt bilen svinger (rad/s)

    // --- Funksjoner ---
    void update(const CarInput& input, float dt);
    void reset();
};
