# Scarlett VM

[![CI](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml)[![Build](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml)[![Latest release](https://img.shields.io/github/v/release/stasix-zsk/scarlett?include_prereleases&label=latest)](https://github.com/stasix-zsk/scarlett/releases/latest)[![CodeQL](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml)

Obfuskator kodu C++ oparty na maszynie wirtualnej (rdzeń M4).

## Budynek

Windows (Visual Studio 2022, z PowerShell w katalogu projektu):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
ctest --test-dir build -C Release
```

Dane wyjściowe kompilacji są umieszczane w`build\Release\`(w tym`scarlett.exe`I`scarlett_runtime.lib`).
Uruchamiając cokolwiek z katalogu projektu w PowerShell, pamiętaj o`.\`przedrostek przed ścieżką
(np.`.\build\Release\scarlett.exe`, nie`build\Release\scarlett.exe`) — bez tego PowerShell może
czasami spróbuj potraktować pierwszy komponent ścieżki jako nazwę modułu do zaimportowania.

## Użycie — generowanie wersji chronionej

```powershell
.\build\Release\scarlett.exe --input examples\demo.cpp --protect mul,factorial --outdir out --seed 42
.\build\Release\scarlett.exe --input examples\more.cpp --protect fib,sum,max2 --outdir out --seed 42
```

Każde wywołanie generuje trzy pliki w formacie`out`falcówka:`<name>.protected.cpp`,`<name>.scarlett`,`<name>.meta`.
The`.scarlett`I`.meta`pliki stanowią jedynie podgląd/metadane zaszyfrowanego bloku — w celu uruchomienia programu
the`.protected.cpp`wystarczy sam plik, ponieważ zaszyfrowany kod bajtowy jest osadzony bezpośrednio w jego kodzie
jako statyczna tablica bajtów.

## Uruchamianie wersji chronionej

`<name>.protected.cpp`nie jest samowystarczalny — woła`scarlett::scarlett_call_blob`z`scarlett_runtime`biblioteka, więc musi być z nią połączona (tak jak w`CMakeLists.txt`Do`scarlett_runtime`/`scarlett`).

Projekt zapewnia już warunkowe cele CMake dla przykładów w`examples/`:`demo_protected`(z`out/demo.protected.cpp`),`more_protected`(z`out/more.protected.cpp`),`strings_protected`(z`out/strings.protected.cpp`) I`arrays_protected`(z`out/arrays.protected.cpp`). Pojawiają się w kompilacji dopiero po
odpowiedni`.protected.cpp`plik został wygenerowany i projekt został ponownie skonfigurowany:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
.\build\Release\demo_protected.exe
.\build\Release\more_protected.exe
```

Ważne: zwykły`cmake --build`nie wystarczy po wygenerowaniu nowego`.protected.cpp`plik —
musisz najpierw powtórzyć`cmake -S . -B build ...`aby CMake zauważył nowy plik i dodał kompilację
cel dla niego.

Dla porównania z wersją niezabezpieczoną (dowód, że zaciemnianie nie zmienia wyniku):

```powershell
cl /std:c++17 /EHsc examples\demo.cpp /Fe:demo_original.exe
.\demo_original.exe
```

(wymaga uruchomienia z „Developer PowerShell dla VS 2022”, aby`cl`jest rozpoznawany).

Aby dodać ochronę innego własnego pliku źródłowego, dodaj pasujący cel warunkowy w`CMakeLists.txt`(`add_executable(<name>_protected out/<name>.protected.cpp)`+`target_link_libraries(... PRIVATE scarlett_runtime)`) — istniejące cele są zakodowane na stałe
dla`demo`I`more`, nie są generowane automatycznie dla dowolnych nazw plików.

## Testy

Uruchom cały pakiet za pomocą`ctest --test-dir build -C Release --output-on-failure`(lub przeciw`build-debug`, gdzie aktywne są również asercje wewnętrzne). Testuj pliki binarne:

-   `scarlett_tests`– Podstawy maszyn wirtualnych, rekurencja, kontrola sabotażu/integralności
-   `scarlett_diff_tests`– zgodność różnicowa z natywnym C++ dla pętli i arytmetyki
-   `scarlett_fuzz_tests`– 1000 losowych iteracji różnicowych
-   `scarlett_for_tests`–`for`opuszczanie i wykonywanie pętli (puste klauzule,`break`/`continue`, fuks)
-   `scarlett_string_tests`– podstawowe operacje na stringach i ABI na stringach
-   `scarlett_string_ext_tests`– rozszerzony podzbiór stringów/znaków: indeksowanie, porządkowanie leksykograficzne,
    mutacja miejscowa, metody (`length`/`size`/`empty`/`at`/`substr`/`append`/`push_back`/`clear`/`front`/`back`),`int`/`char`poufność,`+=`, semantyka wartości, trampoliny ABI, integralność sabotażu
-   `scarlett_array_tests`– tablice`int[]`: zgodność różnicowa z natywnym C++ (wypełnienie/suma,
    sortowanie bąbelkowe, odwracanie w miejscu, iloczyn skalarny dwóch tablic), inicjalizacja klamrowa`int a[]={...}`, jawny rozmiar`int a[N]`i dynamiczny`int a[n]`,`len(a)`/`a.size()`, zachowanie poza zakresem (odczyt/zapis), fuzz 1000 iteracji oraz integralność sumy kontrolnej
-   `scarlett_control_tests`–`do-while`,`break`I`continue`przepływ kontrolny
-   `scarlett_subset_ext_tests`– szerszy obsługiwany podzbiór:`if`/`else-if`łańcuchy, arytmetyka,
    operatory porównania, logiczne i bitowe (`&`,`|`,`^`), przypisania złożone, zagnieżdżone pętle,
    wczesne powroty, rekurencja i rekurencja wzajemna,`bool`/`char`/`void`funkcje, arytmetyka znaków,
    zaciśnięte granice indeksu/substr (rozmyte), metody łańcuchowe, w tym ucieczki`\0`
-   `scarlett_unsupported_tests`– testy na ujemnej granicy (konstrukcje spoza podzbioru kończą się niepowodzeniem
    czysto zamiast błędnej kompilacji): analizuj błędy wskaźników/odniesień, zmiennoprzecinkowych,`++`/`--`,`const`,`switch`, lokalny`struct`/`class`, trójskładnikowy`?:`, odlewy,`sizeof`, przecinek
    operator, lambdy,`goto`, zmienne globalne; obniżanie błędów dla przesunięć, string`-`/`*`/`/`/`%`operatory /logiczne/bitowe, operatory jednoargumentowe na ciągach znaków, nieznane lub niewłaściwie użyte metody
    (`find`,`insert`,`erase`,`replace`,`pop_back`,`resize`,`compare`,`c_str`, zła arność),
    cele przypisania inne niż lwartości, oraz`break`/`continue`pętle zewnętrzne; błędy wykonania dla nieznanych
    funkcje (m.in`std::`-nazwy kwalifikowane) i dzielenie/modulo przez zero

## Luneta M4

Obsługiwany podzbiór C++: int/bool/void/char/string oraz lokalne tablice`int[]`, arytmetyczny, bitowy (`&`,`|`,`^`) i
porównania (w tym porządkowanie ciągów leksykograficznych), przypisania złożone, zmienne lokalne,
if/else-if, podczas, do-while, for, przerwa, kontynuacja, wywołania funkcji, powrót, rekurencja (w tym
wzajemna rekurencja). Funkcje chronione działają kompleksowo poprzez ABI (argumenty i wynik) oraz
zwróć ten sam wynik, co wersja natywna.

Konstrukcje spoza tego podzbioru (wskaźniki/referencje, zmiennoprzecinkowe,`++`/`--`,`const`,`switch`,`struct`/`class`, trójskładnikowy`?:`, odlewy,`sizeof`, operator przecinka, lambdy, wartości globalne, przesunięcia,
nieobsługiwane operatory/metody łańcuchowe, przypisanie inne niż l-wartość,`break`/`continue`pętle zewnętrzne).
odrzucony z powodu błędu w czasie analizy/obniżania lub całkowicie niepowodzeniem w czasie wykonywania dla nieznanych funkcji i
dzielenie przez zero; Widzieć`scarlett_unsupported_tests`.

### Smyczki

The`string`typ (zapisany jako`string`Lub`std::string`) i`char`typu są pierwszej klasy — oni
praca dla zmiennych lokalnych, parametrów i wartości zwracanych chronionych funkcji. Obsługiwane operacje:

-   literały łańcuchowe`"abc"`(ucieka`\n \t \r \0 \\ \"`) i literały znakowe`'a'`(te same ucieczki),
-   połączenie z`+`; Poufność`int`/`bool`/`char`z ciągiem konwertuje wartość na tekst
    (`int`/`bool`dziesiętny,`char`pojedynczy znak), np.`"n=" + 5`->`"n=5"`,
-   równość`==`/ nierówność`!=`(wynik`bool`/`int`) i uporządkowanie leksykograficzne`<`,`>`,`<=`,`>=`,
-   długość przez`len(s)`/`length(s)`/`size(s)`lub metody`s.length()`/`s.size()`,
-   indeksowanie/znaki:`s[i]`czyta A`char`,`s[i] = c`mutuje pozycję (semantyka wartości —
    kopie są niezależne), z`char`arytmetyka/porównania (`r[i] - 32`,`c >= 'a'`),
-   mutacja miejscowa:`s += x`,`s.append(x)`,`s.push_back(c)`,`s.clear()`,
-   wywołania w stylu metody:`s.length()`,`s.size()`,`s.empty()`,`s.at(i)`,`s.substr(pos[, len])`,`s.front()`,`s.back()`(te same nazwy działają również jako funkcje darmowe, np.`substr(s, 1, 3)`),
-   wartości char uczestniczą w ABI jako zwykłe liczby całkowite (w formacie`ints[]`gdy podpis również używa ciągów znaków).

Indeksowanie i zaciskanie mutacji w pozycjach poza zakresem (czytaj wydajności`0`, zapis jest niemożliwy); podciąg
pozycje są zaciśnięte, a pominięta długość biegnie do końca sznurka. Ukryte`int`/`char`/`bool`→konwersje ciągów w`+`i porównanie to rozszerzenia podzbioru Scarlett.

Przykład (`examples/strings.cpp`I`tests/test_string_ext.cpp`):

```cpp
[[vm_protect]] std::string join(std::string a, std::string b) {
    return a + "/" + b;                          // concatenation + literal
}
[[vm_protect]] int same(std::string a, std::string b) {
    if (a == b) return 1;                        // equality
    return 0;
}
[[vm_protect]] std::string upper(std::string s) {
    std::string r = s;
    for (int i = 0; i < r.length(); i = i + 1) {
        if (r[i] >= 'a' && r[i] <= 'z') r[i] = r[i] - 32;  // indexing + char arithmetic + mutation
    }
    return r;
}
[[vm_protect]] std::string label(int n, std::string s) {
    s += n;                                      // += with int->string conversion
    return s.substr(0, 3).append("!");           // substr + method-style mutation
}
```

`len(s)`oraz metody wbudowane (`empty`,`at`,`substr`,`append`,`push_back`,`clear`,`front`,`back`) są wbudowane w maszyny wirtualne — plik źródłowy korzystający z nich kompiluje się natywnie dopiero po zaciemnieniu (wewnątrz
funkcją chronioną, są one zastępowane kodem bajtowym). Funkcje, których podpis zawiera ciąg znaków
rozszerzony ABI (`scarlett_call_blob_str`/`ints[]`+`strs[]`wariant), jak opisano powyżej.

### Tablice

Wewnątrz funkcji chronionych obsługiwane są lokalne tablice`int[]`. Obsługiwane operacje:

-   deklaracja z jawnym rozmiarem`int a[N];`(elementy początkowo wyzerowane), gdzie`N`może być
    stałą lub dowolnym wyrażeniem`int`w czasie wykonania (`int a[n];`– rozszerzenie Scarlett ponad standardowy C++),
-   inicjalizacja klamrowa`int a[] = {1, 2, 3};`(rozmiar wywnioskowany) oraz`int a[5] = {1, 2};`(pozostałe elementy wyzerowane),
-   odczyt elementu`a[i]`oraz zapis w miejscu`a[i] = v`,
-   długość przez`len(a)`/`size(a)`lub metodę`a.size()`.

Tablice mają semantykę referencji: zapis`a[i] = v`mutuje tablicę w miejscu (nie ma kopiowania
tablicy). Dostęp poza zakresem jest bezpieczny — odczyt zwraca`0`, a zapis jest pomijany, więc
chroniony kod nigdy nie czyta ani nie psuje pamięci poza granicami. Tablice są wyłącznie lokalne w
funkcji; nie są (jeszcze) przekazywane przez ABI jako parametry ani wartości zwracane. W runtime VM
stoją za nimi odrębna sterta tablic (niezależna od sterty napisów) oraz opkody
`ANEW`/`AGET`/`ASET`/`ALEN`(format bajtkodu`v3`).

Przykład (`examples/arrays.cpp`I`tests/test_array.cpp`):

```cpp
[[vm_protect]] int suma(int n) {
    int a[64];
    for (int i = 0; i < n; i = i + 1) a[i] = i * i;   // zapis
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + a[i];   // odczyt
    return s;
}

[[vm_protect]] int iloczyn_skalarny(int n) {
    int a[] = {1, 2, 3, 4, 5, 6, 7, 8};               // inicjalizacja klamrowa
    int b[] = {8, 7, 6, 5, 4, 3, 2, 1};
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + a[i] * b[i];
    return s;
}
```

Ponieważ przykład używa tablic C o stałym rozmiarze i zwykłego indeksowania, kompiluje się i daje
identyczny wynik zarówno natywnie, jak i po obfuskacji. (`len(a)`/`a.size()`działają w podzbiorze VM,
ale nie na natywnej tablicy C, dlatego przykład przekazuje długości jawnie.)

## Buduj rurociągi

-   **Stabilny**: Wydanie opiera się na`main`i tagi z opublikowanymi wersjami wersji.
-   **Nietrwały**: Debugowanie opiera się na żądaniach ściągnięcia i gałęziach funkcji przesłanych jako
    Artefakty CI bez tworzenia wersji.

## Wydania i tagi

Przepływy pracy GitHub Actions działają niestabilnie`latest`zaktualizowano tag/wydanie
przy każdym udanym naciśnięciu`main`. To wydanie zawsze zawiera świeżo zbudowane
pliki binarne dla systemów Linux, Windows i macOS. Wersjonowane`vX.Y.Z`tagi są stabilne
kanał wydania.

Wersjonowany tag wydania (`vX.Y.Z`) jest tworzony zamiast tego w przypadku wypychania lub kompilacji
uruchom z parametrami wydania:

-   umieścić`[release]`w komunikacie zatwierdzenia (lub zmień`VERSION`), Lub
-   uruchom**Zbudować**przepływ pracy ręcznie za pomocą`release`włączone i opcjonalnie a`version`, Lub
-   uruchom**Etykietka**przepływ pracy z wyraźnym tagiem, takim jak`v1.2.3`.

Wersjonowane wydania publikują również skompilowane pliki binarne dla wszystkich platform, a nie tylko
archiwa źródłowe wygenerowane przez GitHub.

## Licencja

Ten projekt jest objęty licencją PolyForm Perimeter License 1.0.0. Widzieć[LICENCJA](LICENSE).
Copyright (c) 2026 Edmund Kavu and Stanisław Gilewski.
