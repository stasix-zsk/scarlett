# Scarlett VM

[![CI](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml)[![Build](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml)[![Latest release](https://img.shields.io/github/v/release/stasix-zsk/scarlett?include_prereleases&label=latest)](https://github.com/stasix-zsk/scarlett/releases/latest)[![CodeQL](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml)

Ein C++-Code-Obfuscator basierend auf einer virtuellen Maschine (M4-Kern).

## Gebäude

Windows (Visual Studio 2022, aus PowerShell im Projektverzeichnis):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
ctest --test-dir build -C Release
```

Build-Ausgaben werden eingefügt`build\Release\`(einschließlich`scarlett.exe`Und`scarlett_runtime.lib`).
Wenn Sie etwas aus dem Projektverzeichnis in PowerShell ausführen, denken Sie daran`.\`Präfix vor dem Pfad
(z.B.`.\build\Release\scarlett.exe`, nicht`build\Release\scarlett.exe`) – ohne PowerShell möglicherweise
Versuchen Sie gelegentlich, die erste Pfadkomponente als zu importierenden Modulnamen zu behandeln.

## Verwendung – Generieren einer geschützten Version

```powershell
.\build\Release\scarlett.exe --input examples\demo.cpp --protect mul,factorial --outdir out --seed 42
.\build\Release\scarlett.exe --input examples\more.cpp --protect fib,sum,max2 --outdir out --seed 42
```

Jeder Aufruf generiert drei Dateien im`out`Ordner:`<name>.protected.cpp`,`<name>.scarlett`,`<name>.meta`.
Der`.scarlett`Und`.meta`Dateien sind nur eine Vorschau/Metadaten des verschlüsselten Blocks – um das Programm auszuführen
die`.protected.cpp`Die Datei allein reicht aus, da der verschlüsselte Bytecode direkt in ihren Code eingebettet ist
als statisches Byte-Array.

## Ausführen der geschützten Version

`<name>.protected.cpp`ist nicht in sich geschlossen – es ruft`scarlett::scarlett_call_blob`aus dem`scarlett_runtime`Bibliothek, also muss es damit verlinkt werden (genau wie in`CMakeLists.txt`für`scarlett_runtime`/`scarlett`).

Das Projekt stellt bereits bedingte CMake-Ziele für die Beispiele in bereit`examples/`:`demo_protected`(aus`out/demo.protected.cpp`),`more_protected`(aus`out/more.protected.cpp`),`strings_protected`(aus`out/strings.protected.cpp`),`arrays_protected`(aus`out/arrays.protected.cpp`) Und`switch_protected`(aus`out/switch.protected.cpp`).
Sie erscheinen im Build erst nach dem
entsprechend`.protected.cpp`Datei wurde generiert und das Projekt neu konfiguriert:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
.\build\Release\demo_protected.exe
.\build\Release\more_protected.exe
```

Wichtig: eine Ebene`cmake --build`reicht nach der Generierung eines neuen nicht aus`.protected.cpp`Datei –
Sie müssen es zuerst erneut ausführen`cmake -S . -B build ...`damit CMake die neue Datei erkennt und einen Build hinzufügt
Ziel dafür.

Zum Vergleich mit der ungeschützten Version (Beweis, dass die Verschleierung das Ergebnis nicht verändert):

```powershell
cl /std:c++17 /EHsc examples\demo.cpp /Fe:demo_original.exe
.\demo_original.exe
```

(Erfordert die Ausführung von „Developer PowerShell für VS 2022“, damit`cl`wird erkannt).

Um Schutz für eine andere eigene Quelldatei hinzuzufügen, fügen Sie ein passendes bedingtes Ziel hinzu`CMakeLists.txt`(`add_executable(<name>_protected out/<name>.protected.cpp)`+`target_link_libraries(... PRIVATE scarlett_runtime)`) – die vorhandenen Ziele sind fest codiert
für`demo`Und`more`, wird für beliebige Dateinamen nicht automatisch generiert.

## Tests

Führen Sie die gesamte Suite mit aus`ctest --test-dir build -C Release --output-on-failure`(oder dagegen`build-debug`, wo auch interne Behauptungen aktiv sind). Binärdateien testen:

-   `scarlett_tests`– VM-Grundlagen, Rekursion, Manipulations-/Integritätsprüfungen
-   `scarlett_diff_tests`– Differenzielle Übereinstimmung mit nativem C++ für Schleifen und Arithmetik
-   `scarlett_fuzz_tests`– 1000 randomisierte Differentialiterationen
-   `scarlett_for_tests`–`for`Schleifenabsenkung und -ausführung (leere Klauseln,`break`/`continue`, Flaum)
-   `scarlett_string_tests`– Grundlegende String-Operationen und String-ABI
-   `scarlett_string_ext_tests`– erweiterte String/Char-Teilmenge: Indizierung, lexikografische Sortierung,
    In-Place-Mutation, Methoden (`length`/`size`/`empty`/`at`/`substr`/`append`/`push_back`/`clear`/`front`/`back`),`int`/`char`Vertraulichkeit,`+=`, Wertesemantik, ABI-Trampoline, Manipulationsintegrität
-   `scarlett_string_escapes_tests`– Escape-Sequenzen in String-/Char-Literalen (einfach, hexadezimal).`\xHH`,
    oktal`\ooo`), eingebettete NUL-Bytes und sicherer Index außerhalb des Bereichs/`substr`Spannen
-   `scarlett_array_tests`–`int[]`Arrays: Differenzielle Übereinstimmung mit nativem C++ (Füllung/Summe,
    Blasensortierung, In-Place-Reverse, Skalarprodukt über zwei Arrays), Klammerinitialisierung`int a[]={...}`,
    explizit`int a[N]`und dynamisch`int a[n]`Größe,`len(a)`/`a.size()`, Lese-/Schreibzugriff außerhalb des Bereichs
    Verhalten, 1000-Iteration-Fuzz und Manipulationsintegrität
-   `scarlett_control_tests`–`do-while`,`break`Und`continue`Kontrollfluss
-   `scarlett_switch_tests`–`switch`/`case`/`default`: Differenzielle Übereinstimmung mit nativem C++
    (Versand, Fallthrough,`break`Ende des Absturzes,`switch`innerhalb einer Schleife wo`break`beendet die`switch`während`continue`zielt auf die Schleife ab,`switch`An`char`, verschachtelt`switch`, nur Standard und
    no-match-without-default), 1000-Iteration-Fuzz und Manipulationsintegrität
-   `scarlett_subset_ext_tests`– breitere unterstützte Teilmenge:`if`/`else-if`Ketten, Arithmetik,
    Vergleich, logische und bitweise Operatoren (`&`,`|`,`^`), zusammengesetzte Zuweisungen, verschachtelte Schleifen,
    frühe Rückkehr, Rekursion und gegenseitige Rekursion,`bool`/`char`/`void`Funktionen, char-Arithmetik,
    geklemmte Index-/Substr-Grenzen (fuzzed), verkettete Methoden, Escapes einschließlich`\0`
-   `scarlett_unsupported_tests`– Negative Grenztests (Konstrukte außerhalb der Teilmenge schlagen fehl
    sauber statt falsch kompilieren): Analysefehler für Zeiger/Referenzen, Gleitkomma,`++`/`--`,`const`, lokal`struct`/`class`, ternär`?:`, Abgüsse,`sizeof`, Komma
    Operator, Lambdas,`goto`, globale Variablen; Absenkfehler für Schichten, Zeichenfolge`-`/`*`/`/`/`%`/logische/bitweise Operatoren, unäre Operatoren für Zeichenfolgen, unbekannte oder missbrauchte Methoden
    (`find`,`insert`,`erase`,`replace`,`pop_back`,`resize`,`compare`,`c_str`, falsche Arität),
    Nicht-Wert-Zuweisungsziele und`break`/`continue`Außenschlaufen; Laufzeitfehler für unbekannt
    Funktionen (inkl`std::`-qualifizierte Namen) und Division/Modulo durch Null

## M4-Zielfernrohr

Unterstützte C++-Teilmenge: int/bool/void/char/string und local`int[]`Arrays, Arithmetik, bitweise
(`&`,`|`,`^`) und Vergleiche (einschließlich lexikografischer Zeichenfolgenreihenfolge), zusammengesetzte Zuweisungen,
lokale Variablen, if/else-if, while, do-while, for, switch/case/default (mit Fallthrough), break,
Weiter, Funktionsaufrufe, Rückkehr, Rekursion (einschließlich gegenseitiger Rekursion). Geschützte Funktionen funktionieren durchgängig über die ABI
(Argumente und Ergebnis) und geben das gleiche Ergebnis wie die native Version zurück.

Konstrukte außerhalb dieser Teilmenge (Zeiger/Referenzen, Gleitkomma,`++`/`--`,`const`,`struct`/`class`, ternär`?:`, Abgüsse,`sizeof`, Kommaoperator, Lambdas, Globals, Verschiebungen,
nicht unterstützte String-Operatoren/-Methoden, Nicht-L-Wert-Zuweisung,`break`/`continue`Außenschleifen) sind
mit einem Fehler zum Parse-/Verringerungszeitpunkt abgelehnt oder zur Laufzeit für unbekannte Funktionen sauber fehlgeschlagen und
Division durch Null; sehen`scarlett_unsupported_tests`.

### Saiten

Der`string`Typ (geschrieben als`string`oder`std::string`) und die`char`Typ sind erstklassig – sie
Arbeit für lokale Variablen, Parameter und Rückgabewerte geschützter Funktionen. Unterstützte Operationen:

-   String-Literale`"abc"`und char-Literale`'a'`mit Fluchten`\n \t \r \a \b \f \v \\ \" \' \?`,
    hex`\xHH...`und oktal`\ooo`(`\0`ist das NUL-Byte); Eingebettete NUL-Bytes bleiben erhalten
    (Länge zählt sie),
-   Verkettung mit`+`; Vertraulichkeit`int`/`bool`/`char`mit einer Zeichenfolge wandelt den Wert in Text um
    (`int`/`bool`dezimal,`char`ein einzelnes Zeichen), z.B.`"n=" + 5`->`"n=5"`,
-   Gleichwertigkeit`==`/ Ungleichheit`!=`(Ergebnis`bool`/`int`) und lexikografische Ordnung`<`,`>`,`<=`,`>=`,
-   Länge über`len(s)`/`length(s)`/`size(s)`oder Methoden`s.length()`/`s.size()`,
-   Indizierung/Zeichen:`s[i]`liest a`char`,`s[i] = c`mutiert eine Position (Wertsemantik –
    Kopien sind unabhängig), mit`char`Arithmetik/Vergleiche (`r[i] - 32`,`c >= 'a'`),
-   In-Place-Mutation:`s += x`,`s.append(x)`,`s.push_back(c)`,`s.clear()`,
-   Aufrufe im Methodenstil:`s.length()`,`s.size()`,`s.empty()`,`s.at(i)`,`s.substr(pos[, len])`,`s.front()`,`s.back()`(Die gleichen Namen funktionieren auch als freie Funktionen, z. B.`substr(s, 1, 3)`),
-   char-Werte nehmen als einfache Ganzzahlen am ABI teil (in`ints[]`wenn eine Signatur auch Strings verwendet).

Indizierung und Mutation klemmen Positionen außerhalb des Bereichs (Leseausbeuten).`0`, schreiben ist ein No-Op); Teilzeichenfolge
Positionen werden geklemmt und eine ausgelassene Länge läuft bis zum Ende der Saite. Das Implizite`int`/`char`/`bool`→String-Konvertierungen in`+`und Vergleich sind Scarlett-Teilmengenerweiterungen.

Beispiel (`examples/strings.cpp`Und`tests/test_string_ext.cpp`):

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

`len(s)`und die eingebaute Methode (`empty`,`at`,`substr`,`append`,`push_back`,`clear`,`front`,`back`) sind VM-Integrationen – eine Quelldatei, die sie verwendet, wird erst nach der Verschleierung (innerhalb) nativ kompiliert
eine geschützte Funktion werden sie durch Bytecode ersetzt). Funktionen, deren Signatur eine Zeichenfolge enthält, verwenden
der erweiterte ABI (`scarlett_call_blob_str`/ Die`ints[]`+`strs[]`Variante), wie oben beschrieben.

### Arrays

Lokal`int[]`Arrays werden innerhalb geschützter Funktionen unterstützt. Unterstützte Operationen:

-   Deklaration mit einer expliziten Größe`int a[N];`(die Elemente beginnen auf Null), wo`N`kann ein sein
    konstant oder eine beliebige Laufzeit`int`Ausdruck (`int a[n];`, eine Scarlett-Erweiterung gegenüber Standard-C++),
-   Klammerinitialisierung`int a[] = {1, 2, 3};`(Größe abgeleitet) und`int a[5] = {1, 2};`(verbleibend
    Elemente auf Null gesetzt),
-   Element gelesen`a[i]`und In-Place-Schreiben`a[i] = v`,
-   Länge über`len(a)`/`size(a)`oder die Methodenform`a.size()`.

Arrays haben eine Referenzsemantik: Schreiben`a[i] = v`mutiert das Array an Ort und Stelle (es gibt kein Array).
kopieren). Zugriffe außerhalb des Bereichs sind sicher – ein Lesevorgang ergibt`0`und ein Schreibvorgang ist ein No-Op-Code, also geschützter Code
liest oder beschädigt den Speicher niemals außerhalb der Grenzen. Arrays sind nur funktionslokal; das sind sie (noch) nicht
werden als Parameter oder Rückgabewerte über die ABI übergeben. Sie werden durch einen dedizierten Array-Heap-In unterstützt
die VM-Laufzeit, getrennt vom String-Heap, über die`ANEW`/`AGET`/`ASET`/`ALEN`Opcodes (Bytecode
formatieren`v3`).

Beispiel (`examples/arrays.cpp`Und`tests/test_array.cpp`):

```cpp
[[vm_protect]] int suma(int n) {
    int a[64];
    for (int i = 0; i < n; i = i + 1) a[i] = i * i;   // write
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + a[i];   // read
    return s;
}

[[vm_protect]] int iloczyn_skalarny(int n) {
    int a[] = {1, 2, 3, 4, 5, 6, 7, 8};               // brace init
    int b[] = {8, 7, 6, 5, 4, 3, 2, 1};
    int s = 0;
    for (int i = 0; i < n; i = i + 1) s = s + a[i] * b[i];
    return s;
}
```

Da das Beispiel C-Arrays fester Größe und einfache Indizierung verwendet, wird es identisch kompiliert und ausgeführt
ob nativ oder nach Verschleierung erstellt. (`len(a)`/`a.size()`Arbeiten Sie in der VM-Teilmenge, jedoch nicht an einem
natives C-Array, daher übergibt das Beispiel Längen explizit.)

### Schalten

`switch`/`case`/`default`Anweisungen werden in geschützten Funktionen mit Standard-C++ unterstützt
Semantik: Der Schalterwert wird einmal ausgewertet und mit jedem abgeglichen`case`Etikett (Ganzzahl/`char`Konstanten) und die Steuerung gibt die passende Klausel ein – oder`default`(was in jedem erscheinen kann
Position) oder über die hinaus`switch`wenn nichts übereinstimmt und es keine gibt`default`. Die Hinrichtung fällt
von einem Satz zum nächsten durchgehen, es sei denn a`break`beendet es. A`break`verlässt den nächstgelegenen
umschließend`switch`oder Schleife; A`continue`in einem`switch`zielt auf die umschließende Schleife ab, wie in C++.`switch`wird auf die vorhandenen Vergleichs-/Verzweigungs-Opcodes reduziert, sodass kein neuer Bytecode erforderlich ist und dies auch nicht der Fall ist
Ändern Sie das Bytecode-Format.

Beispiel (`examples/switch.cpp`Und`tests/test_switch.cpp`):

```cpp
[[vm_protect]] int grade(int score) {
    int pts = 0;
    switch (score / 10) {
        case 10:
        case 9:  pts = 5; break;   // grouped labels (fallthrough into the shared body)
        case 8:  pts = 4; break;
        case 7:  pts = 3; break;
        case 6:  pts = 2; break;
        default: pts = 1;          // below 60
    }
    return pts;
}
```

## Bauen Sie Pipelines

-   **Stabil**: Release baut auf auf`main`und Tags, mit veröffentlichten versionierten Versionen.
-   **Instabil**: Debug-Builds auf Pull-Requests und Feature-Branches, hochgeladen als
    CI-Artefakte, ohne ein Release zu erstellen.

## Veröffentlichungen und Tags

Die GitHub Actions-Workflows laufen weiterhin instabil`latest`Tag/Release aktualisiert
bei jedem erfolgreichen Vorstoß`main`. Diese Version enthält immer frisch erstellte Dateien
Binärdateien für Linux, Windows und macOS. Versioniert`vX.Y.Z`Tags sind die stabilen
Release-Kanal.

Ein versioniertes Release-Tag (`vX.Y.Z`) wird stattdessen erstellt, wenn ein Push oder Build ausgeführt wird
Mit Release-Parametern ausführen:

-   setzen`[release]`in der Commit-Nachricht (oder change`VERSION`), oder
-   Führen Sie die aus**Bauen**Workflow manuell mit`release`aktiviert und optional a`version`, oder
-   Führen Sie die aus**Tag**Workflow mit einem expliziten Tag wie`v1.2.3`.

Versionierte Versionen veröffentlichen auch die kompilierten Binärdateien für alle Plattformen, nicht nur
die von GitHub generierten Quellarchive.

## Lizenz

Dieses Projekt ist unter der PolyForm Perimeter License 1.0.0 lizenziert. Sehen[LIZENZ](LICENSE).
Copyright (c) 2026 Edmund Kavu und Stanisław Gilewski.

## Gemeinschaft

Für die Teilnahme gelten unsere[Verhaltenskodex](CODE_OF_CONDUCT.md).
