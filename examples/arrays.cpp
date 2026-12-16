// arrays.cpp: przykladowy plik wejsciowy dla scarlett - pokazuje obsluge
// tablic int[] w chronionych funkcjach: deklaracja int a[N], inicjalizacja
// klamrowa int a[]={...}, odczyt/zapis a[i] oraz praca w petlach (suma,
// maksimum, sortowanie, odwracanie, iloczyn skalarny). Uzyte konstrukcje sa
// poprawnym C++ (tablice o stalym rozmiarze), wiec plik kompiluje sie zarowno
// natywnie, jak i po obfuskacji - wynik jest identyczny.
//
// Uwaga: tablice sa lokalne w funkcji chronionej. Wbudowane len(a)/a.size()
// dziala w podzbiorze VM, ale nie dla natywnej tablicy C, dlatego dlugosci
// przekazujemy tu jawnie (by przyklad kompilowal sie takze natywnie).
#include <iostream>

[[vm_protect]] int suma(int n) {
    int a[64];
    for (int i = 0; i < n; i = i + 1) a[i] = i * i;
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + a[i];
    return s;
}

[[vm_protect]] int maksimum(int n) {
    int a[64];
    for (int i = 0; i < n; i = i + 1) a[i] = (i * 37 + 11) % 100;
    int best = a[0];
    for (int i = 1; i < n; i = i + 1) if (a[i] > best) best = a[i];
    return best;
}

[[vm_protect]] int posortowana_mediana(int n) {
    int a[64];
    for (int i = 0; i < n; i = i + 1) a[i] = (n - i) * 7 % 101;
    // sortowanie babelkowe rosnaco
    for (int i = 0; i < n; i = i + 1) {
        for (int j = 0; j + 1 < n - i; j = j + 1) {
            if (a[j] > a[j + 1]) {
                int t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
            }
        }
    }
    return a[n / 2];
}

[[vm_protect]] int iloczyn_skalarny(int n) {
    int a[] = {1, 2, 3, 4, 5, 6, 7, 8};
    int b[] = {8, 7, 6, 5, 4, 3, 2, 1};
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + a[i] * b[i];
    return s;
}

int main() {
    std::cout << suma(10) << "\n";                 // 0+1+4+...+81 = 285
    std::cout << maksimum(20) << "\n";
    std::cout << posortowana_mediana(15) << "\n";
    std::cout << iloczyn_skalarny(8) << "\n";       // 1*8+2*7+...+8*1 = 120
    return 0;
}
