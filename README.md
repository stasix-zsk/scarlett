# Scarlett VM

[![CI](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml)
[![Build](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml)
[![Latest release](https://img.shields.io/github/v/release/stasix-zsk/scarlett?include_prereleases&label=latest)](https://github.com/stasix-zsk/scarlett/releases/latest)
[![CodeQL](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml)

A C++ code obfuscator based on a virtual machine (M4 core).

## Building

Windows (Visual Studio 2022, from PowerShell in the project directory):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
ctest --test-dir build -C Release
```

Build outputs are placed in `build\Release\` (including `scarlett.exe` and `scarlett_runtime.lib`).
When running anything from the project directory in PowerShell, remember the `.\` prefix before the path
(e.g. `.\build\Release\scarlett.exe`, not `build\Release\scarlett.exe`) — without it PowerShell may
occasionally try to treat the first path component as a module name to import.

## Usage — generating a protected version

```powershell
.\build\Release\scarlett.exe --input examples\demo.cpp --protect mul,factorial --outdir out --seed 42
.\build\Release\scarlett.exe --input examples\more.cpp --protect fib,sum,max2 --outdir out --seed 42
```

Each invocation generates three files in the `out` folder: `<name>.protected.cpp`, `<name>.scarlett`, `<name>.meta`.
The `.scarlett` and `.meta` files are only a preview/metadata of the encrypted block — to run the program
the `.protected.cpp` file alone is enough, because the encrypted bytecode is embedded directly in its code
as a static byte array.

### Project manifest

For a reusable multi-file invocation, pass a version 1 JSON manifest:

```json
{
  "version": 1,
  "inputs": [
    { "path": "examples/demo.cpp", "protect": ["mul", "factorial"] },
    { "path": "examples/more.cpp", "protect": ["fib", "sum", "max2"] }
  ],
  "seed": { "mode": "fixed", "value": 42 },
  "output": { "directory": "out" }
}
```

Save it as `scarlett.json` and run `scarlett --manifest scarlett.json`. Each input produces the
same three output files described above. Input paths and the output directory are resolved relative
to the manifest file. `inputs` must be a non-empty array of objects with a non-empty `path`; each
may include a `protect` array of function names. The required `seed` is either
`{"mode":"random"}` or `{"mode":"fixed","value":N}` (an unsigned 64-bit integer, including 0).
The required `output.directory` is a non-empty path. Unsupported fields and schema versions are
rejected with a location-aware error.

Explicit CLI options override the matching manifest settings regardless of their position:
`--input` replaces the manifest's input list and its per-input protection settings, `--protect`
replaces the requested protected-function list for every selected input, `--seed` replaces the
seed policy with a fixed seed, and `--outdir` replaces the output directory. Without
`--manifest`, the original single-input CLI form remains available.

## Running the protected version

`<name>.protected.cpp` is not self-contained — it calls `scarlett::scarlett_call_blob`
from the `scarlett_runtime` library, so it must be linked against it (just like in `CMakeLists.txt`
for `scarlett_runtime`/`scarlett`).

The project already provides conditional CMake targets for the examples in `examples/`:
`demo_protected` (from `out/demo.protected.cpp`), `more_protected` (from `out/more.protected.cpp`),
`strings_protected` (from `out/strings.protected.cpp`), `arrays_protected` (from
`out/arrays.protected.cpp`) and `switch_protected` (from `out/switch.protected.cpp`).
They appear in the build only after the
corresponding `.protected.cpp` file has been generated and the project reconfigured:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
.\build\Release\demo_protected.exe
.\build\Release\more_protected.exe
```

Important: a plain `cmake --build` is not enough after generating a new `.protected.cpp` file —
you must first rerun `cmake -S . -B build ...` so that CMake notices the new file and adds a build
target for it.

For comparison with the unprotected version (proof that obfuscation does not change the result):

```powershell
cl /std:c++17 /EHsc examples\demo.cpp /Fe:demo_original.exe
.\demo_original.exe
```

(requires running from "Developer PowerShell for VS 2022" so that `cl` is recognized).

To add protection for another source file of your own, add a matching conditional target in
`CMakeLists.txt` (`add_executable(<name>_protected out/<name>.protected.cpp)` +
`target_link_libraries(... PRIVATE scarlett_runtime)`) — the existing targets are hard-coded
for `demo` and `more`, not generated automatically for arbitrary file names.

## Tests

Run the whole suite with `ctest --test-dir build -C Release --output-on-failure` (or against
`build-debug`, where internal assertions are also active). Test binaries:

- `scarlett_tests` – VM basics, recursion, tamper/integrity checks
- `scarlett_diff_tests` – differential agreement with native C++ for loops and arithmetic
- `scarlett_fuzz_tests` – 1000 randomized differential iterations
- `scarlett_for_tests` – `for` loop lowering and execution (empty clauses, `break`/`continue`, fuzz)
- `scarlett_string_tests` – basic string operations and string ABI
- `scarlett_string_ext_tests` – extended string/char subset: indexing, lexicographic ordering,
  in-place mutation, methods (`length`/`size`/`empty`/`at`/`substr`/`append`/`push_back`/`clear`/
  `front`/`back`), `int`/`char` mixing, `+=`, value semantics, ABI trampolines, tamper integrity
- `scarlett_string_escapes_tests` – escape sequences in string/char literals (simple, hex `\xHH`,
  octal `\ooo`), embedded NUL bytes, and safe out-of-range index/`substr` clamping
- `scarlett_array_tests` – `int[]` arrays: differential agreement with native C++ (fill/sum,
  bubble sort, in-place reverse, dot product over two arrays), brace initialization `int a[]={...}`,
  explicit `int a[N]` and dynamic `int a[n]` sizing, `len(a)`/`a.size()`, out-of-range read/write
  behaviour, 1000-iteration fuzz, and tamper integrity
- `scarlett_control_tests` – `do-while`, `break` and `continue` control flow
- `scarlett_switch_tests` – `switch`/`case`/`default`: differential agreement with native C++
  (dispatch, fallthrough, `break` ending fallthrough, `switch` inside a loop where `break` ends the
  `switch` while `continue` targets the loop, `switch` on `char`, nested `switch`, default-only and
  no-match-without-default), 1000-iteration fuzz, and tamper integrity
- `scarlett_subset_ext_tests` – wider supported subset: `if`/`else-if` chains, arithmetic,
  comparison, logical and bitwise operators (`&`, `|`, `^`), compound assignments, nested loops,
  early returns, recursion and mutual recursion, `bool`/`char`/`void` functions, char arithmetic,
  clamped index/substr boundaries (fuzzed), chained methods, escapes including `\0`
- `scarlett_unsupported_tests` – negative boundary tests (constructs outside the subset fail
  cleanly instead of miscompiling): parse errors for pointers/references, floating point,
  `++`/`--`, `const`, local `struct`/`class`, ternary `?:`, casts, `sizeof`, comma
  operator, lambdas, `goto`, global variables; lowering errors for shifts, string
  `-`/`*`/`/`/`%`/logical/bitwise operators, unary operators on strings, unknown or misused methods
  (`find`, `insert`, `erase`, `replace`, `pop_back`, `resize`, `compare`, `c_str`, wrong arity),
  non-lvalue assignment targets, and `break`/`continue` outside loops; runtime errors for unknown
  functions (including `std::`-qualified names) and division/modulo by zero

## M4 scope

Supported C++ subset: int/bool/void/char/string and local `int[]` arrays, arithmetic, bitwise
(`&`, `|`, `^`) and comparisons (including lexicographic string ordering), compound assignments,
local variables, if/else-if, while, do-while, for, switch/case/default (with fallthrough), break,
continue, function calls, return, recursion (including mutual recursion). Protected functions work end-to-end through the ABI
(arguments and result) and return the same result as the native version.

Constructs outside this subset (pointers/references, floating point, `++`/`--`, `const`,
`struct`/`class`, ternary `?:`, casts, `sizeof`, comma operator, lambdas, globals, shifts,
unsupported string operators/methods, non-lvalue assignment, `break`/`continue` outside loops) are
rejected with an error at parse/lowering time, or fail cleanly at runtime for unknown functions and
division by zero; see `scarlett_unsupported_tests`.

### Strings

The `string` type (written as `string` or `std::string`) and the `char` type are first-class — they
work for local variables, parameters and return values of protected functions. Supported operations:

- string literals `"abc"` and char literals `'a'` with escapes `\n \t \r \a \b \f \v \\ \" \' \?`,
  hex `\xHH...` and octal `\ooo` (`\0` is the NUL byte); embedded NUL bytes are preserved
  (length counts them),
- concatenation with `+`; mixing `int`/`bool`/`char` with a string converts the value to text
  (`int`/`bool` decimal, `char` a single character), e.g. `"n=" + 5` -> `"n=5"`,
- equality `==` / inequality `!=` (result `bool`/`int`) and lexicographic ordering `<`, `>`, `<=`, `>=`,
- length via `len(s)` / `length(s)` / `size(s)` or methods `s.length()` / `s.size()`,
- indexing/characters: `s[i]` reads a `char`, `s[i] = c` mutates a position (value semantics —
  copies are independent), with `char` arithmetic/comparisons (`r[i] - 32`, `c >= 'a'`),
- in-place mutation: `s += x`, `s.append(x)`, `s.push_back(c)`, `s.clear()`,
- method-style calls: `s.length()`, `s.size()`, `s.empty()`, `s.at(i)`, `s.substr(pos[, len])`,
  `s.front()`, `s.back()` (the same names also work as free functions, e.g. `substr(s, 1, 3)`),
- char values participate in the ABI as plain integers (in `ints[]` when a signature also uses strings).

Indexing and mutation clamp out-of-range positions (read yields `0`, write is a no-op); substring
positions are clamped and an omitted length runs to the end of the string. The implicit
`int`/`char`/`bool`→string conversions in `+` and comparison are Scarlett subset extensions.

Example (`examples/strings.cpp` and `tests/test_string_ext.cpp`):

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

`len(s)` and the method built-ins (`empty`, `at`, `substr`, `append`, `push_back`, `clear`, `front`,
`back`) are VM built-ins — a source file using them compiles natively only after obfuscation (inside
a protected function they are replaced by bytecode). Functions whose signature contains a string use
the extended ABI (`scarlett_call_blob_str` / the `ints[]`+`strs[]` variant), as described above.

### Arrays

Local `int[]` arrays are supported inside protected functions. Supported operations:

- declaration with an explicit size `int a[N];` (the elements start zeroed), where `N` may be a
  constant or any runtime `int` expression (`int a[n];`, a Scarlett extension over standard C++),
- brace initialization `int a[] = {1, 2, 3};` (size inferred) and `int a[5] = {1, 2};` (remaining
  elements zeroed),
- element read `a[i]` and in-place write `a[i] = v`,
- length via `len(a)` / `size(a)` or the method form `a.size()`.

Arrays have reference semantics: writing `a[i] = v` mutates the array in place (there is no array
copy). Out-of-range accesses are safe — a read yields `0` and a write is a no-op, so protected code
never reads or corrupts memory out of bounds. Arrays are function-local only; they are not (yet)
passed across the ABI as parameters or return values. They are backed by a dedicated array heap in
the VM runtime, separate from the string heap, via the `ANEW`/`AGET`/`ASET`/`ALEN` opcodes (bytecode
format `v3`).

Example (`examples/arrays.cpp` and `tests/test_array.cpp`):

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

Because the example uses fixed-size C arrays and plain indexing, it compiles and runs identically
whether built natively or after obfuscation. (`len(a)`/`a.size()` work in the VM subset but not on a
native C array, so the example passes lengths explicitly.)

### Switch

`switch`/`case`/`default` statements are supported inside protected functions with standard C++
semantics: the switch value is evaluated once, matched against each `case` label (integer/`char`
constants), and control enters the matching clause — or `default` (which may appear in any
position), or past the `switch` if nothing matches and there is no `default`. Execution falls
through from one clause into the next unless a `break` ends it. A `break` leaves the nearest
enclosing `switch` or loop; a `continue` inside a `switch` targets the enclosing loop, as in C++.
`switch` lowers to the existing comparison/branch opcodes, so it needs no new bytecode and does not
change the bytecode format.

Example (`examples/switch.cpp` and `tests/test_switch.cpp`):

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

## Build pipelines

- **Stable**: Release builds on `main` and tags, with published versioned releases.
- **Unstable**: Debug builds on pull requests and feature branches, uploaded as
  CI artifacts without creating a release.

## Releases and tags

The GitHub Actions workflows keep an unstable rolling `latest` tag/release updated
on every successful push to `main`. That release always contains freshly built
binaries for Linux, Windows and macOS. Versioned `vX.Y.Z` tags are the stable
release channel.

A versioned release tag (`vX.Y.Z`) is created instead when a push or build is
run with release parameters:

- put `[release]` in the commit message (or change `VERSION`), or
- run the **Build** workflow manually with `release` enabled and optionally a
  `version`, or
- run the **Tag** workflow with an explicit tag such as `v1.2.3`.

Versioned releases also publish the compiled binaries for all platforms, not just
the source archives generated by GitHub.

## License

This project is licensed under the PolyForm Perimeter License 1.0.0. See [LICENSE](LICENSE).
Copyright (c) 2026 Edmund Kavu and Stanisław Gilewski.

## Community

Participation is governed by our [Code of Conduct](CODE_OF_CONDUCT.md).
