#pragma once
#include "threepp/threepp.hpp"

std::shared_ptr<threepp::Group> createLights();
void updateSunLight(std::shared_ptr<threepp::Group>& lights, const threepp::Vector3& carPos);

