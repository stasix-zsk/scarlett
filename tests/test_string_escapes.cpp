// test_string_escapes.cpp: testy sekwencji ucieczki w literalach napisowych i
// znakowych oraz brzegowych zachowan napisow w Scarlett VM. Sprawdzaja caly
// potok (parser -> IR -> VM -> kodowanie -> dekodowanie -> wykonanie):
//   * proste sekwencje (\n \t \r \a \b \f \v \\ \" \'),
//   * szesnastkowe (\xHH...) i osemkowe (\ooo),
//   * osadzone bajty zerowe (\0) w srodku napisu (dlugosc liczy je poprawnie),
//   * bezpieczne klamrowanie indeksu i substr poza zakresem (semantyka VM).
// Literaly porownywane sa z identycznymi literalami natywnego C++ (std::string),
// a przypadki z bajtem zerowym - z napisami o jawnej dlugosci.
#include "scarlett/Parser.h"
#include "scarlett/Lower.h"
#include "scarlett/Backend.h"
#include "scarlett/Codec.h"
#include "scarlett/Runtime.h"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

static const char* kSrc = R"(
[[vm_protect]] string simple() {
    return "tab\there\nline\\slash\"quote";
}

[[vm_protect]] string hexoct() {
    return "\x41\x42\x43-\101\102";
}

[[vm_protect]] string controls() {
    return "\a\b\f\v\r";
}

[[vm_protect]] int nullen() {
    return len("x\0\0y");
}

[[vm_protect]] string withnul() {
    return "a\0b\0c";
}

[[vm_protect]] char bell() {
    return '\a';
}

[[vm_protect]] char hexchar() {
    return '\x7e';
}

[[vm_protect]] char octchar() {
    return '\101';
}

[[vm_protect]] char vtab() {
    return '\v';
}

[[vm_protect]] int idxoob(string s) {
    return s[100];
}

[[vm_protect]] string suboob(string s) {
    return s.substr(100);
}

[[vm_protect]] string subend(string s) {
    return s.substr(len(s));
}
)";

static scarlett::VMModule buildDecoded(const char* src, uint64_t seed, std::vector<uint8_t>& bytesOut) {
    scarlett::Parser p(src);
    auto prog = p.parse();
    if (!p.error().empty()) {
        std::cerr << "parse error: " << p.error() << "\n";
        std::exit(2);
    }
    scarlett::IRModule ir = scarlett::lowerProgram(prog);
    scarlett::VMModule vm = scarlett::lowerToVM(ir);
    scarlett::EncodeResult enc = scarlett::encodeModule(vm, seed);
    bytesOut = enc.bytes;
    std::string err; bool ok = false;
    scarlett::VMModule dec = scarlett::decodeModule(enc.bytes, err, &ok);
    if (!err.empty() || !ok) {
        std::cerr << "decode error: " << err << "\n";
        std::exit(3);
    }
    return dec;
}

static void expectStr(scarlett::VM::Result r, const std::string& exp, const char* what) {
    assert(r.ok);
    if (r.str() != exp) {
        std::cerr << "FAIL " << what << " got len=" << r.str().size()
                  << " exp len=" << exp.size() << "\n";
        std::exit(1);
    }
}

int main() {
    std::vector<uint8_t> bytes;
    scarlett::VMModule dec = buildDecoded(kSrc, 31337, bytes);
    scarlett::VM v;

    // 1) proste sekwencje - identyczny literal jak natywny C++
    expectStr(v.run(dec, "simple", {}), std::string("tab\there\nline\\slash\"quote"), "simple");

    // 2) szesnastkowe i osemkowe
    expectStr(v.run(dec, "hexoct", {}), std::string("\x41\x42\x43-\101\102"), "hexoct");

    // 3) bajty sterujace \a \b \f \v \r
    expectStr(v.run(dec, "controls", {}), std::string("\a\b\f\v\r"), "controls");

    // 4) osadzone bajty zerowe - dlugosc liczy je poprawnie (nie urywa na \0)
    {
        auto r = v.run(dec, "nullen", {});
        assert(r.ok && r.value == 4);
    }
    // napis z \0 w srodku: porownanie z jawna dlugoscia (std::string nie urywa)
    expectStr(v.run(dec, "withnul", {}), std::string("a\0b\0c", 5), "withnul");

    // 5) literaly znakowe z sekwencjami ucieczki
    {
        auto rb = v.run(dec, "bell", {});     assert(rb.ok && rb.value == '\a' && rb.value == 7);
        auto rh = v.run(dec, "hexchar", {});  assert(rh.ok && rh.value == 0x7e && rh.value == '~');
        auto ro = v.run(dec, "octchar", {});  assert(ro.ok && ro.value == 0101 && ro.value == 'A');
        auto rv = v.run(dec, "vtab", {});     assert(rv.ok && rv.value == '\v' && rv.value == 11);
    }

    // 6) bezpieczne klamrowanie poza zakresem (semantyka VM, nie UB jak w C++):
    //    indeks poza napisem => 0, substr poza/na koncu => pusty napis
    {
        auto r = v.runArgs(dec, "idxoob", {std::string("abc")});
        assert(r.ok && r.value == 0);
        expectStr(v.runArgs(dec, "suboob", {std::string("abc")}), std::string(""), "suboob");
        expectStr(v.runArgs(dec, "subend", {std::string("abc")}), std::string(""), "subend");
        expectStr(v.runArgs(dec, "suboob", {std::string("")}), std::string(""), "suboob-empty");
    }

    // 7) sciezka ABI (zwracanie string) z literalem zawierajacym sekwencje
    {
        long long ints[1] = {0};
        const char* strs[1] = {nullptr};
        int ok = 0;
        std::string got = scarlett::scarlett_call_blob_str(bytes.data(), bytes.size(), "simple", ints, strs, 0, &ok);
        assert(ok && got == std::string("tab\there\nline\\slash\"quote"));
    }

    // 8) integralnosc nadal dziala (zepsuty blob jest odrzucany)
    std::vector<uint8_t> tampered = bytes;
    tampered[tampered.size() - 1] ^= 1;
    bool ok3 = false; std::string e3;
    scarlett::decodeModule(tampered, e3, &ok3);
    assert(!ok3);

    std::cout << "Testy sekwencji ucieczki i brzegow napisow przeszly\n";
    return 0;
}
