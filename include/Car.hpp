#pragma once

// CarInput
// --------
// Digital input state for car controls.
//
// Used to communicate player input from InputHandler through App to PhysicsWorld.
// All inputs are binary (pressed/released) for arcade-style driving.
//
// Controls:
//   - forward:  Accelerate (W key)
//   - backward: Brake/Reverse (S key)
//   - left:     Turn left (A key)
//   - right:    Turn right (D key)
//   - drift:    Drift/Handbrake (Shift or X)
struct CarInput {
    bool forward{false};
    bool backward{false};
    bool left{false};
    bool right{false};
    bool drift{false};
};
