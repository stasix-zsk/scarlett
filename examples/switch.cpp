// examples/switch.cpp: demonstracja instrukcji switch/case/default w funkcji
// chronionej. Po obfuskacji (scarlett --protect grade) cialo 'grade' zamienia
// sie w wywolanie VM, a wynik pozostaje identyczny jak natywnie.
#include <cstdio>

// Zwraca ocene opisowa jako liczbe punktow, z przechodzeniem (fallthrough)
// i etykieta default. Chroniona: kompilowana do zaszyfrowanego bajtkodu VM.
[[vm_protect]] int grade(int score) {
    int band = score / 10;
    int pts = 0;
    switch (band) {
        case 10:
        case 9:
            pts = 5;        // 90-100: celujacy
            break;
        case 8:
            pts = 4;        // 80-89: bardzo dobry
            break;
        case 7:
            pts = 3;        // 70-79: dobry
            break;
        case 6:
            pts = 2;        // 60-69: dostateczny
            break;
        default:
            pts = 1;        // ponizej 60: niedostateczny
    }
    return pts;
}

int main() {
    for (int s = 0; s <= 100; s = s + 10) {
        printf("score %3d -> %d pkt\n", s, grade(s));
    }
    return 0;
}
