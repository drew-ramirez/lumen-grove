#include "spacetime/TovSolver.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv)
{
    const std::filesystem::path output =
        argc > 1 ? std::filesystem::path{argv[1]} : "tov_profile.txt";
    const auto profile =
        lg::spacetime::solve_tov_profile(lg::spacetime::TovSettings{});
    lg::spacetime::write_tov_profile(profile, output);
    std::cout << "Wrote " << output.string() << " with "
              << profile.samples.size() << " samples\n";
    return 0;
}
