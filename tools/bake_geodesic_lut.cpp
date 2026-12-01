#include "assets/AssetPaths.hpp"
#include "spacetime/GeodesicLut.hpp"
#include "spacetime/StarfieldCubemap.hpp"

#include <filesystem>
#include <iostream>
#include <string_view>

int main(int argc, char** argv)
{
    const bool lut_only =
        argc == 3 && std::string_view{argv[2]} == "--lut-only";
    if (argc > 3 || (argc == 3 && !lut_only)) {
        std::cerr
            << "Usage: bake_geodesic_lut [output-directory [--lut-only]]\n";
        return 1;
    }
    const auto output_dir = argc > 1 ? std::filesystem::path{argv[1]}
                                     : lg::assets::data_path("spacetime");
    std::filesystem::create_directories(output_dir);

    const auto lut = lg::spacetime::bake_schwarzschild_geodesic_lut(
        lg::spacetime::GeodesicLutMetadata{
            .impact_samples = 96U,
            .distance_samples = 48U,
            .min_impact = 0.0,
            .max_impact = 32.0,
            .min_distance = 12.0,
            .max_distance = 64.0,
            .integration_step = 0.002,
            .max_steps = 20000U,
        });
    const auto lut_path = output_dir / "showcase_geodesic_lut.txt";
    lg::spacetime::write_geodesic_lut(lut, lut_path);
    std::cout << "Wrote " << lut_path.string() << '\n';

    if (!lut_only) {
        const auto sky = lg::spacetime::bake_starfield_cubemap(
            lg::spacetime::StarfieldCubemapMetadata{
                .face_size = 128U,
                .seed = 104729U,
                .exposure = 1.35F,
            });
        const auto sky_path = output_dir / "showcase_starfield_cubemap.txt";
        lg::spacetime::write_starfield_cubemap(sky, sky_path);
        std::cout << "Wrote " << sky_path.string() << '\n';
    }
    return 0;
}
