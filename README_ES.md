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

El proyecto ya proporciona objetivos CMake condicionales para los ejemplos en`examples/`:`demo_protected`(de`out/demo.protected.cpp`),`more_protected`(de`out/more.protected.cpp`) y`strings_protected`(de`out/strings.protected.cpp`). Aparecen en la construcción sólo después de la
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
-   `scarlett_control_tests`–`do-while`,`break`y`continue`controlar el flujo
-   `scarlett_subset_ext_tests`– subconjunto soportado más amplio:`if`/`else-if`cadenas, aritmética,
    operadores de comparación, lógicos y bit a bit (`&`,`|`,`^`), asignaciones compuestas, bucles anidados,
    retornos anticipados, recursividad y recursividad mutua,`bool`/`char`/`void`funciones, aritmética de caracteres,
    límites de índice/substr sujetos (borrosos), métodos encadenados, escapes incluidos`\0`
-   `scarlett_unsupported_tests`– pruebas de límites negativos (las construcciones fuera del subconjunto fallan
    limpiamente en lugar de compilar mal): errores de análisis para matrices, punteros/referencias, punto flotante,`++`/`--`,`const`,`switch`, local`struct`/`class`, ternario`?:`, moldes,`sizeof`, coma
    operador, lambdas,`goto`, variables globales; Reducir errores por turnos, cadena.`-`/`*`/`/`/`%`Operadores /lógicos/bit a bit, operadores unarios en cadenas, métodos desconocidos o mal utilizados
    (`find`,`insert`,`erase`,`replace`,`pop_back`,`resize`,`compare`,`c_str`, aridad equivocada),
    objetivos de asignación sin valor, y`break`/`continue`bucles exteriores; errores de tiempo de ejecución para desconocido
    funciones (incluyendo`std::`-nombres calificados) y división/módulo por cero

## alcance m4

Subconjunto de C++ soportado: int/bool/void/char/string, aritmética, bit a bit (`&`,`|`,`^`) y
comparaciones (incluido el ordenamiento lexicográfico de cadenas), asignaciones compuestas, variables locales,
if/else-if, while, do- while, for, break, continue, llamadas a funciones, return, recursividad (incluyendo
recursión mutua). Las funciones protegidas funcionan de un extremo a otro a través de la ABI (argumentos y resultados) y
devuelve el mismo resultado que la versión nativa.

Construcciones fuera de este subconjunto (matrices, punteros/referencias, punto flotante,`++`/`--`,`const`,`switch`,`struct`/`class`, ternario`?:`, moldes,`sizeof`, operador de coma, lambdas, globales, turnos,
operadores/métodos de cadena no admitidos, asignación sin valor,`break`/`continue`bucles exteriores) son
rechazado con un error en el momento de análisis/reducción, o falla limpiamente en tiempo de ejecución para funciones desconocidas y
división por cero; ver`scarlett_unsupported_tests`.

### Instrumentos de cuerda

El`string`tipo (escrito como`string`o`std::string`) y el`char`tipo son de primera clase:
funciona para variables locales, parámetros y valores de retorno de funciones protegidas. Operaciones soportadas:

-   literales de cadena`"abc"`(se escapa`\n \t \r \0 \\ \"`) y literales de caracteres`'a'`(mismos escapes),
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
