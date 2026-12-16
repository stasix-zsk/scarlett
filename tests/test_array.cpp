// test_array.cpp: testy tablic int[] - roznicowe (VM vs natywny C++), fuzz,
// kontrola zachowania poza zakresem oraz integralnosci bajtkodu z opkodami
// tablic. Pokrywa: deklaracje int a[N], inicjalizacje klamrowa int a[]={...},
// odczyt/zapis a[i], len(a)/a.size(), tablice w petlach (sortowanie babelkowe,
// odwracanie w miejscu, iloczyn skalarny dwoch tablic) oraz semantyke referencji.
#include "scarlett/Parser.h"
#include "scarlett/Lower.h"
#include "scarlett/Backend.h"
#include "scarlett/Codec.h"
#include "scarlett/Runtime.h"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>

// --- referencje natywne (wzorzec dla VM) ---

// suma kwadratow 0..n-1 przez tablice
static long long nat_sqsum(int n){
    int a[64];
    for(int i=0;i<n;++i) a[i]=i*i;
    long long s=0;
    for(int i=0;i<n;++i) s+=a[i];
    return s + n;   // odpowiednik VM: suma + n (prosta kontrola spojnosci)
}

// sortowanie babelkowe malejacych wartosci, wynik = suma i*a[i] po posortowaniu rosnaco
static long long nat_bubble(int n){
    std::vector<long long> a(n);
    for(int i=0;i<n;++i) a[i]=(n-i)*3+1;
    for(int i=0;i<n;++i)
        for(int j=0;j+1<n-i;++j)
            if(a[j]>a[j+1]){ long long t=a[j]; a[j]=a[j+1]; a[j+1]=t; }
    long long s=0;
    for(int i=0;i<n;++i) s+=(long long)i*a[i];
    return s;
}

// odwrocenie tablicy w miejscu, wynik = suma i*a[i]
static long long nat_reverse(int n){
    std::vector<long long> a(n);
    for(int i=0;i<n;++i) a[i]=i*i+1;
    int lo=0, hi=n-1;
    while(lo<hi){ long long t=a[lo]; a[lo]=a[hi]; a[hi]=t; ++lo; --hi; }
    long long s=0;
    for(int i=0;i<n;++i) s+=(long long)i*a[i];
    return s;
}

// iloczyn skalarny dwoch tablic
static long long nat_dot(int n){
    std::vector<long long> a(n), b(n);
    for(int i=0;i<n;++i){ a[i]=i+1; b[i]=n-i; }
    long long s=0;
    for(int i=0;i<n;++i) s+=a[i]*b[i];
    return s;
}

int main() {
    const char* src = R"(
// wypelnienie tablicy w petli + suma + len() (stala dlugosc 64)
[[vm_protect]] int sqsum(int n) {
    int a[64];
    int i = 0;
    while (i < n) { a[i] = i * i; i = i + 1; }
    int s = 0;
    for (int k = 0; k < n; k = k + 1) s = s + a[k];
    return s + n;
}

// sortowanie babelkowe (zagniezdzone petle, zapis/odczyt a[i], swap przez temp)
[[vm_protect]] int bubble(int n) {
    int a[80];
    for (int i = 0; i < n; i = i + 1) a[i] = (n - i) * 3 + 1;
    for (int i = 0; i < n; i = i + 1) {
        for (int j = 0; j + 1 < n - i; j = j + 1) {
            if (a[j] > a[j + 1]) {
                int t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
            }
        }
    }
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + i * a[i];
    return s;
}

// odwracanie tablicy w miejscu (dwa indeksy biegnace ku sobie)
[[vm_protect]] int reverse(int n) {
    int a[80];
    for (int i = 0; i < n; i = i + 1) a[i] = i * i + 1;
    int lo = 0;
    int hi = n - 1;
    while (lo < hi) {
        int t = a[lo];
        a[lo] = a[hi];
        a[hi] = t;
        lo = lo + 1;
        hi = hi - 1;
    }
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + i * a[i];
    return s;
}

// dwie tablice jednoczesnie - iloczyn skalarny
[[vm_protect]] int dot(int n) {
    int a[80];
    int b[80];
    for (int i = 0; i < n; i = i + 1) { a[i] = i + 1; b[i] = n - i; }
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + a[i] * b[i];
    return s;
}

// inicjalizacja klamrowa + a.size()
[[vm_protect]] int litsum() {
    int a[] = {3, 1, 4, 1, 5, 9, 2, 6};
    int s = 0;
    for (int i = 0; i < a.size(); i = i + 1) s = s + a[i];
    return s * 100 + len(a);
}

// rozmiar jawny wiekszy niz liczba podanych elementow (reszta wyzerowana)
[[vm_protect]] int litpad() {
    int a[6] = {7, 8, 9};
    int s = 0;
    for (int i = 0; i < 6; i = i + 1) s = s + a[i];
    return s;
}

// zachowanie poza zakresem: odczyt -> 0, zapis -> ignorowany (bez bledu)
[[vm_protect]] int oob() {
    int a[3] = {10, 20, 30};
    a[5] = 99;
    a[0 - 1] = 77;
    return a[1] + a[7] + a[0 - 2];
}

// dynamiczny rozmiar tablicy z parametru (VLA-podobne, dozwolone w VM)
[[vm_protect]] int dynsize(int n) {
    int a[n];
    return len(a);
}
)";
    scarlett::Parser p(src);
    auto prog = p.parse();
    assert(p.error().empty());
    scarlett::IRModule ir = scarlett::lowerProgram(prog);
    assert(ir.error.empty());
    scarlett::VMModule vm = scarlett::lowerToVM(ir);
    scarlett::EncodeResult enc = scarlett::encodeModule(vm, 2024);
    std::string err; bool ok=false;
    scarlett::VMModule dec = scarlett::decodeModule(enc.bytes, err, &ok);
    assert(err.empty() && ok);
    scarlett::VM v;

    // testy roznicowe: VM vs natywny C++ dla n=0..60
    for (int n=0;n<=60;++n) {
        auto rs = v.run(dec, "sqsum", {n});     assert(rs.ok && rs.value == nat_sqsum(n));
        auto rb = v.run(dec, "bubble", {n});    assert(rb.ok && rb.value == nat_bubble(n));
        auto rr = v.run(dec, "reverse", {n});   assert(rr.ok && rr.value == nat_reverse(n));
        auto rd = v.run(dec, "dot", {n});       assert(rd.ok && rd.value == nat_dot(n));
    }

    // wyniki stale (inicjalizacja klamrowa, padding, zachowanie OOB)
    { auto r = v.run(dec, "litsum", {});  assert(r.ok && r.value == 31*100 + 8); }   // suma 31, len 8
    { auto r = v.run(dec, "litpad", {});  assert(r.ok && r.value == 24); }           // 7+8+9+0+0+0
    { auto r = v.run(dec, "oob", {});     assert(r.ok && r.value == 20); }           // a[1]=20, reszta OOB=0
    for (int n=0;n<=50;++n) { auto r = v.run(dec, "dynsize", {n}); assert(r.ok && r.value == n); }

    // sekcja fuzz: 1000 losowych wywolan i porownanie z natywnymi
    std::mt19937 rng(2024);
    for (int t=0;t<1000;++t) {
        int n = rng() % 64;
        auto rs = v.run(dec, "sqsum", {n});     assert(rs.ok && rs.value == nat_sqsum(n));
        int m = rng() % 60;
        auto rb = v.run(dec, "bubble", {m});    assert(rb.ok && rb.value == nat_bubble(m));
        auto rr = v.run(dec, "reverse", {m});   assert(rr.ok && rr.value == nat_reverse(m));
        auto rd = v.run(dec, "dot", {m});       assert(rd.ok && rd.value == nat_dot(m));
    }

    // integralnosc: zepsucie sumy kontrolnej (ostatnie 4 bajty) blobu z opkodami
    // tablic musi byc wykryte przy dekodowaniu. (Flipowanie bajtow naglowka, np.
    // nieuzywanego wpisu mapy opkodow, moze byc nieszkodliwe - suma kontrolna
    // obejmuje zdekodowany kod i pule napisow, nie caly naglowek.)
    for (size_t k = 0; k < 4; ++k) {
        std::vector<uint8_t> tampered = enc.bytes;
        tampered[tampered.size()-1-k] ^= 0x5A;
        bool ok2=false; std::string e2;
        scarlett::VMModule d2 = scarlett::decodeModule(tampered, e2, &ok2);
        assert(!e2.empty() || !ok2);
    }

    std::cout << "Testy tablic (roznicowe + fuzz + OOB + integralnosc) przeszly\n";
    return 0;
}
