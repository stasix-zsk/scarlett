#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace scarlett_cli {

struct ManifestInput {
    std::string path;
    std::vector<std::string> protect;
};

struct Manifest {
    std::vector<ManifestInput> inputs;
    bool randomSeed = true;
    uint64_t seed = 0;
    std::string outputDirectory;
};

bool parseManifest(const std::string& json, const std::string& source,
                   Manifest& manifest, std::string& error);
bool loadManifest(const std::string& path, Manifest& manifest, std::string& error);

}
