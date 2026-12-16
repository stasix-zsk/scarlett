#pragma once
// Types.h: ValueType (int/bool/void) oraz typeName - zamiana typu na
// tekstowa nazwe (do generowania .protected.cpp i metadanych).
// Brak petli w tym pliku.
#include <string>

namespace scarlett {

enum class ValueType { Int, Bool, Void, Str, Char, Arr };

inline std::string typeName(ValueType t) {
    if (t == ValueType::Int) return "int";
    if (t == ValueType::Bool) return "bool";
    if (t == ValueType::Str) return "string";
    if (t == ValueType::Char) return "char";
    if (t == ValueType::Arr) return "int[]";   // tablica liczb calkowitych (tylko lokalna w funkcji chronionej)
    return "void";
}
}
