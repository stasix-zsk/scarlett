#include "Manifest.h"

#include <iostream>
#include <string>

static int failures = 0;

static void check(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << "\n";
    }
}

static bool expectInvalid(const std::string& json, const std::string& expected) {
    scarlett_cli::Manifest manifest;
    std::string error;
    bool valid = scarlett_cli::parseManifest(json, "project.json", manifest, error);
    check(!valid, "invalid manifest should be rejected");
    if (!valid) {
        check(error.find(expected) != std::string::npos,
              "expected diagnostic to contain '" + expected + "', got '" + error + "'");
    }
    return !valid;
}

int main() {
    const std::string valid = R"({
  "version": 1,
  "inputs": [
    { "path": "src/main.cpp", "protect": ["calculate", "format"] },
    { "path": "src/other.cpp" }
  ],
  "seed": { "mode": "fixed", "value": 0 },
  "output": { "directory": "generated" }
})";
    scarlett_cli::Manifest manifest;
    std::string error;
    check(scarlett_cli::parseManifest(valid, "project.json", manifest, error),
          "valid multi-input manifest should parse: " + error);
    check(manifest.inputs.size() == 2, "both manifest inputs are retained");
    if (manifest.inputs.size() == 2) {
        check(manifest.inputs[0].path == "src/main.cpp", "input path is retained");
        check(manifest.inputs[0].protect.size() == 2, "protected function list is retained");
        check(manifest.inputs[1].protect.empty(), "protected functions default to empty");
    }
    check(!manifest.randomSeed && manifest.seed == 0, "fixed zero seed is supported");
    check(manifest.outputDirectory == "generated", "output directory is retained");

    const std::string random = R"({"version":1,"inputs":[{"path":"a.cpp"}],"seed":{"mode":"random"},"output":{"directory":"out"}})";
    check(scarlett_cli::parseManifest(random, "project.json", manifest, error),
          "random seed policy should parse: " + error);
    check(manifest.randomSeed, "random seed policy is retained");

    expectInvalid(R"({"version":2,"inputs":[{"path":"a.cpp"}],"seed":{"mode":"random"},"output":{"directory":"out"}})",
                  "version");
    expectInvalid(R"({"version":1,"inputs":[],"seed":{"mode":"random"},"output":{"directory":"out"}})",
                  "inputs");
    expectInvalid("{\n  \"version\": 1,\n  \"inputs\": [{\"path\": 7}],\n  \"seed\": {\"mode\":\"random\"},\n  \"output\": {\"directory\":\"out\"}\n}",
                  "project.json:3:");
    expectInvalid(R"({"version":1,"inputs":[{"path":"a.cpp"}],"seed":{"mode":"fixed"},"output":{"directory":"out"}})",
                  "seed.value");
    expectInvalid(R"({"version":1,"inputs":[{"path":"a.cpp"}],"seed":{"mode":"random","value":2},"output":{"directory":"out"}})",
                  "seed.value");
    expectInvalid(R"({"version":1,"inputs":[{"path":"a.cpp"}],"seed":{"mode":"fixed","value":18446744073709551616},"output":{"directory":"out"}})",
                  "out of range");
    expectInvalid(R"({"version":1,"inputs":[{"path":"a.cpp","unknown":true}],"seed":{"mode":"random"},"output":{"directory":"out"}})",
                  "inputs[0].unknown");
    expectInvalid(R"({"version":1,"version":1,"inputs":[{"path":"a.cpp"}],"seed":{"mode":"random"},"output":{"directory":"out"}})",
                  "duplicate object key");
    expectInvalid(R"({"version":1,"inputs":[{"path":"a.cpp"}],"seed":{"mode":"random"},"output":{"directory":"out"}} trailing)",
                  "unexpected character");
    expectInvalid(R"({"version":1,"inputs":[{"path":"a.cpp"}],"seed":{"mode":"random"}})",
                  "output");
    expectInvalid(R"({"version":1,"inputs":[{"path":"a.cpp","protect":["f","f"]}],"seed":{"mode":"random"},"output":{"directory":"out"}})",
                  "duplicate function");

    if (failures) {
        std::cerr << failures << " manifest test(s) failed\n";
        return 1;
    }
    std::cout << "Manifest tests passed\n";
    return 0;
}
