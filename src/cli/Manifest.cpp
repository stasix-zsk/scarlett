#include "Manifest.h"

#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <utility>

namespace scarlett_cli {
namespace {

struct JsonValue {
    enum class Type { Null, Boolean, Number, String, Array, Object } type = Type::Null;
    size_t line = 1;
    size_t column = 1;
    bool boolean = false;
    std::string text;
    std::vector<JsonValue> array;
    std::map<std::string, JsonValue> object;
};

class JsonParser {
public:
    JsonParser(const std::string& input, const std::string& source)
        : input_(input), source_(source) {}

    bool parse(JsonValue& value, std::string& error) {
        skipWhitespace();
        if (!parseValue(value)) {
            error = error_;
            return false;
        }
        skipWhitespace();
        if (position_ != input_.size()) {
            fail("unexpected character after JSON value");
            error = error_;
            return false;
        }
        return true;
    }

    std::string location() const {
        std::ostringstream out;
        out << source_ << ":" << line_ << ":" << column_;
        return out.str();
    }

private:
    const std::string& input_;
    const std::string& source_;
    size_t position_ = 0;
    size_t line_ = 1;
    size_t column_ = 1;
    std::string error_;

    char peek() const {
        return position_ < input_.size() ? input_[position_] : '\0';
    }

    char take() {
        if (position_ >= input_.size()) return '\0';
        char ch = input_[position_++];
        if (ch == '\n') {
            ++line_;
            column_ = 1;
        } else {
            ++column_;
        }
        return ch;
    }

    void skipWhitespace() {
        while (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n') take();
    }

    bool fail(const std::string& message) {
        if (error_.empty()) error_ = location() + ": " + message;
        return false;
    }

    static void appendUtf8(std::string& out, unsigned int codepoint) {
        if (codepoint <= 0x7f) {
            out.push_back(static_cast<char>(codepoint));
        } else if (codepoint <= 0x7ff) {
            out.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
            out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        } else if (codepoint <= 0xffff) {
            out.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
            out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        } else {
            out.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
            out.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        }
    }

    bool hex4(unsigned int& value) {
        value = 0;
        for (int i = 0; i < 4; ++i) {
            char ch = take();
            value <<= 4;
            if (ch >= '0' && ch <= '9') value |= static_cast<unsigned int>(ch - '0');
            else if (ch >= 'a' && ch <= 'f') value |= static_cast<unsigned int>(ch - 'a' + 10);
            else if (ch >= 'A' && ch <= 'F') value |= static_cast<unsigned int>(ch - 'A' + 10);
            else return fail("invalid Unicode escape");
        }
        return true;
    }

    bool parseString(std::string& value) {
        if (take() != '"') return fail("expected string");
        while (position_ < input_.size()) {
            char ch = take();
            if (ch == '"') return true;
            if (static_cast<unsigned char>(ch) < 0x20)
                return fail("unescaped control character in string");
            if (ch != '\\') {
                value.push_back(ch);
                continue;
            }
            char escaped = take();
            switch (escaped) {
                case '"': value.push_back('"'); break;
                case '\\': value.push_back('\\'); break;
                case '/': value.push_back('/'); break;
                case 'b': value.push_back('\b'); break;
                case 'f': value.push_back('\f'); break;
                case 'n': value.push_back('\n'); break;
                case 'r': value.push_back('\r'); break;
                case 't': value.push_back('\t'); break;
                case 'u': {
                    unsigned int codepoint = 0;
                    if (!hex4(codepoint)) return false;
                    if (codepoint >= 0xd800 && codepoint <= 0xdbff) {
                        if (take() != '\\' || take() != 'u')
                            return fail("invalid Unicode surrogate pair");
                        unsigned int low = 0;
                        if (!hex4(low)) return false;
                        if (low < 0xdc00 || low > 0xdfff)
                            return fail("invalid Unicode surrogate pair");
                        codepoint = 0x10000 + ((codepoint - 0xd800) << 10) + (low - 0xdc00);
                    } else if (codepoint >= 0xdc00 && codepoint <= 0xdfff) {
                        return fail("invalid Unicode surrogate pair");
                    }
                    appendUtf8(value, codepoint);
                    break;
                }
                default: return fail("invalid string escape");
            }
        }
        return fail("unterminated string");
    }

    bool parseNumber(JsonValue& value) {
        size_t start = position_;
        if (peek() == '-') take();
        if (peek() == '0') {
            take();
            if (peek() >= '0' && peek() <= '9') return fail("invalid number");
        } else {
            if (peek() < '1' || peek() > '9') return fail("invalid number");
            while (peek() >= '0' && peek() <= '9') take();
        }
        if (peek() == '.') {
            take();
            if (peek() < '0' || peek() > '9') return fail("invalid number");
            while (peek() >= '0' && peek() <= '9') take();
        }
        if (peek() == 'e' || peek() == 'E') {
            take();
            if (peek() == '+' || peek() == '-') take();
            if (peek() < '0' || peek() > '9') return fail("invalid number");
            while (peek() >= '0' && peek() <= '9') take();
        }
        value.type = JsonValue::Type::Number;
        value.text = input_.substr(start, position_ - start);
        return true;
    }

    bool parseValue(JsonValue& value) {
        value.line = line_;
        value.column = column_;
        char ch = peek();
        if (ch == '"') {
            value.type = JsonValue::Type::String;
            return parseString(value.text);
        }
        if (ch == '{') return parseObject(value);
        if (ch == '[') return parseArray(value);
        if (ch == '-' || (ch >= '0' && ch <= '9')) return parseNumber(value);
        if (input_.compare(position_, 4, "true") == 0) {
            for (int i = 0; i < 4; ++i) take();
            value.type = JsonValue::Type::Boolean;
            value.boolean = true;
            return true;
        }
        if (input_.compare(position_, 5, "false") == 0) {
            for (int i = 0; i < 5; ++i) take();
            value.type = JsonValue::Type::Boolean;
            return true;
        }
        if (input_.compare(position_, 4, "null") == 0) {
            for (int i = 0; i < 4; ++i) take();
            return true;
        }
        return fail("expected a JSON value");
    }

    bool parseObject(JsonValue& value) {
        value.type = JsonValue::Type::Object;
        take();
        skipWhitespace();
        if (peek() == '}') {
            take();
            return true;
        }
        while (true) {
            if (peek() != '"') return fail("expected an object key");
            std::string key;
            if (!parseString(key)) return false;
            skipWhitespace();
            if (take() != ':') return fail("expected ':' after object key");
            skipWhitespace();
            JsonValue child;
            if (!parseValue(child)) return false;
            if (!value.object.emplace(key, std::move(child)).second)
                return fail("duplicate object key '" + key + "'");
            skipWhitespace();
            char separator = take();
            if (separator == '}') return true;
            if (separator != ',') return fail("expected ',' or '}' in object");
            skipWhitespace();
        }
    }

    bool parseArray(JsonValue& value) {
        value.type = JsonValue::Type::Array;
        take();
        skipWhitespace();
        if (peek() == ']') {
            take();
            return true;
        }
        while (true) {
            JsonValue child;
            if (!parseValue(child)) return false;
            value.array.push_back(std::move(child));
            skipWhitespace();
            char separator = take();
            if (separator == ']') return true;
            if (separator != ',') return fail("expected ',' or ']' in array");
            skipWhitespace();
        }
    }
};

bool semanticError(const std::string& source, const JsonValue& value,
                   const std::string& field, const std::string& message,
                   std::string& error) {
    std::ostringstream out;
    out << source << ":" << value.line << ":" << value.column << ": field '"
        << field << "' " << message;
    error = out.str();
    return false;
}

bool requireObject(const JsonValue& value, const std::string& source,
                   const std::string& field, std::string& error) {
    return value.type == JsonValue::Type::Object ||
           semanticError(source, value, field, "must be an object", error);
}

bool checkFields(const JsonValue& value, const std::vector<std::string>& allowed,
                 const std::string& source, const std::string& field,
                 std::string& error) {
    for (const auto& entry : value.object) {
        bool known = false;
        for (const auto& name : allowed) if (entry.first == name) known = true;
        if (!known)
            return semanticError(source, entry.second, field + "." + entry.first,
                                 "is not supported", error);
    }
    return true;
}

const JsonValue* findField(const JsonValue& object, const std::string& name) {
    auto it = object.object.find(name);
    return it == object.object.end() ? nullptr : &it->second;
}

bool requireField(const JsonValue& object, const std::string& name,
                  const std::string& source, const std::string& field,
                  const JsonValue*& value, std::string& error) {
    value = findField(object, name);
    if (value) return true;
    return semanticError(source, object, field + "." + name, "is required", error);
}

bool requireString(const JsonValue& value, const std::string& source,
                   const std::string& field, std::string& result,
                   std::string& error) {
    if (value.type != JsonValue::Type::String)
        return semanticError(source, value, field, "must be a string", error);
    if (value.text.empty())
        return semanticError(source, value, field, "must not be empty", error);
    result = value.text;
    return true;
}

bool parseUnsigned(const JsonValue& value, const std::string& source,
                   const std::string& field, uint64_t& result,
                   std::string& error) {
    if (value.type != JsonValue::Type::Number || value.text.empty() ||
        value.text[0] == '-' || value.text.find_first_of(".eE") != std::string::npos)
        return semanticError(source, value, field, "must be an unsigned integer", error);
    uint64_t parsed = 0;
    for (char digit : value.text) {
        unsigned int d = static_cast<unsigned int>(digit - '0');
        if (parsed > (std::numeric_limits<uint64_t>::max() - d) / 10)
            return semanticError(source, value, field, "is out of range", error);
        parsed = parsed * 10 + d;
    }
    result = parsed;
    return true;
}

}

bool parseManifest(const std::string& json, const std::string& source,
                   Manifest& manifest, std::string& error) {
    JsonParser parser(json, source);
    JsonValue root;
    if (!parser.parse(root, error)) return false;
    if (!requireObject(root, source, "manifest", error) ||
        !checkFields(root, {"version", "inputs", "seed", "output"},
                     source, "manifest", error))
        return false;

    const JsonValue* version = nullptr;
    const JsonValue* inputs = nullptr;
    const JsonValue* seed = nullptr;
    const JsonValue* output = nullptr;
    if (!requireField(root, "version", source, "manifest", version, error) ||
        !requireField(root, "inputs", source, "manifest", inputs, error) ||
        !requireField(root, "seed", source, "manifest", seed, error) ||
        !requireField(root, "output", source, "manifest", output, error))
        return false;
    uint64_t versionNumber = 0;
    if (!parseUnsigned(*version, source, "version", versionNumber, error)) return false;
    if (versionNumber != 1)
        return semanticError(source, *version, "version", "must be 1", error);

    if (inputs->type != JsonValue::Type::Array)
        return semanticError(source, *inputs, "inputs", "must be an array", error);
    if (inputs->array.empty())
        return semanticError(source, *inputs, "inputs", "must contain at least one input", error);
    Manifest parsed;
    for (size_t i = 0; i < inputs->array.size(); ++i) {
        const JsonValue& input = inputs->array[i];
        std::string field = "inputs[" + std::to_string(i) + "]";
        if (!requireObject(input, source, field, error) ||
            !checkFields(input, {"path", "protect"}, source, field, error))
            return false;
        const JsonValue* path = nullptr;
        if (!requireField(input, "path", source, field, path, error)) return false;
        ManifestInput parsedInput;
        if (!requireString(*path, source, field + ".path", parsedInput.path, error)) return false;
        if (const JsonValue* protect = findField(input, "protect")) {
            if (protect->type != JsonValue::Type::Array)
                return semanticError(source, *protect, field + ".protect", "must be an array", error);
            for (size_t j = 0; j < protect->array.size(); ++j) {
                std::string name;
                if (!requireString(protect->array[j], source,
                                   field + ".protect[" + std::to_string(j) + "]",
                                   name, error))
                    return false;
                for (const auto& previous : parsedInput.protect) {
                    if (previous == name)
                        return semanticError(source, protect->array[j],
                                             field + ".protect", "contains a duplicate function", error);
                }
                parsedInput.protect.push_back(std::move(name));
            }
        }
        parsed.inputs.push_back(std::move(parsedInput));
    }

    if (!requireObject(*seed, source, "seed", error) ||
        !checkFields(*seed, {"mode", "value"}, source, "seed", error))
        return false;
    const JsonValue* mode = nullptr;
    if (!requireField(*seed, "mode", source, "seed", mode, error)) return false;
    std::string seedMode;
    if (!requireString(*mode, source, "seed.mode", seedMode, error)) return false;
    if (seedMode == "random") {
        if (findField(*seed, "value"))
            return semanticError(source, *findField(*seed, "value"), "seed.value",
                                 "is not allowed when seed.mode is 'random'", error);
        parsed.randomSeed = true;
    } else if (seedMode == "fixed") {
        const JsonValue* value = nullptr;
        if (!requireField(*seed, "value", source, "seed", value, error) ||
            !parseUnsigned(*value, source, "seed.value", parsed.seed, error))
            return false;
        parsed.randomSeed = false;
    } else {
        return semanticError(source, *mode, "seed.mode", "must be 'random' or 'fixed'", error);
    }

    if (!requireObject(*output, source, "output", error) ||
        !checkFields(*output, {"directory"}, source, "output", error))
        return false;
    const JsonValue* directory = nullptr;
    if (!requireField(*output, "directory", source, "output", directory, error) ||
        !requireString(*directory, source, "output.directory", parsed.outputDirectory, error))
        return false;

    manifest = std::move(parsed);
    error.clear();
    return true;
}

bool loadManifest(const std::string& path, Manifest& manifest, std::string& error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = path + ": unable to open manifest";
        return false;
    }
    std::ostringstream contents;
    contents << file.rdbuf();
    if (file.bad()) {
        error = path + ": unable to read manifest";
        return false;
    }
    if (!parseManifest(contents.str(), path, manifest, error)) return false;
    const std::filesystem::path manifestDirectory =
        std::filesystem::absolute(std::filesystem::path(path)).parent_path();
    for (auto& input : manifest.inputs) {
        std::filesystem::path inputPath(input.path);
        if (inputPath.is_relative()) inputPath = manifestDirectory / inputPath;
        input.path = inputPath.lexically_normal().string();
    }
    std::filesystem::path outputPath(manifest.outputDirectory);
    if (outputPath.is_relative()) outputPath = manifestDirectory / outputPath;
    manifest.outputDirectory = outputPath.lexically_normal().string();
    return true;
}

}
