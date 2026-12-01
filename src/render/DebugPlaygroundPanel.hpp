#pragma once

#include "compute/ComputeImage.hpp"
#include "compute/ParticleSim.hpp"
#include "compute/SimulationControls.hpp"

#include <volk.h>

namespace lg::render {

void build_playground_panel(bool& open,
                            compute::ComputeImageSettings& compute_image,
                            compute::ParticleSimSettings& particles,
                            compute::SimulationControls& simulation,
                            VkDescriptorSet image_preview);

} // namespace lg::render
