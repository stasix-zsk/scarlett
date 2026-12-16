// test_switch.cpp: testy instrukcji switch/case/default - roznicowe (VM vs
// natywny C++), fuzz oraz przypadki brzegowe. Pokrywa: proste rozsylanie,
// przechodzenie (fallthrough), break konczacy przechodzenie, switch wewnatrz
// petli (break konczy switch, continue dotyczy petli), switch na char,
// switch zagniezdzony, sam default oraz brak dopasowania bez default.
#include "scarlett/Parser.h"
#include "scarlett/Lower.h"
#include "scarlett/Backend.h"
#include "scarlett/Codec.h"
#include "scarlett/Runtime.h"
#include <cassert>
#include <iostream>
#include <random>

// --- referencje natywne (wzorzec dla VM) ---

static long long nat_classify(int n) {
    switch (n) {
        case 0: return 100;
        case 1: return 200;
        case 2: return 300;
        default: return 999;
    }
}

static long long nat_fallthrough(int n) {
    int s = 0;
    switch (n) {
        case 3: s = s + 3; [[fallthrough]];
        case 2: s = s + 2; [[fallthrough]];
        case 1: s = s + 1; [[fallthrough]];
        default: s = s + 100;
    }
    return s;
}

static long long nat_withbreak(int n) {
    int s = 0;
    switch (n) {
        case 0: s = 1; break;
        case 1: s = 2; break;
        case 2: s = 3; [[fallthrough]];
        case 3: s = s + 10; break;
        default: s = 99;
    }
    return s;
}

static long long nat_loopswitch(int n) {
    int s = 0;
    for (int i = 0; i < n; ++i) {
        switch (i % 3) {
            case 0: s = s + 1; break;
            case 1: continue;           // dotyczy petli for, nie switch
            default: s = s + 10;
        }
        s = s + 100;                    // pomijane przy continue, wykonywane po break
    }
    return s;
}

static long long nat_charswitch(int c) {
    switch (c) {
        case 'a': return 1;
        case 'b': return 2;
        case 'z': return 26;
        default: return 0;
    }
}

static long long nat_nested(int n) {
    int s = 0;
    switch (n / 10) {
        case 0:
            switch (n % 3) { case 0: s = 1; break; case 1: s = 2; break; default: s = 3; }
            break;
        case 1:
            s = 50;
            break;
        default:
            s = 999;
    }
    return s;
}

static long long nat_onlydefault(int n) {
    switch (n) { default: return n * 2; }
}

static long long nat_nomatch(int n) {
    int s = 7;
    switch (n) { case 0: s = 1; break; case 1: s = 2; break; }
    return s;
}

int main() {
    const char* src = R"(
[[vm_protect]] int classify(int n) {
    switch (n) {
        case 0: return 100;
        case 1: return 200;
        case 2: return 300;
        default: return 999;
    }
}

[[vm_protect]] int fallthrough(int n) {
    int s = 0;
    switch (n) {
        case 3: s = s + 3;
        case 2: s = s + 2;
        case 1: s = s + 1;
        default: s = s + 100;
    }
    return s;
}

[[vm_protect]] int withbreak(int n) {
    int s = 0;
    switch (n) {
        case 0: s = 1; break;
        case 1: s = 2; break;
        case 2: s = 3;
        case 3: s = s + 10; break;
        default: s = 99;
    }
    return s;
}

[[vm_protect]] int loopswitch(int n) {
    int s = 0;
    for (int i = 0; i < n; i = i + 1) {
        switch (i % 3) {
            case 0: s = s + 1; break;
            case 1: continue;
            default: s = s + 10;
        }
        s = s + 100;
    }
    return s;
}

[[vm_protect]] int charswitch(int c) {
    switch (c) {
        case 'a': return 1;
        case 'b': return 2;
        case 'z': return 26;
        default: return 0;
    }
}

[[vm_protect]] int nested(int n) {
    int s = 0;
    switch (n / 10) {
        case 0:
            switch (n % 3) { case 0: s = 1; break; case 1: s = 2; break; default: s = 3; }
            break;
        case 1:
            s = 50;
            break;
        default:
            s = 999;
    }
    return s;
}

[[vm_protect]] int onlydefault(int n) {
    switch (n) { default: return n * 2; }
}

[[vm_protect]] int nomatch(int n) {
    int s = 7;
    switch (n) { case 0: s = 1; break; case 1: s = 2; break; }
    return s;
}
)";
    scarlett::Parser p(src);
    auto prog = p.parse();
    assert(p.error().empty());
    scarlett::IRModule ir = scarlett::lowerProgram(prog);
    assert(ir.error.empty());
    scarlett::VMModule vm = scarlett::lowerToVM(ir);
    scarlett::EncodeResult enc = scarlett::encodeModule(vm, 7777);
    std::string err; bool ok=false;
    scarlett::VMModule dec = scarlett::decodeModule(enc.bytes, err, &ok);
    assert(err.empty() && ok);
    scarlett::VM v;

    // testy roznicowe: VM vs natywny C++
    for (int n=-5;n<=120;++n) {
        auto rc = v.run(dec, "classify", {n});       assert(rc.ok && rc.value == nat_classify(n));
        auto rf = v.run(dec, "fallthrough", {n});     assert(rf.ok && rf.value == nat_fallthrough(n));
        auto rw = v.run(dec, "withbreak", {n});       assert(rw.ok && rw.value == nat_withbreak(n));
        auto rl = v.run(dec, "loopswitch", {n<0?0:n}); assert(rl.ok && rl.value == nat_loopswitch(n<0?0:n));
        auto rn = v.run(dec, "nested", {n});          assert(rn.ok && rn.value == nat_nested(n));
        auto ro = v.run(dec, "onlydefault", {n});     assert(ro.ok && ro.value == nat_onlydefault(n));
        auto rm = v.run(dec, "nomatch", {n});         assert(rm.ok && rm.value == nat_nomatch(n));
    }

    // switch na kodach znakow
    for (int c=' ';c<='z';++c) {
        auto r = v.run(dec, "charswitch", {c});
        assert(r.ok && r.value == nat_charswitch(c));
    }

    // sekcja fuzz: 1000 losowych wywolan i porownanie z natywnymi
    std::mt19937 rng(7777);
    for (int t=0;t<1000;++t) {
        int n = (int)(rng() % 140);
        assert(v.run(dec, "classify", {n}).value == nat_classify(n));
        assert(v.run(dec, "fallthrough", {n}).value == nat_fallthrough(n));
        assert(v.run(dec, "withbreak", {n}).value == nat_withbreak(n));
        assert(v.run(dec, "loopswitch", {n}).value == nat_loopswitch(n));
        assert(v.run(dec, "nested", {n}).value == nat_nested(n));
        int c = (int)(rng() % 128);
        assert(v.run(dec, "charswitch", {c}).value == nat_charswitch(c));
    }

    // integralnosc: zepsucie sumy kontrolnej musi byc wykryte przy dekodowaniu
    for (size_t k = 0; k < 4; ++k) {
        std::vector<uint8_t> tampered = enc.bytes;
        tampered[tampered.size()-1-k] ^= 0x5A;
        bool ok2=false; std::string e2;
        scarlett::VMModule d2 = scarlett::decodeModule(tampered, e2, &ok2);
        assert(!e2.empty() || !ok2);
    }

    std::cout << "Testy switch/case (roznicowe + fuzz + brzegowe + integralnosc) przeszly\n";
    return 0;
}
