// main.cpp: narzedzie CLI "scarlett" - wczytuje plik .cpp, parsuje go,
// oznacza wskazane funkcje jako chronione, tlumaczy je AST->IR->bajtkod,
// szyfruje i zapisuje .scarlett/.protected.cpp/.meta w katalogu wyjsciowym.
#include "Manifest.h"
#include "scarlett/Parser.h"
#include "scarlett/Lower.h"
#include "scarlett/Backend.h"
#include "scarlett/Codec.h"
#include "scarlett/VM.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <random>
#include <map>
#include <set>
#include <limits>

namespace fs = std::filesystem;

static bool readFile(const std::string& path, std::string& content) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf();
    if (f.bad()) return false;
    content = ss.str();
    return true;
}

static bool writeFile(const std::string& path, const std::string& content) {
    std::ofstream f(path, std::ios::binary);
    f << content;
    return static_cast<bool>(f);
}

static std::vector<std::string> split(const std::string& s, char d) {
    std::vector<std::string> out;
    std::string cur;
    // petla rozbija napis na fragmenty wzgledem separatora d
    for (char c : s) {
        if (c == d) { if (!cur.empty()) out.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

static std::string typeStr(scarlett::ValueType t) {
    using scarlett::ValueType;
    if (t == ValueType::Int) return "int";
    if (t == ValueType::Bool) return "bool";
    if (t == ValueType::Str) return "std::string";
    if (t == ValueType::Char) return "char";
    return "void";
}

static bool parseSeed(const std::string& value, uint64_t& seed) {
    if (value.empty()) return false;
    uint64_t parsed = 0;
    for (char ch : value) {
        if (ch < '0' || ch > '9') return false;
        uint64_t digit = static_cast<uint64_t>(ch - '0');
        if (parsed > (std::numeric_limits<uint64_t>::max() - digit) / 10) return false;
        parsed = parsed * 10 + digit;
    }
    seed = parsed;
    return true;
}

int main(int argc, char** argv) {
    std::string manifestPath, cliInput, cliOutdir, cliProtect, cliSeedText;
    bool hasInput = false, hasOutdir = false, hasProtect = false, hasSeed = false;
    auto optionValue = [&](int& index, const std::string& option, std::string& value) {
        if (index + 1 >= argc) {
            std::cerr << "error: " << option << " requires a value\n";
            return false;
        }
        value = argv[++index];
        return true;
    };
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--manifest") {
            if (!optionValue(i, a, manifestPath)) return 1;
            if (manifestPath.empty()) {
                std::cerr << "error: --manifest requires a non-empty path\n";
                return 1;
            }
        } else if (a == "--input" || a == "-i") {
            if (!optionValue(i, a, cliInput)) return 1;
            hasInput = true;
        } else if (a == "--outdir" || a == "-o") {
            if (!optionValue(i, a, cliOutdir)) return 1;
            hasOutdir = true;
        } else if (a == "--protect" || a == "-p") {
            if (!optionValue(i, a, cliProtect)) return 1;
            hasProtect = true;
        } else if (a == "--seed") {
            if (!optionValue(i, a, cliSeedText)) return 1;
            hasSeed = true;
        } else if (a == "--help" || a == "-h") {
            std::cout << "usage: scarlett --manifest project.json [--input file.cpp] "
                         "[--protect f1,f2] [--outdir directory] [--seed N]\n"
                         "   or: scarlett --input file.cpp [--protect f1,f2] "
                         "[--outdir directory] [--seed N]\n";
            return 0;
        } else {
            std::cerr << "error: unknown option '" << a << "'\n";
            return 1;
        }
    }
    if ((!manifestPath.empty() && manifestPath.find_first_not_of(" \t\r\n") == std::string::npos) ||
        (hasInput && cliInput.find_first_not_of(" \t\r\n") == std::string::npos) ||
        (hasOutdir && cliOutdir.find_first_not_of(" \t\r\n") == std::string::npos)) {
        std::cerr << "error: manifest, input, and output directory values must not be empty\n";
        return 1;
    }

    scarlett_cli::Manifest manifest;
    std::vector<scarlett_cli::ManifestInput> inputs;
    std::string outdir = ".";
    bool randomSeed = true;
    uint64_t seed = 0;
    if (!manifestPath.empty()) {
        std::string error;
        if (!scarlett_cli::loadManifest(manifestPath, manifest, error)) {
            std::cerr << "error: " << error << "\n";
            return 1;
        }
        inputs = manifest.inputs;
        outdir = manifest.outputDirectory;
        randomSeed = manifest.randomSeed;
        seed = manifest.seed;
    } else {
        outdir = hasOutdir ? cliOutdir : ".";
        if (!hasInput) {
            std::cerr << "error: provide --manifest or --input\n";
            return 1;
        }
        inputs.push_back({cliInput, {}});
    }

    if (hasInput) {
        inputs.clear();
        inputs.push_back({cliInput, {}});
    }
    if (hasOutdir) outdir = cliOutdir;
    if (hasProtect) {
        std::vector<std::string> protectNames = split(cliProtect, ',');
        for (auto& input : inputs) input.protect = protectNames;
    }
    if (hasSeed) {
        if (!parseSeed(cliSeedText, seed)) {
            std::cerr << "error: --seed must be an unsigned integer in the range 0.."
                      << std::numeric_limits<uint64_t>::max() << "\n";
            return 1;
        }
        randomSeed = false;
    }
    if (inputs.empty()) {
        std::cerr << "error: manifest must contain at least one input\n";
        return 1;
    }
    std::set<std::string> outputNames;
    for (const auto& input : inputs) {
        std::string base = fs::path(input.path).stem().string();
        if (!outputNames.insert(base).second) {
            std::cerr << "error: multiple inputs would write output files named '"
                      << base << "'\n";
            return 1;
        }
    }
    if (randomSeed) {
        std::random_device rd;
        seed = ((uint64_t)rd() << 32) | rd();
    }
    std::error_code outputError;
    fs::create_directories(outdir, outputError);
    if (outputError) {
        std::cerr << "error: unable to create output directory '" << outdir
                  << "': " << outputError.message() << "\n";
        return 1;
    }

    for (const auto& job : inputs) {
    const std::string& input = job.path;
    std::string src;
    if (!readFile(input, src)) {
        std::cerr << "error: unable to read input file '" << input << "'\n";
        return 1;
    }
    scarlett::Parser parser(src);
    scarlett::Program prog = parser.parse();
    if (!parser.error().empty()) {
        std::cerr << "parse error in '" << input << "': " << parser.error() << "\n";
        return 1;
    }

    for (const auto& protectedName : job.protect) {
        auto found = std::find_if(prog.functions.begin(), prog.functions.end(),
                                  [&](const scarlett::Function& function) {
                                      return function.name == protectedName;
                                  });
        if (found == prog.functions.end()) {
            std::cerr << "error: protected function '" << protectedName
                      << "' was not found in input '" << input << "'\n";
            return 1;
        }
    }
    // petla oznacza funkcje wymienione w --protect jako chronione
    for (auto& f : prog.functions) {
        if (std::find(job.protect.begin(), job.protect.end(), f.name) != job.protect.end())
            f.protect = true;
    }

    std::mt19937 rng((uint32_t)seed);
    auto randIdent = [&]() {
        static const char* pool[] = {"a","b","x","y","z","w","t","u","v","r","s","n","m","p","q","wyn","tmp","val","res","lic","idx","obr","prc","fnc"};
        std::string r = pool[rng() % (sizeof(pool)/sizeof(pool[0]))];
        r += std::to_string(rng() % 1000);
        return r;
    };
    std::map<std::string,std::string> aliases;
    // petla losuje unikalny alias (ukryta nazwe w VM) dla kazdej chronionej funkcji
    for (auto& f : prog.functions) {
        if (!f.protect) continue;
        std::string alias = "f" + std::to_string(rng() % 10000);
        while (aliases.count(alias)) alias = "f" + std::to_string(rng() % 10000); // szuka nazwy jeszcze nie uzytej
        f.vmName = alias;
        aliases[f.name] = alias;
    }

    scarlett::IRModule ir = scarlett::lowerProgram(prog, aliases);
    if (!ir.error.empty()) {
        std::cerr << "translation error in '" << input << "': " << ir.error << "\n";
        return 1;
    }
    scarlett::VMModule vm = scarlett::lowerToVM(ir);
    scarlett::EncodeResult enc = scarlett::encodeModule(vm, seed);

    std::string base = fs::path(input).stem().string();

    {
        std::ofstream f(outdir + "/" + base + ".scarlett", std::ios::binary);
        f.write((const char*)enc.bytes.data(), (std::streamsize)enc.bytes.size());
        if (!f) {
            std::cerr << "error: unable to write output file '" << outdir << "/"
                      << base << ".scarlett'\n";
            return 1;
        }
    }

    std::ostringstream cpp;
    cpp << "#include \"scarlett/Runtime.h\"\n";
    cpp << "#include <cstddef>\n";
    cpp << "#include <cstdlib>\n";
    cpp << "#include <string>\n\n";

    std::string blobVar = randIdent();
    cpp << "static const unsigned char " << blobVar << "[] = {\n";
    // petla zapisuje zaszyfrowane bajty bloku jako literaly hex, 12 na linie
    for (size_t i = 0; i < enc.bytes.size(); ++i) {
        if (i % 12 == 0) cpp << "    ";
        cpp << "0x" << std::hex << (int)enc.bytes[i] << std::dec;
        if (i + 1 < enc.bytes.size()) cpp << ",";
        if (i % 12 == 11) cpp << "\n";
    }
    cpp << "\n};\n\n";

    // zachowujemy fragment pliku przed pierwsza funkcja (np. include'y)
    cpp << src.substr(0, parser.firstFunctionPos());

    // petla generuje kod kazdej funkcji: trampoline dla chronionych, oryginal dla reszty
    for (auto& f : prog.functions) {
        if (f.protect) {
            // czy sygnatura dotyka napisow? decyduje o wyborze ABI
            using scarlett::ValueType;
            bool sigHasStr = (f.retType == ValueType::Str);
            for (auto& pr : f.params) if (pr.type == ValueType::Str) sigHasStr = true;

            // chroniona funkcja: trampolina wywoluje scarlett_call_blob, oryginalne cialo znika
            cpp << typeStr(f.retType) << " " << f.name << "(";
            // petla zapisuje liste parametrow w sygnaturze trampoliny
            for (size_t p = 0; p < f.params.size(); ++p) {
                if (p) cpp << ", ";
                cpp << typeStr(f.params[p].type) << " " << f.params[p].name;
            }
            cpp << ") {\n";
            std::string vOk = randIdent();
            std::string vRes = randIdent();
            std::string callName = f.vmName.empty() ? f.name : f.vmName;

            if (!sigHasStr) {
                // sygnatura wylacznie int/bool/void: stare ABI (long long)
                std::string vArgs = randIdent();
                cpp << "    long long " << vArgs << "[] = {";
                for (size_t p = 0; p < f.params.size(); ++p) { if (p) cpp << ","; cpp << f.params[p].name; }
                if (f.params.empty()) cpp << "0";
                cpp << "};\n";
                cpp << "    int " << vOk << " = 1;\n";
                if (f.retType == ValueType::Void) {
                    cpp << "    (void)scarlett::scarlett_call_blob(" << blobVar << ", sizeof(" << blobVar << "), \"" << callName << "\", " << vArgs << ", " << f.params.size() << ", &" << vOk << ");\n";
                    cpp << "    if (!" << vOk << ") std::abort();\n";
                    cpp << "}\n\n";
                } else {
                    cpp << "    long long " << vRes << " = scarlett::scarlett_call_blob(" << blobVar << ", sizeof(" << blobVar << "), \"" << callName << "\", " << vArgs << ", " << f.params.size() << ", &" << vOk << ");\n";
                    cpp << "    if (!" << vOk << ") std::abort();\n";
                    cpp << "    return (" << typeStr(f.retType) << ")" << vRes << ";\n";
                    cpp << "}\n\n";
                }
            } else {
                // sygnatura zawiera string: ABI przekazujace rownolegle tablice ints[]/strs[]
                std::string vInts = randIdent();
                std::string vStrs = randIdent();
                cpp << "    long long " << vInts << "[] = {";
                for (size_t p = 0; p < f.params.size(); ++p) {
                    if (p) cpp << ",";
                    cpp << (f.params[p].type == ValueType::Str ? std::string("0") : f.params[p].name);
                }
                if (f.params.empty()) cpp << "0";
                cpp << "};\n";
                cpp << "    const char* " << vStrs << "[] = {";
                for (size_t p = 0; p < f.params.size(); ++p) {
                    if (p) cpp << ",";
                    cpp << (f.params[p].type == ValueType::Str ? (f.params[p].name + ".c_str()") : std::string("nullptr"));
                }
                if (f.params.empty()) cpp << "nullptr";
                cpp << "};\n";
                cpp << "    int " << vOk << " = 1;\n";
                if (f.retType == ValueType::Str) {
                    cpp << "    std::string " << vRes << " = scarlett::scarlett_call_blob_str(" << blobVar << ", sizeof(" << blobVar << "), \"" << callName << "\", " << vInts << ", " << vStrs << ", " << f.params.size() << ", &" << vOk << ");\n";
                    cpp << "    if (!" << vOk << ") std::abort();\n";
                    cpp << "    return " << vRes << ";\n";
                    cpp << "}\n\n";
                } else if (f.retType == ValueType::Void) {
                    cpp << "    (void)scarlett::scarlett_call_blob(" << blobVar << ", sizeof(" << blobVar << "), \"" << callName << "\", " << vInts << ", " << vStrs << ", " << f.params.size() << ", &" << vOk << ");\n";
                    cpp << "    if (!" << vOk << ") std::abort();\n";
                    cpp << "}\n\n";
                } else {
                    cpp << "    long long " << vRes << " = scarlett::scarlett_call_blob(" << blobVar << ", sizeof(" << blobVar << "), \"" << callName << "\", " << vInts << ", " << vStrs << ", " << f.params.size() << ", &" << vOk << ");\n";
                    cpp << "    if (!" << vOk << ") std::abort();\n";
                    cpp << "    return (" << typeStr(f.retType) << ")" << vRes << ";\n";
                    cpp << "}\n\n";
                }
            }
        } else {
            // niechroniona funkcja: przepisywana bez zmian, tak jak w zrodle
            cpp << src.substr(f.sourceStart, f.sourceEnd - f.sourceStart) << "\n\n";
        }
    }

    size_t lastEnd = 0;
    // petla znajduje koniec ostatniej sparsowanej funkcji w oryginalnym zrodle
    for (auto& f : prog.functions) if (f.sourceEnd > lastEnd) lastEnd = f.sourceEnd;
    if (lastEnd < src.size()) cpp << src.substr(lastEnd);

    if (!writeFile(outdir + "/" + base + ".protected.cpp", cpp.str())) {
        std::cerr << "error: unable to write output file '" << outdir << "/"
                  << base << ".protected.cpp'\n";
        return 1;
    }

    std::ostringstream meta;
    meta << "{\n";
    meta << "  \"seed\": " << seed << ",\n";
    meta << "  \"constKey\": " << enc.constKey << ",\n";
    meta << "  \"blockKey\": " << enc.blockKey << ",\n";
    meta << "  \"functions\": [\n";
    // petla zapisuje liste funkcji z metadanych (nazwa + czy chroniona) do JSON-a
    for (size_t i = 0; i < prog.functions.size(); ++i) {
        meta << "    { \"name\": \"" << prog.functions[i].name << "\", \"protected\": " << (prog.functions[i].protect ? "true" : "false") << " }";
        if (i + 1 < prog.functions.size()) meta << ",";
        meta << "\n";
    }
    meta << "  ]\n";
    meta << "}\n";
    if (!writeFile(outdir + "/" + base + ".meta", meta.str())) {
        std::cerr << "error: unable to write output file '" << outdir << "/"
                  << base << ".meta'\n";
        return 1;
    }

    std::cout << "Generated: " << base << ".protected.cpp, .scarlett, .meta in " << outdir << "\n";
    }
    return 0;
}
