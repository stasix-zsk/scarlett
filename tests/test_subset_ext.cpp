// test_subset_ext.cpp: szerszy zestaw testow dla obslugiwanego podzbioru jezyka:
// if/else-if, operatory arytmetyczne/porownania/logiczne/bitowe, przypisania
// zlozone, zagniezdzone petle z break/continue, wczesny return, rekurencja
// wzajemna, funkcje bool/char/void, arytmetyka na char, brzegi napisow
// (klamrowanie indeksow/substr), sekwencje ucieczki (w tym '\0') oraz ABI.
#include "scarlett/Parser.h"
#include "scarlett/Lower.h"
#include "scarlett/Backend.h"
#include "scarlett/Codec.h"
#include "scarlett/Runtime.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <vector>

static int gFailures = 0;
static int gChecks = 0;
static void check(bool cond, const std::string& what) {
    ++gChecks;
    if (!cond) { std::cerr << "FAIL: " << what << "\n"; ++gFailures; }
}

// --- referencje natywne ---
static int nat_classify(int x) {
    if (x < 0) return -1;
    else if (x == 0) return 0;
    else if (x < 10) return 1;
    else return 2;
}
static int nat_ops(int a, int b) {
    int r = 0;
    r = r + (a + b) * 2;
    if (a - b < 0) r += 1;
    if (a && b) r += 2;
    if (a || b) r += 4;
    if (!a) r += 8;
    if ((a & b) != 0) r += 16;
    if ((a | b) != 0) r += 32;
    if ((a ^ b) != 0) r += 64;
    if (-a < 0) r += 128;
    return r;
}
static int nat_compound(int n) {
    int x = n;
    x += 7; x -= 3; x *= 2; x /= 5; x %= 100;
    return x;
}
static int nat_loops(int n) {
    int acc = 0;
    for (int i = 0; i < n; i += 1) {
        if (i % 3 == 0) continue;
        if (i > 12) break;
        int j = 0;
        while (j < 2) { acc += i + j; j += 1; }
    }
    int k = 0;
    do { acc += 1; k += 1; } while (k < 3);
    return acc;
}
static int nat_nested_break(int n) {
    int total = 0;
    for (int i = 0; i < n; i += 1) {
        int j = 0;
        while (j < 5) {
            if (i + j == 6) break;
            total += i * 10 + j;
            j += 1;
        }
        if (total > 100) break;
    }
    return total;
}
static int nat_early_return(int n) {
    for (int i = 0; i < n; i += 1)
        if (i * i > n) return i;
    return -7;
}
static int nat_fib(int n) { return n <= 1 ? n : nat_fib(n - 1) + nat_fib(n - 2); }
static bool nat_even(int n) { return n == 0 ? true : !nat_even(n - 1); }
static bool nat_between(int x, int lo, int hi) { return x >= lo && x <= hi; }
static int nat_char_math(int c, int k) {
    int v = c + k;
    int d = 'a' + (k % 26);
    if (c == d) return v + 1;
    if (d > c) return v + 2;
    return v + 3;
}
static int nat_at(const std::string& s, int i) {
    if (i >= 0 && i < (int)s.size()) return (unsigned char)s[(size_t)i];
    return 0;
}
static std::string nat_write(std::string s, int i, int c) {
    if (i >= 0 && i < (int)s.size()) s[(size_t)i] = (char)(unsigned char)c;
    return s;
}
static std::string nat_sub(const std::string& s, int pos, int len) {
    if (pos < 0) pos = 0;
    if (pos > (int)s.size()) pos = (int)s.size();
    size_t n = (len < 0) ? std::string::npos : (size_t)len;
    return s.substr((size_t)pos, n);
}
static std::string nat_sub_def(const std::string& s, int pos) {
    if (pos < 0) pos = 0;
    if (pos > (int)s.size()) pos = (int)s.size();
    return s.substr((size_t)pos);
}
static int nat_chain(const std::string& s) {
    std::string t = nat_sub(s, 1, 3);
    int r = (int)t.length();
    if (t.empty()) r += 100;
    char tf = (char)nat_at(t, 0);
    char tb = (char)nat_at(t, (int)t.size() - 1);
    if (tf == 'a') r += 10;
    if (tb == 'z') r += 20;
    std::string u = nat_sub_def(s, 2);
    r += (int)u.size();
    char sf = (char)nat_at(s, 0);
    char sb = (char)nat_at(s, (int)s.size() - 1);
    char s0 = (char)nat_at(s, 0);
    char sl = (char)nat_at(s, (int)s.size() - 1);
    if (sf == s0) r += 1;
    if (sb == sl) r += 2;
    if (nat_sub(s, 0, 1).length() > 0) r += 3;
    return r;
}

static const char* kSrc = R"SRC(
[[vm_protect]] int classify(int x) {
    if (x < 0) {
        return -1;
    } else if (x == 0) {
        return 0;
    } else if (x < 10) {
        return 1;
    } else {
        return 2;
    }
}

[[vm_protect]] int ops(int a, int b) {
    int r = 0;
    r = r + (a + b) * 2;
    if (a - b < 0) r += 1;
    if (a && b) r += 2;
    if (a || b) r += 4;
    if (!a) r += 8;
    if ((a & b) != 0) r += 16;
    if ((a | b) != 0) r += 32;
    if ((a ^ b) != 0) r += 64;
    if (-a < 0) r += 128;
    return r;
}

[[vm_protect]] int compound(int n) {
    int x = n;
    x += 7;
    x -= 3;
    x *= 2;
    x /= 5;
    x %= 100;
    return x;
}

[[vm_protect]] int loops(int n) {
    int acc = 0;
    for (int i = 0; i < n; i += 1) {
        if (i % 3 == 0) continue;
        if (i > 12) break;
        int j = 0;
        while (j < 2) {
            acc += i + j;
            j += 1;
        }
    }
    int k = 0;
    do {
        acc += 1;
        k += 1;
    } while (k < 3);
    return acc;
}

[[vm_protect]] int nested_break(int n) {
    int total = 0;
    for (int i = 0; i < n; i += 1) {
        int j = 0;
        while (j < 5) {
            if (i + j == 6) break;
            total += i * 10 + j;
            j += 1;
        }
        if (total > 100) break;
    }
    return total;
}

[[vm_protect]] int early_return(int n) {
    for (int i = 0; i < n; i += 1) {
        if (i * i > n) return i;
    }
    return -7;
}

[[vm_protect]] int fib(int n) {
    if (n <= 1) return n;
    return fib(n - 1) + fib(n - 2);
}

[[vm_protect]] bool is_even(int n) {
    if (n == 0) return true;
    return is_odd(n - 1);
}

[[vm_protect]] bool is_odd(int n) {
    if (n == 0) return false;
    return is_even(n - 1);
}

[[vm_protect]] bool between(int x, int lo, int hi) {
    return x >= lo && x <= hi;
}

[[vm_protect]] int char_math(char c, int k) {
    int v = c + k;
    char d = 'a' + (k % 26);
    if (c == d) return v + 1;
    if (d > c) return v + 2;
    return v + 3;
}

[[vm_protect]] int edge_reads(string s, int i) {
    char c = s[i];
    return c;
}

[[vm_protect]] string edge_writes(string s, int i, char c) {
    s[i] = c;
    return s;
}

[[vm_protect]] string edge_sub(string s, int pos, int len) {
    return s.substr(pos, len);
}

[[vm_protect]] string edge_sub_default(string s, int pos) {
    return s.substr(pos);
}

[[vm_protect]] int chain(string s) {
    string t = s.substr(1, 3);
    int r = t.length();
    if (t.empty()) r += 100;
    if (t.front() == 'a') r += 10;
    if (t.back() == 'z') r += 20;
    string u = s.substr(2);
    r += u.size();
    if (s.front() == s[0]) r += 1;
    if (s.back() == s[s.length() - 1]) r += 2;
    if (s.substr(0, 1).length() > 0) r += 3;
    return r;
}

[[vm_protect]] int escapes() {
    string s = "a\tb\nc\\d\"e";
    return s.length() * 1000 + s[1] * 3 + s[3] * 5 + s[5] * 7 + s[7];
}

[[vm_protect]] int char_escapes() {
    char nl = '\n';
    char tab = '\t';
    char back = '\\';
    char quote = '\'';
    char dq = '\"';
    char nul = '\0';
    return nl + tab * 2 + back * 3 + quote * 4 + dq * 5 + nul * 6;
}

[[vm_protect]] int nul_string() {
    string s = "x\0y";
    return s.length() * 1000 + s[0] * 100 + s[1] * 10 + s[2];
}

[[vm_protect]] void void_ok(int n) {
    int x = n;
    if (x > 5) return;
    x += 1;
}
)SRC";

static scarlett::VMModule compileDecoded(const std::string& src, uint64_t seed) {
    scarlett::Parser p(src);
    scarlett::Program prog = p.parse();
    if (!p.error().empty()) {
        std::cerr << "parse error: " << p.error() << "\n";
        std::exit(2);
    }
    scarlett::IRModule ir = scarlett::lowerProgram(prog);
    if (!ir.error.empty()) {
        std::cerr << "lower error: " << ir.error << "\n";
        std::exit(3);
    }
    scarlett::VMModule vm = scarlett::lowerToVM(ir);
    scarlett::EncodeResult enc = scarlett::encodeModule(vm, seed);
    std::string err; bool ok = false;
    scarlett::VMModule dec = scarlett::decodeModule(enc.bytes, err, &ok);
    if (!err.empty() || !ok) {
        std::cerr << "decode error: " << err << "\n";
        std::exit(4);
    }
    return dec;
}

static std::string randBytes(std::mt19937& rng) {
    static const unsigned char pool[] = {'a','z','\0',0x7f,0x80,0xff,'/','A'};
    int len = (int)(rng() % 7);
    std::string s;
    for (int i = 0; i < len; ++i) s.push_back((char)pool[rng() % (sizeof(pool)/sizeof(pool[0]))]);
    return s;
}

int main() {
    scarlett::VMModule dec = compileDecoded(kSrc, 7777);
    scarlett::VM vm;

    // 1) if / else-if / else
    for (int x = -5; x <= 15; ++x) {
        auto r = vm.run(dec, "classify", {(long long)x});
        check(r.ok && r.value == nat_classify(x), "classify(" + std::to_string(x) + ")");
    }

    // 2) operatory: arytmetyka, logiczne, bitowe, unarne, priorytety
    for (int a = -2; a <= 4; ++a) {
        for (int b = -2; b <= 4; ++b) {
            auto r = vm.run(dec, "ops", {(long long)a, (long long)b});
            check(r.ok && r.value == nat_ops(a, b),
                  "ops(" + std::to_string(a) + "," + std::to_string(b) + ")");
        }
    }

    // 3) przypisania zlozone na int
    for (int n = -50; n <= 50; ++n) {
        auto r = vm.run(dec, "compound", {(long long)n});
        check(r.ok && r.value == nat_compound(n), "compound(" + std::to_string(n) + ")");
    }

    // 4) zagniezdzone petle + break/continue
    for (int n = 0; n <= 25; ++n) {
        auto r = vm.run(dec, "loops", {(long long)n});
        check(r.ok && r.value == nat_loops(n), "loops(" + std::to_string(n) + ")");
        auto r2 = vm.run(dec, "nested_break", {(long long)n});
        check(r2.ok && r2.value == nat_nested_break(n), "nested_break(" + std::to_string(n) + ")");
        auto r3 = vm.run(dec, "early_return", {(long long)n});
        check(r3.ok && r3.value == nat_early_return(n), "early_return(" + std::to_string(n) + ")");
    }

    // 5) rekurencja i rekurencja wzajemna + bool
    for (int n = 0; n <= 18; ++n) {
        auto r = vm.run(dec, "fib", {(long long)n});
        check(r.ok && r.value == nat_fib(n), "fib(" + std::to_string(n) + ")");
    }
    for (int n = 0; n <= 12; ++n) {
        auto re = vm.run(dec, "is_even", {(long long)n});
        auto ro = vm.run(dec, "is_odd", {(long long)n});
        check(re.ok && re.value == (nat_even(n) ? 1 : 0), "is_even(" + std::to_string(n) + ")");
        check(ro.ok && ro.value == (nat_even(n) ? 0 : 1), "is_odd(" + std::to_string(n) + ")");
    }
    for (int x = -2; x <= 8; ++x) {
        auto r = vm.run(dec, "between", {(long long)x, 0, 5});
        check(r.ok && r.value == (nat_between(x, 0, 5) ? 1 : 0), "between(" + std::to_string(x) + ")");
    }

    // 6) char: arytmetyka/promocja do int, porownania
    for (int i = 0; i < 26; ++i) {
        for (int k = 0; k < 26; ++k) {
            int c = 'a' + i;
            auto r = vm.run(dec, "char_math", {(long long)c, (long long)k});
            check(r.ok && r.value == nat_char_math(c, k),
                  "char_math(" + std::to_string(c) + "," + std::to_string(k) + ")");
        }
    }

    // 7) brzegi napisow: odczyt/zapis indeksu poza zakresem, klamrowanie substr
    std::mt19937 rng(12345);
    for (int t = 0; t < 300; ++t) {
        std::string s = randBytes(rng);
        for (int i = -2; i <= (int)s.size() + 2; ++i) {
            auto r = vm.runArgs(dec, "edge_reads", {s, i});
            check(r.ok && r.value == nat_at(s, i),
                  "edge_reads len=" + std::to_string(s.size()) + " i=" + std::to_string(i));
        }
        int wi = (int)(rng() % (s.size() + 5)) - 2;
        int wc = (int)(rng() % 256);
        auto rw = vm.runArgs(dec, "edge_writes",
                             {s, wi, scarlett::VM::Arg((long long)wc)});
        std::string expw = nat_write(s, wi, wc);
        check(rw.ok && rw.str() == expw,
              "edge_writes len=" + std::to_string(s.size()) + " i=" + std::to_string(wi));

        int pos = (int)(rng() % (s.size() + 5)) - 2;
        int len = (int)(rng() % (s.size() + 5)) - 2;
        auto rs = vm.runArgs(dec, "edge_sub", {s, pos, len});
        check(rs.ok && rs.str() == nat_sub(s, pos, len),
              "edge_sub len=" + std::to_string(s.size()) + " pos=" + std::to_string(pos) +
              " n=" + std::to_string(len));
        auto rd = vm.runArgs(dec, "edge_sub_default", {s, pos});
        check(rd.ok && rd.str() == nat_sub_def(s, pos),
              "edge_sub_default len=" + std::to_string(s.size()) + " pos=" + std::to_string(pos));
    }

    // 8) lancuchy metod (substr().length()), puste napisy
    for (int t = 0; t < 300; ++t) {
        std::string s = randBytes(rng);
        auto r = vm.runArgs(dec, "chain", {s});
        check(r.ok && r.value == nat_chain(s), "chain len=" + std::to_string(s.size()));
    }

    // 9) sekwencje ucieczki: string z \0, char, znaki specjalne
    {
        auto r = vm.run(dec, "escapes", {});
        std::string es = "a\tb\nc\\d\"e";
        long long exp = (long long)es.size() * 1000 +
                        3LL * (unsigned char)es[1] + 5LL * (unsigned char)es[3] +
                        7LL * (unsigned char)es[5] + (unsigned char)es[7];
        check(r.ok && r.value == exp, "escapes");

        auto rc = vm.run(dec, "char_escapes", {});
        long long expc = (unsigned char)'\n' + 2LL * (unsigned char)'\t' +
                         3LL * (unsigned char)'\\' + 4LL * (unsigned char)'\'' +
                         5LL * (unsigned char)'"' + 0;
        check(rc.ok && rc.value == expc, "char_escapes");

        auto rn = vm.run(dec, "nul_string", {});
        std::string ns("x\0y", 3);
        long long expn = (long long)ns.size() * 1000 +
                         100LL * (unsigned char)ns[0] + 10LL * (unsigned char)ns[1] +
                         (unsigned char)ns[2];
        check(rn.ok && rn.value == expn, "nul_string");
    }

    // 10) funkcja void i pusty return
    {
        auto r = vm.run(dec, "void_ok", {3});
        check(r.ok && r.value == 0, "void_ok(3)");
        auto r2 = vm.run(dec, "void_ok", {10});
        check(r2.ok && r2.value == 0, "void_ok(10)");
    }

    if (gFailures == 0)
        std::cout << "Testy szerszego podzbioru (" << gChecks << " sprawdzen) przeszly\n";
    else
        std::cout << "Testy szerszego podzbioru: " << gFailures << "/" << gChecks << " bledow\n";
    return gFailures ? 1 : 0;
}
