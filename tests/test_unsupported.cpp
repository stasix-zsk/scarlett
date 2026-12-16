// test_unsupported.cpp: testy negatywne granicy podzbioru. Sprawdzaja, ze
// konstrukcje spoza obslugiwanego podzbioru sa odrzucane czytelnym bledem
// (parser / lowering / runtime), a nie po cichu blednie kompilowane.
#include "scarlett/Parser.h"
#include "scarlett/Lower.h"
#include "scarlett/Backend.h"
#include "scarlett/Codec.h"
#include "scarlett/Runtime.h"
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

static int gFailures = 0;
static int gChecks = 0;

static void fail(const std::string& msg) {
    ++gFailures;
    std::cerr << "FAIL: " << msg << "\n";
}

static void expectParseError(const std::string& label, const std::string& src) {
    ++gChecks;
    scarlett::Parser p(src);
    p.parse();
    if (p.error().empty()) fail("expected parse error: " + label);
}

static void expectLowerError(const std::string& label, const std::string& src,
                             const std::string& needle) {
    ++gChecks;
    scarlett::Parser p(src);
    scarlett::Program prog = p.parse();
    if (!p.error().empty()) {
        fail("unexpected parse error for " + label + ": " + p.error());
        return;
    }
    scarlett::IRModule ir = scarlett::lowerProgram(prog);
    if (ir.error.empty()) {
        fail("expected lowering error for " + label);
        return;
    }
    if (!needle.empty() && ir.error.find(needle) == std::string::npos) {
        fail("wrong lowering error for " + label + ": got '" + ir.error +
             "', expected to contain '" + needle + "'");
    }
}

static scarlett::VMModule compileDecoded(const std::string& src) {
    scarlett::Parser p(src);
    scarlett::Program prog = p.parse();
    if (!p.error().empty()) {
        std::cerr << "compile parse error: " << p.error() << "\n";
        std::exit(2);
    }
    scarlett::IRModule ir = scarlett::lowerProgram(prog);
    if (!ir.error.empty()) {
        std::cerr << "compile lower error: " << ir.error << "\n";
        std::exit(3);
    }
    scarlett::VMModule vm = scarlett::lowerToVM(ir);
    scarlett::EncodeResult enc = scarlett::encodeModule(vm, 31337);
    std::string err; bool ok = false;
    scarlett::VMModule dec = scarlett::decodeModule(enc.bytes, err, &ok);
    if (!err.empty() || !ok) {
        std::cerr << "compile decode error: " << err << "\n";
        std::exit(4);
    }
    return dec;
}

int main() {
    // 0) kontrola pozytywna: poprawny program parsuje sie i tlumaczy bez bledu
    {
        ++gChecks;
        scarlett::Parser p("[[vm_protect]] int ok(int n) { return (n + 1) * 2; }");
        scarlett::Program prog = p.parse();
        if (!p.error().empty()) { fail("valid program parse: " + p.error()); }
        else if (!scarlett::lowerProgram(prog).error.empty()) fail("valid program lowering");
    }

    // 1) bledy parsera: konstrukcje skladniowe spoza podzbioru
    auto body = [](const std::string& b) {
        return "[[vm_protect]] int f() {\n" + b + "\n}\n";
    };
    // uwaga: "int a[N]" to teraz obslugiwana funkcjonalnosc (tablice int) - zob. scarlett_array_tests
    expectParseError("pointer declaration", body("int* p; return 0;"));
    expectParseError("reference declaration", body("int x = 1; int& r = x; return r;"));
    expectParseError("float literal", body("return 1.5;"));
    expectParseError("postfix increment", body("int i = 0; i++; return i;"));
    expectParseError("prefix increment", body("int i = 0; ++i; return i;"));
    expectParseError("const local", body("const int x = 1; return x;"));
    expectParseError("switch statement", body("int x = 1; switch (x) { case 1: return 1; default: return 0; }"));
    expectParseError("local struct", body("struct S { int x; }; return 0;"));
    expectParseError("local class", body("class C { int x; }; return 0;"));
    expectParseError("ternary operator", body("return 1 > 0 ? 1 : 0;"));
    expectParseError("C-style cast", body("return (int)3;"));
    expectParseError("sizeof", body("return sizeof(int);"));
    expectParseError("comma operator", body("int a = 1; int b = 2; return (a, b);"));
    expectParseError("lambda", body("return [](){ return 1; }();"));
    expectParseError("goto/label", body("goto end; end: return 0;"));
    expectParseError("global variable before functions",
                     "int g = 5;\n[[vm_protect]] int f() { return g; }\n");
    expectParseError("global variable after functions",
                     "[[vm_protect]] int f() { return g; }\nint g = 5;\n");

    // 2) bledy tlumaczenia: operator/konstrukcja spoza podzbioru
    expectLowerError("left shift", "[[vm_protect]] int f(int n) { return n << 2; }", "operator");
    expectLowerError("right shift", "[[vm_protect]] int f(int n) { return n >> 2; }", "operator");

    expectLowerError("string multiply", "[[vm_protect]] string f(string a, string b) { return a * b; }", "napis");
    expectLowerError("string subtract", "[[vm_protect]] string f(string a, string b) { return a - b; }", "napis");
    expectLowerError("string divide", "[[vm_protect]] string f(string a, string b) { return a / b; }", "napis");
    expectLowerError("string modulo", "[[vm_protect]] string f(string a, string b) { return a % b; }", "napis");
    expectLowerError("string logical and", "[[vm_protect]] bool f(string a, string b) { return a && b; }", "napis");
    expectLowerError("string logical or", "[[vm_protect]] bool f(string a, string b) { return a || b; }", "napis");
    expectLowerError("string bit and", "[[vm_protect]] bool f(string a, string b) { return a & b; }", "napis");
    expectLowerError("string bit or", "[[vm_protect]] bool f(string a, string b) { return a | b; }", "napis");
    expectLowerError("string bit xor", "[[vm_protect]] bool f(string a, string b) { return a ^ b; }", "napis");
    expectLowerError("string int multiply", "[[vm_protect]] string f(string s, int n) { return s * n; }", "napis");
    expectLowerError("string unary minus", "[[vm_protect]] string f(string s) { return -s; }", "napisi");
    expectLowerError("string logical not", "[[vm_protect]] bool f(string s) { return !s; }", "napisi");

    const char* badMethods[] = {"find", "rfind", "insert", "erase", "replace",
                                "pop_back", "resize", "compare", "c_str"};
    for (const char* m : badMethods) {
        expectLowerError(std::string("unsupported method ") + m,
                         std::string("[[vm_protect]] string f(string s) { return s.") + m + "(\"a\"); }",
                         "nieobslugiwana metoda");
    }
    expectLowerError("method length wrong arity",
                     "[[vm_protect]] int f(string s) { return s.length(1); }",
                     "zla liczba argumentow");
    expectLowerError("method substr no args",
                     "[[vm_protect]] string f(string s) { return s.substr(); }",
                     "zla liczba argumentow");
    expectLowerError("method substr too many args",
                     "[[vm_protect]] string f(string s) { return s.substr(0, 1, 2); }",
                     "zla liczba argumentow");
    expectLowerError("method at no args",
                     "[[vm_protect]] char f(string s) { return s.at(); }",
                     "zla liczba argumentow");
    expectLowerError("method append too many args",
                     "[[vm_protect]] string f(string s) { return s.append(\"a\", \"b\"); }",
                     "zla liczba argumentow");
    expectLowerError("builtin free length no args",
                     "[[vm_protect]] int f() { return length(); }",
                     "zla liczba argumentow");
    expectLowerError("builtin free at wrong arity",
                     "[[vm_protect]] int f() { return at(1); }",
                     "zla liczba argumentow");

    expectLowerError("assign to at() call",
                     "[[vm_protect]] int f(string s) { s.at(0) = 'x'; return 0; }",
                     "cel przypisania");
    expectLowerError("assign to temporary index",
                     "[[vm_protect]] string f(string s) { s.substr(1)[0] = 'x'; return s; }",
                     "cel przypisania");
    expectLowerError("assign to front() call",
                     "[[vm_protect]] string f(string s) { s.front() = 'x'; return s; }",
                     "cel przypisania");
    expectLowerError("assign to expression",
                     "[[vm_protect]] int f(int x) { (x + 1) = 2; return x; }",
                     "cel przypisania");
    expectLowerError("assign to call result",
                     "[[vm_protect]] int f() { f() = 2; return 0; }",
                     "cel przypisania");

    expectLowerError("break outside loop",
                     "[[vm_protect]] int f(int n) { if (n > 0) break; return n; }",
                     "break poza petla");
    expectLowerError("continue outside loop",
                     "[[vm_protect]] int f(int n) { if (n > 0) continue; return n; }",
                     "continue poza petla");

    // 3) bledy wykonania: nieznane funkcje oraz dzielenie/modulo przez zero
    const char* runtimeSrc = R"SRC(
[[vm_protect]] int unknown_call(int n) {
    return mystery(n + 1);
}
[[vm_protect]] int qualified_unknown(int n) {
    return std::abs(n);
}
[[vm_protect]] int divv(int a, int b) {
    return a / b;
}
[[vm_protect]] int modd(int a, int b) {
    return a % b;
}
)SRC";
    scarlett::VMModule dec = compileDecoded(runtimeSrc);
    scarlett::VM vm;

    {
        auto r = vm.run(dec, "unknown_call", {1});
        ++gChecks;
        if (r.ok || r.error.find("nieznana funkcja") == std::string::npos)
            fail("unknown function should fail at runtime, got ok=" + std::to_string(r.ok) +
                 " err='" + r.error + "'");
    }
    {
        auto r = vm.run(dec, "qualified_unknown", {-3});
        ++gChecks;
        if (r.ok || r.error.find("nieznana funkcja") == std::string::npos)
            fail("qualified unknown function should fail at runtime, got ok=" + std::to_string(r.ok) +
                 " err='" + r.error + "'");
    }
    {
        auto r = vm.run(dec, "divv", {10, 0});
        ++gChecks;
        if (r.ok || r.error.find("dzielenie") == std::string::npos)
            fail("division by zero should fail, got ok=" + std::to_string(r.ok) + " err='" + r.error + "'");
        auto r2 = vm.run(dec, "divv", {10, 2});
        ++gChecks;
        if (!r2.ok || r2.value != 5) fail("normal division should succeed");
    }
    {
        auto r = vm.run(dec, "modd", {10, 0});
        ++gChecks;
        if (r.ok || r.error.find("modulo") == std::string::npos)
            fail("modulo by zero should fail, got ok=" + std::to_string(r.ok) + " err='" + r.error + "'");
        auto r2 = vm.run(dec, "modd", {10, 3});
        ++gChecks;
        if (!r2.ok || r2.value != 1) fail("normal modulo should succeed");
    }

    if (gFailures == 0)
        std::cout << "Testy nieobslugiwanych konstrukcji (" << gChecks << " sprawdzen) przeszly\n";
    else
        std::cout << "Testy nieobslugiwanych konstrukcji: " << gFailures << "/" << gChecks << " bledow\n";
    return gFailures ? 1 : 0;
}
