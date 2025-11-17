// Bilsimulator - 3D Driving Game
//
// A physics-based driving simulator featuring:
//   - Realistic car physics with Bullet Physics
//   - Procedurally generated infinite terrain
//   - Multiple camera modes
//   - Dynamic lighting and shadows
//
// Controls:
//   W/S - Accelerate/Brake
//   A/D - Turn Left/Right
//   Q   - Cycle Camera Mode
//   R   - Reset Car
//
// Press ESC to exit

#include "App.hpp"
#include <iostream>

using namespace threepp;

int main() {
    try {
        std::cout << "=================================\n";
        std::cout << "    Bilsimulator - Drive Free!   \n";
        std::cout << "=================================\n\n";

        // Initialize and run application
        App app;
        app.run();

        std::cout << "\nThanks for playing!\n";
        return 0;

    } catch (const std::exception& e) {
        std::cerr << "\n[FATAL ERROR] " << e.what() << std::endl;
        std::cerr << "Application crashed. Please check the error above.\n";
        return 1;

    } catch (...) {
        std::cerr << "\n[FATAL ERROR] Unknown exception occurred\n";
        std::cerr << "Application crashed with unhandled exception.\n";
        return 2;
    }
}
