// test_string_ext.cpp: rozszerzony zestaw testow dla pelnego podzbioru napisow:
// indeksowanie/znaki (s[i], typ char), porzadek leksykograficzny, mutacja
// (s[i]=c, +=, append/push_back/clear), metody (length/size/empty/at/substr/
// front/back) oraz mieszanie int + string. Porownuje wyniki VM z wersjami
// natywnymi C++ (std::string) dla calego potoku kodowania i dekodowania.
#include "scarlett/Parser.h"
#include "scarlett/Lower.h"
#include "scarlett/Backend.h"
#include "scarlett/Codec.h"
#include "scarlett/Runtime.h"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <vector>

// --- referencje natywne ---
static std::string nat_reverse(std::string s) {
    std::string r;
    for (int i = (int)s.length() - 1; i >= 0; --i) r.push_back(s[i]);
    return r;
}
static int nat_order(const std::string& a, const std::string& b) {
    int r = 0;
    if (a < b) r += 1;
    if (a > b) r += 2;
    if (a <= b) r += 4;
    if (a >= b) r += 8;
    if (a == b) r += 16;
    if (a != b) r += 32;
    return r;
}
static std::string nat_upper(std::string s) {
    for (size_t i = 0; i < s.length(); ++i)
        if (s[i] >= 'a' && s[i] <= 'z') s[i] = (char)(s[i] - 32);
    return s;
}
static int nat_alias_test() {
    std::string a = "hello";
    std::string b = a;
    b[0] = 'X';
    if (a == "hello") if (b == "Xello") return 1;
    return 0;
}
static std::string nat_meth(const std::string& s) {
    std::string r;
    // s jest niepuste; chronimy krawedzie tak jak robi to VM (klamrowanie)
    if (s.size() >= 1) r += s.substr(1, 3);
    if (s.size() >= 2) r += s.substr(2);
    r.append("-");
    r.push_back('!');
    r = r + "|" + s.at(0) + "|" + s.front() + s.back();
    int l = (int)s.length();
    int z = (int)s.size();
    return r + "|" + std::to_string(l) + "|" + std::to_string(z);
}
static int nat_empties() {
    std::string s;
    int r = 0;
    if (s.empty()) r += 1;
    s = s + "ab";
    if (!s.empty()) r += 2;
    s.clear();
    if (s.empty()) r += 4;
    return r;
}
static std::string nat_mix(int n) {
    std::string s; s = s + std::to_string(n);
    s = std::to_string(n) + s;
    return s + std::to_string(7);
}
static std::string nat_pluseq(int n) {
    std::string s = "a";
    s += "b";
    s += 'c';
    s += std::to_string(n);
    return s;
}
static std::string nat_build(int n) {
    std::string r;
    for (int i = 0; i < n; ++i) r.push_back((char)('a' + (i % 26)));
    return r;
}

static const char* kSrc = R"(
[[vm_protect]] string reverse(string s) {
    string r = "";
    int i = s.length() - 1;
    while (i >= 0) {
        r = r + s[i];
        i = i - 1;
    }
    return r;
}

[[vm_protect]] int order(string a, string b) {
    int r = 0;
    if (a < b) r += 1;
    if (a > b) r += 2;
    if (a <= b) r += 4;
    if (a >= b) r += 8;
    if (a == b) r += 16;
    if (a != b) r += 32;
    return r;
}

[[vm_protect]] string upper(string s) {
    string r = s;
    int i = 0;
    while (i < r.length()) {
        if (r[i] >= 'a' && r[i] <= 'z') r[i] = r[i] - 32;
        i = i + 1;
    }
    return r;
}

[[vm_protect]] int alias_test() {
    string a = "hello";
    string b = a;
    b[0] = 'X';
    if (a == "hello") {
        if (b == "Xello") return 1;
    }
    return 0;
}

[[vm_protect]] string meth(string s) {
    string r = "";
    r += s.substr(1, 3);
    r += s.substr(2);
    r.append("-");
    r.push_back('!');
    r = r + "|" + s.at(0) + "|" + s.front() + s.back();
    int l = s.length();
    int z = s.size();
    return r + "|" + l + "|" + z;
}

[[vm_protect]] int empties(int n) {
    string s = "";
    int r = 0;
    if (s.empty()) r += 1;
    s = s + "ab";
    if (!s.empty()) r += 2;
    s.clear();
    if (s.empty()) r += 4;
    return r;
}

[[vm_protect]] string mix(int n) {
    string s = "";
    s = s + n;
    s = n + s;
    return s + 7;
}

[[vm_protect]] string pluseq(int n) {
    string s = "a";
    s += "b";
    s += 'c';
    s += n;
    return s;
}

[[vm_protect]] string build(int n) {
    string r = "";
    for (int i = 0; i < n; i = i + 1) {
        r.push_back('a' + (i % 26));
    }
    return r;
}

[[vm_protect]] char nextc(char c) {
    return c + 1;
}

[[vm_protect]] int charmix(char c, string s) {
    if (s[0] == c) return 1;
    if (c + 'A' == 'a') return 2;
    return 0;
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

static std::string randStr(std::mt19937& rng) {
    static const char* alpha = "abcxyz/";
    int len = rng() % 6;
    std::string s;
    for (int i = 0; i < len; ++i) s += alpha[rng() % 7];
    return s;
}

int main() {
    std::vector<uint8_t> bytes;
    scarlett::VMModule dec = buildDecoded(kSrc, 4242, bytes);
    scarlett::VM v;

    // 1) indeksowanie / char: reverse
    for (int n = 0; n <= 6; ++n) {
        std::string s;
        for (int i = 0; i < n; ++i) s.push_back((char)('a' + i));
        auto r = v.runArgs(dec, "reverse", {s});
        assert(r.ok);
        if (r.str() != nat_reverse(s)) {
            std::cerr << "FAIL reverse '" << s << "' got '" << r.str() << "'\n";
            return 1;
        }
    }

    // 2) porzadek leksykograficzny
    std::mt19937 rng(99);
    for (int t = 0; t < 1000; ++t) {
        std::string a = randStr(rng), b = randStr(rng);
        auto r = v.runArgs(dec, "order", {a, b});
        assert(r.ok);
        if (r.value != nat_order(a, b)) {
            std::cerr << "FAIL order '" << a << "' '" << b << "' got " << r.value << " exp " << nat_order(a, b) << "\n";
            return 1;
        }
    }

    // 3) mutacja s[i] = ... oraz semantyka wartosci
    for (int t = 0; t < 300; ++t) {
        std::string s = randStr(rng);
        auto r = v.runArgs(dec, "upper", {s});
        assert(r.ok && r.str() == nat_upper(s));
    }
    {
        auto r = v.run(dec, "alias_test", {});
        assert(r.ok && r.value == nat_alias_test());
    }

    // 4) metody: substr/append/push_back/length/size/at/front/back
    for (int t = 0; t < 500; ++t) {
        std::string s = randStr(rng);
        if (s.empty()) s = "q";
        auto r = v.runArgs(dec, "meth", {s});
        assert(r.ok);
        if (r.str() != nat_meth(s)) {
            std::cerr << "FAIL meth '" << s << "' got '" << r.str() << "' exp '" << nat_meth(s) << "'\n";
            return 1;
        }
    }

    // 5) empty()/clear()
    {
        auto r = v.run(dec, "empties", {0});
        assert(r.ok && r.value == nat_empties());
    }

    // 6) mieszanie int + string
    for (int n = -5; n <= 50; ++n) {
        auto r = v.run(dec, "mix", {n});
        assert(r.ok && r.str() == nat_mix(n));
    }

    // 7) += (string, char, int)
    for (int n = 0; n <= 20; ++n) {
        auto r = v.run(dec, "pluseq", {n});
        assert(r.ok && r.str() == nat_pluseq(n));
    }

    // 8) push_back w petli z wyrazeniem znakowym
    for (int n = 0; n <= 40; ++n) {
        auto r = v.run(dec, "build", {n});
        assert(r.ok && r.str() == nat_build(n));
    }

    // 9) char w sygnaturze (zwykly ABI) + char+string razem (rozszerzony ABI)
    {
        auto r = v.run(dec, "nextc", {'A'});
        assert(r.ok && r.value == 'B');
        long long ints[1] = { 'A' };
        const char* strs[1] = { nullptr };
        int ok = 0;
        long long out = scarlett::scarlett_call_blob(bytes.data(), bytes.size(), "nextc", ints, strs, 1, &ok);
        assert(ok && out == 'B');

        std::string word = "banana";
        long long ints2[2] = { 'b', 0 };
        const char* strs2[2] = { nullptr, word.c_str() };
        int ok2 = 0;
        long long m = scarlett::scarlett_call_blob(bytes.data(), bytes.size(), "charmix", ints2, strs2, 2, &ok2);
        assert(ok2 && m == 1);
    }

    // 10) integralnosc nadal dziala (zepsuty blob jest odrzucany)
    std::vector<uint8_t> tampered = bytes;
    tampered[tampered.size() - 1] ^= 1;
    bool ok3 = false; std::string e3;
    scarlett::decodeModule(tampered, e3, &ok3);
    assert(!ok3);

    std::cout << "Testy rozszerzone string (indeks/char/porzadek/metody/mieszanie) przeszly\n";
    return 0;
}
