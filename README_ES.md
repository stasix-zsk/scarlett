# Scarlett VM

[![CI](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml)[![Build](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml)[![Latest release](https://img.shields.io/github/v/release/stasix-zsk/scarlett?include_prereleases&label=latest)](https://github.com/stasix-zsk/scarlett/releases/latest)[![CodeQL](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml)

Un ofuscador de código C++ basado en una máquina virtual (núcleo M4).

## Edificio

Windows (Visual Studio 2022, desde PowerShell en el directorio del proyecto):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
ctest --test-dir build -C Release
```

Las salidas de la compilación se colocan en`build\Release\`(incluido`scarlett.exe`y`scarlett_runtime.lib`).
Al ejecutar cualquier cosa desde el directorio del proyecto en PowerShell, recuerde el`.\`prefijo antes de la ruta
(por ej.`.\build\Release\scarlett.exe`, no`build\Release\scarlett.exe`) — sin él, PowerShell puede
De vez en cuando intente tratar el primer componente de ruta como un nombre de módulo para importar.

## Uso: generar una versión protegida

```powershell
.\build\Release\scarlett.exe --input examples\demo.cpp --protect mul,factorial --outdir out --seed 42
.\build\Release\scarlett.exe --input examples\more.cpp --protect fib,sum,max2 --outdir out --seed 42
```

Cada invocación genera tres archivos en el`out`carpeta:`<name>.protected.cpp`,`<name>.scarlett`,`<name>.meta`.
El`.scarlett`y`.meta`Los archivos son solo una vista previa/metadatos del bloque cifrado: para ejecutar el programa.
el`.protected.cpp`El archivo por sí solo es suficiente, porque el código de bytes cifrado está incrustado directamente en su código.
como una matriz de bytes estática.

## Ejecutando la versión protegida

`<name>.protected.cpp`no es autónomo: llama`scarlett::scarlett_call_blob`desde`scarlett_runtime`biblioteca, por lo que debe estar vinculado a ella (al igual que en`CMakeLists.txt`para`scarlett_runtime`/`scarlett`).

El proyecto ya proporciona objetivos CMake condicionales para los ejemplos en`examples/`:`demo_protected`(de`out/demo.protected.cpp`),`more_protected`(de`out/more.protected.cpp`),`strings_protected`(de`out/strings.protected.cpp`),`arrays_protected`(de`out/arrays.protected.cpp`) y`switch_protected`(de`out/switch.protected.cpp`).
Aparecen en la construcción sólo después de la
correspondiente`.protected.cpp`Se ha generado el archivo y el proyecto se ha reconfigurado:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
.\build\Release\demo_protected.exe
.\build\Release\more_protected.exe
```

Importante: una llanura`cmake --build`no es suficiente después de generar un nuevo`.protected.cpp`archivo—
primero debes volver a ejecutar`cmake -S . -B build ...`para que CMake note el nuevo archivo y agregue una compilación
objetivo para ello.

Para comparar con la versión desprotegida (prueba de que la ofuscación no cambia el resultado):

```powershell
cl /std:c++17 /EHsc examples\demo.cpp /Fe:demo_original.exe
.\demo_original.exe
```

(requiere ejecutar desde "Desarrollador PowerShell para VS 2022" para que`cl`es reconocido).

Para agregar protección a otro archivo fuente propio, agregue un destino condicional coincidente en`CMakeLists.txt`(`add_executable(<name>_protected out/<name>.protected.cpp)`+`target_link_libraries(... PRIVATE scarlett_runtime)`) — los objetivos existentes están codificados
para`demo`y`more`, no se genera automáticamente para nombres de archivos arbitrarios.

## Pruebas

Ejecute toda la suite con`ctest --test-dir build -C Release --output-on-failure`(o en contra`build-debug`, donde las afirmaciones internas también están activas). Binarios de prueba:

-   `scarlett_tests`– Conceptos básicos de VM, recursividad, comprobaciones de manipulación/integridad
-   `scarlett_diff_tests`– acuerdo diferencial con C++ nativo para bucles y aritmética
-   `scarlett_fuzz_tests`– 1000 iteraciones diferenciales aleatorias
-   `scarlett_for_tests`–`for`reducción y ejecución del bucle (cláusulas vacías,`break`/`continue`, pelusa)
-   `scarlett_string_tests`– operaciones básicas de cadenas y ABI de cadenas
-   `scarlett_string_ext_tests`– subconjunto extendido de cadenas/caracteres: indexación, ordenamiento lexicográfico,
    mutación in situ, métodos (`length`/`size`/`empty`/`at`/`substr`/`append`/`push_back`/`clear`/`front`/`back`),`int`/`char`confidencialidad,`+=`, semántica de valores, trampolines ABI, integridad contra manipulaciones
-   `scarlett_string_escapes_tests`– secuencias de escape en literales de cadena/carácter (simple, hexadecimal`\xHH`,
    octal`\ooo`), bytes NUL incrustados e índice/índice seguro fuera de rango`substr`reprimición
-   `scarlett_array_tests`–`int[]`matrices: acuerdo diferencial con C++ nativo (relleno/suma,
    clasificación de burbujas, inversión in situ, producto escalar sobre dos matrices), inicialización de llaves`int a[]={...}`,
    explícito`int a[N]`y dinámico`int a[n]`apresto,`len(a)`/`a.size()`, lectura/escritura fuera de rango
    comportamiento, fuzz de 1000 iteraciones e integridad de manipulación
-   `scarlett_control_tests`–`do-while`,`break`y`continue`controlar el flujo
-   `scarlett_switch_tests`–`switch`/`case`/`default`: acuerdo diferencial con C++ nativo
    (despacho, fracaso,`break`terminar con la caída,`switch`dentro de un bucle donde`break`termina el`switch`mientras`continue`apunta al bucle,`switch`en`char`, anidado`switch`, solo por defecto y
    sin coincidencia sin valor predeterminado), fuzz de 1000 iteraciones e integridad de manipulación
-   `scarlett_subset_ext_tests`– subconjunto soportado más amplio:`if`/`else-if`cadenas, aritmética,
    operadores de comparación, lógicos y bit a bit (`&`,`|`,`^`), asignaciones compuestas, bucles anidados,
    retornos anticipados, recursividad y recursividad mutua,`bool`/`char`/`void`funciones, aritmética de caracteres,
    límites de índice/substr sujetos (borrosos), métodos encadenados, escapes incluidos`\0`
-   `scarlett_unsupported_tests`– pruebas de límites negativos (las construcciones fuera del subconjunto fallan
    limpiamente en lugar de compilar mal): errores de análisis para punteros/referencias, punto flotante,`++`/`--`,`const`, local`struct`/`class`, ternario`?:`, moldes,`sizeof`, coma
    operador, lambdas,`goto`, variables globales; Reducir errores por turnos, cadena.`-`/`*`/`/`/`%`Operadores /lógicos/bit a bit, operadores unarios en cadenas, métodos desconocidos o mal utilizados
    (`find`,`insert`,`erase`,`replace`,`pop_back`,`resize`,`compare`,`c_str`, aridad equivocada),
    objetivos de asignación sin valor, y`break`/`continue`bucles exteriores; errores de tiempo de ejecución para desconocido
    funciones (incluyendo`std::`-nombres calificados) y división/módulo por cero

## alcance m4

Subconjunto de C++ soportado: int/bool/void/char/string y local`int[]`matrices, aritmética, bit a bit
(`&`,`|`,`^`) y comparaciones (incluido el ordenamiento de cadenas lexicográficas), asignaciones compuestas,
variables locales, if/else-if, while, do- while, for, switch/case/default (con fallo), break,
continuar, llamadas a funciones, retorno, recursividad (incluida la recursividad mutua). Las funciones protegidas funcionan de un extremo a otro a través de ABI
(argumentos y resultado) y devolver el mismo resultado que la versión nativa.

Construcciones fuera de este subconjunto (punteros/referencias, punto flotante,`++`/`--`,`const`,`struct`/`class`, ternario`?:`, moldes,`sizeof`, operador de coma, lambdas, globales, turnos,
operadores/métodos de cadena no admitidos, asignación sin valor,`break`/`continue`bucles exteriores) son
rechazado con un error en el momento de análisis/reducción, o falla limpiamente en tiempo de ejecución para funciones desconocidas y
división por cero; ver`scarlett_unsupported_tests`.

### Instrumentos de cuerda

El`string`tipo (escrito como`string`o`std::string`) y el`char`tipo son de primera clase:
funciona para variables locales, parámetros y valores de retorno de funciones protegidas. Operaciones soportadas:

-   literales de cadena`"abc"`y literales de caracteres`'a'`con escapes`\n \t \r \a \b \f \v \\ \" \' \?`,
    maleficio`\xHH...`y octal`\ooo`(`\0`es el byte NUL); Los bytes NUL incrustados se conservan.
    (la longitud los cuenta),
-   concatenación con`+`; Confidencialidad`int`/`bool`/`char`con una cadena convierte el valor a texto
    (`int`/`bool`decimal,`char`un solo carácter), p.e.`"n=" + 5`->`"n=5"`,
-   igualdad`==`/ desigualdad`!=`(resultado`bool`/`int`) y ordenamiento lexicográfico`<`,`>`,`<=`,`>=`,
-   longitud vía`len(s)`/`length(s)`/`size(s)`o métodos`s.length()`/`s.size()`,
-   indexación/caracteres:`s[i]`lee un`char`,`s[i] = c`muta una posición (semántica de valor -
    las copias son independientes), con`char`aritmética/comparaciones (`r[i] - 32`,`c >= 'a'`),
-   mutación en el lugar:`s += x`,`s.append(x)`,`s.push_back(c)`,`s.clear()`,
-   llamadas de estilo de método:`s.length()`,`s.size()`,`s.empty()`,`s.at(i)`,`s.substr(pos[, len])`,`s.front()`,`s.back()`(Los mismos nombres también funcionan como funciones gratuitas, p. ej.`substr(s, 1, 3)`),
-   Los valores char participan en la ABI como números enteros simples (en`ints[]`cuando una firma también utiliza cadenas).

La indexación y la mutación fijan posiciones fuera de rango (lea los rendimientos`0`, escribir no es una operación); subcadena
Las posiciones se sujetan y una longitud omitida corre hasta el final de la cuerda. lo implícito`int`/`char`/`bool`→ conversiones de cadenas en`+`y la comparación son extensiones del subconjunto de Scarlett.

Ejemplo (`examples/strings.cpp`y`tests/test_string_ext.cpp`):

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

`len(s)`y el método incorporado (`empty`,`at`,`substr`,`append`,`push_back`,`clear`,`front`,`back`) son máquinas virtuales integradas: un archivo fuente que las utiliza se compila de forma nativa solo después de la ofuscación (dentro
una función protegida se reemplazan por código de bytes). Funciones cuya firma contiene una cadena de uso
el ABI extendido (`scarlett_call_blob_str`/ el`ints[]`+`strs[]`variante), como se describe anteriormente.

### matrices

Local`int[]`Las matrices se admiten dentro de funciones protegidas. Operaciones soportadas:

-   declaración con un tamaño explícito`int a[N];`(los elementos comienzan en cero), donde`N`puede ser un
    constante o cualquier tiempo de ejecución`int`expresión (`int a[n];`, una extensión de Scarlett sobre el estándar C++),
-   inicialización de llaves`int a[] = {1, 2, 3};`(tamaño inferido) y`int a[5] = {1, 2};`(restante
    elementos puestos a cero),
-   elemento leído`a[i]`y escritura en el lugar`a[i] = v`,
-   longitud vía`len(a)`/`size(a)`o la forma del método`a.size()`.

Las matrices tienen semántica de referencia: escritura`a[i] = v`muta la matriz en su lugar (no hay ninguna matriz
copia). Los accesos fuera de rango son seguros: una lectura produce`0`y una escritura es un código no operativo, por lo que está protegido
nunca lee ni corrompe la memoria fuera de los límites. Las matrices son únicamente de función local; no lo son (todavía)
pasados a través de la ABI como parámetros o valores de retorno. Están respaldados por un montón de matrices dedicado en
el tiempo de ejecución de VM, separado del montón de cadenas, a través del`ANEW`/`AGET`/`ASET`/`ALEN`códigos de operación (código de bytes
formato`v3`).

Ejemplo (`examples/arrays.cpp`y`tests/test_array.cpp`):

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

Debido a que el ejemplo utiliza matrices C de tamaño fijo e indexación simple, compila y ejecuta de manera idéntica
ya sea construido de forma nativa o después de la ofuscación. (`len(a)`/`a.size()`trabajar en el subconjunto de VM pero no en un
matriz C nativa, por lo que el ejemplo pasa longitudes explícitamente).

### Cambiar

`switch`/`case`/`default`Las declaraciones se admiten dentro de funciones protegidas con C++ estándar.
semántica: el valor del cambio se evalúa una vez, se compara con cada uno`case`etiqueta (entero/`char`constantes), y el control ingresa la cláusula correspondiente, o`default`(que puede aparecer en cualquier
posición), o más allá de la`switch`si nada coincide y no hay`default`. La ejecución cae
pasar de una cláusula a la siguiente, a menos que`break`lo termina. A`break`sale del más cercano
encerrando`switch`o bucle; a`continue`dentro de un`switch`apunta al bucle circundante, como en C++.`switch`se reduce a los códigos de operación de comparación/bifurcación existentes, por lo que no necesita ningún código de bytes nuevo y no
cambiar el formato del código de bytes.

Ejemplo (`examples/switch.cpp`y`tests/test_switch.cpp`):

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

## Construir tuberías

-   **Estable**: El lanzamiento se basa en`main`y etiquetas, con versiones versionadas publicadas.
-   **Inestable**: Depuración de compilaciones en solicitudes de extracción y ramas de funciones, cargadas como
    Artefactos de CI sin crear una versión.

## Lanzamientos y etiquetas

Los flujos de trabajo de GitHub Actions mantienen un funcionamiento inestable`latest`etiqueta/lanzamiento actualizado
en cada impulso exitoso para`main`. Esa versión siempre contiene contenido recién creado.
binarios para Linux, Windows y macOS. Versionado`vX.Y.Z`las etiquetas son el estable
canal de liberación.

Una etiqueta de lanzamiento versionada (`vX.Y.Z`) se crea en su lugar cuando se realiza una inserción o compilación.
ejecutar con parámetros de lanzamiento:

-   poner`[release]`en el mensaje de confirmación (o cambio`VERSION`), o
-   ejecutar el**Construir**flujo de trabajo manualmente con`release`habilitado y opcionalmente un`version`, o
-   ejecutar el**Etiqueta**flujo de trabajo con una etiqueta explícita como`v1.2.3`.

Las versiones versionadas también publican los archivos binarios compilados para todas las plataformas, no solo
los archivos fuente generados por GitHub.

## Licencia

Este proyecto tiene la licencia PolyForm Perimeter License 1.0.0. Ver[LICENCIA](LICENSE).
Copyright (c) 2026 Edmund Kavu y Stanisław Gilewski.

## Comunidad

La participación se rige por nuestra[Código de conducta](CODE_OF_CONDUCT.md).
