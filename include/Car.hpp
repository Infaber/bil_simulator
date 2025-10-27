#pragma once

// CarInput
// ---------
// Simple digital input state for the car controller.
// The App toggles these on key press/release; PhysicsWorld consumes them.
struct CarInput {
    bool forward{false};
    bool backward{false};
    bool left{false};
    bool right{false};
};
