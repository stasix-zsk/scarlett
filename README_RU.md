# Скарлетт ВМ

[![CI](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml)[![Build](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml)[![Latest release](https://img.shields.io/github/v/release/stasix-zsk/scarlett?include_prereleases&label=latest)](https://github.com/stasix-zsk/scarlett/releases/latest)[![CodeQL](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml)

Обфускатор кода C++ на базе виртуальной машины (ядро M4).

## Здание

Windows (Visual Studio 2022, из PowerShell в каталоге проекта):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
ctest --test-dir build -C Release
```

Результаты сборки помещаются в`build\Release\`(включая`scarlett.exe`и`scarlett_runtime.lib`).
При запуске чего-либо из каталога проекта в PowerShell помните`.\`префикс перед путем
(например`.\build\Release\scarlett.exe`, нет`build\Release\scarlett.exe`) — без него PowerShell может
иногда пытайтесь рассматривать первый компонент пути как имя импортируемого модуля.

## Использование — создание защищенной версии

```powershell
.\build\Release\scarlett.exe --input examples\demo.cpp --protect mul,factorial --outdir out --seed 42
.\build\Release\scarlett.exe --input examples\more.cpp --protect fib,sum,max2 --outdir out --seed 42
```

Каждый вызов генерирует три файла в папке`out`папка:`<name>.protected.cpp`,`<name>.scarlett`,`<name>.meta`.
`.scarlett`и`.meta`файлы — это только предварительный просмотр/метаданные зашифрованного блока — для запуска программы
тот`.protected.cpp`одного файла достаточно, поскольку зашифрованный байт-код встроен непосредственно в его код
как статический массив байтов.

## Запуск защищенной версии

`<name>.protected.cpp`не является самодостаточным — он вызывает`scarlett::scarlett_call_blob`из`scarlett_runtime`библиотеку, поэтому она должна быть скомпонована с ней (как в`CMakeLists.txt`для`scarlett_runtime`/`scarlett`).

Проект уже предоставляет условные цели CMake для примеров в`examples/`:`demo_protected`(от`out/demo.protected.cpp`),`more_protected`(от`out/more.protected.cpp`) и`strings_protected`(от`out/strings.protected.cpp`). Они появляются в сборке только после
соответствующий`.protected.cpp`файл был сгенерирован и проект переконфигурирован:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
.\build\Release\demo_protected.exe
.\build\Release\more_protected.exe
```

Важно: однотонный`cmake --build`недостаточно после создания нового`.protected.cpp`файл —
сначала тебе нужно перезапустить`cmake -S . -B build ...`чтобы CMake заметил новый файл и добавил сборку
цель для этого.

Для сравнения с незащищенной версией (доказательство того, что обфускация не меняет результат):

```powershell
cl /std:c++17 /EHsc examples\demo.cpp /Fe:demo_original.exe
.\demo_original.exe
```

(требуется запуск из «Разработчика PowerShell для VS 2022», чтобы`cl`признается).

Чтобы добавить защиту для другого исходного файла, добавьте соответствующую условную цель в`CMakeLists.txt`(`add_executable(<name>_protected out/<name>.protected.cpp)`+`target_link_libraries(... PRIVATE scarlett_runtime)`) — существующие цели жестко запрограммированы
для`demo`и`more`, не генерируется автоматически для произвольных имен файлов.

## Тесты

Запустите весь пакет с помощью`ctest --test-dir build -C Release --output-on-failure`(или против`build-debug`, где также активны внутренние утверждения). Тестовые двоичные файлы:

-   `scarlett_tests`– Основы виртуальных машин, рекурсия, проверки на несанкционированный доступ/целостность
-   `scarlett_diff_tests`– дифференциальное согласие с собственным C++ для циклов и арифметики
-   `scarlett_fuzz_tests`– 1000 рандомизированных дифференциальных итераций
-   `scarlett_for_tests`–`for`опускание и выполнение цикла (пустые предложения,`break`/`continue`, фуф)
-   `scarlett_string_tests`— базовые строковые операции и строковый ABI
-   `scarlett_string_ext_tests`– расширенное подмножество строк/символов: индексирование, лексикографическое упорядочение,
    мутация на месте, методы (`length`/`size`/`empty`/`at`/`substr`/`append`/`push_back`/`clear`/`front`/`back`),`int`/`char`конфиденциальность,`+=`, семантика значений, батуты ABI, целостность несанкционированного доступа
-   `scarlett_control_tests`–`do-while`,`break`и`continue`поток управления
-   `scarlett_subset_ext_tests`– более широкое поддерживаемое подмножество:`if`/`else-if`цепочки, арифметика,
    сравнение, логические и побитовые операторы (`&`,`|`,`^`), составные присваивания, вложенные циклы,
    ранние возвраты, рекурсия и взаимная рекурсия,`bool`/`char`/`void`функции, символьная арифметика,
    зажатые границы индекса/подстроки (размытые), цепные методы, экранирование, включая`\0`
-   `scarlett_unsupported_tests`– отрицательные граничные тесты (конструкции вне подмножества терпят неудачу
    чисто вместо неправильной компиляции): ошибки синтаксического анализа для массивов, указателей/ссылок, чисел с плавающей запятой,`++`/`--`,`const`,`switch`, местный`struct`/`class`, тройной`?:`,`sizeof`, запятая
    оператор, лямбды,`goto`, глобальные переменные; снижение ошибок для сдвигов, строка`-`/`*`/`/`/`%`/логические/побитовые операторы, унарные операторы над строками, неизвестные или неправильно используемые методы.
    (`find`,`insert`,`erase`,`replace`,`pop_back`,`resize`,`compare`,`c_str`, неправильная арность),
    цели назначения, отличные от lvalue, и`break`/`continue`внешние петли; ошибки выполнения для неизвестных
    функции (в том числе`std::`-полные имена) и деление/по модулю на ноль

## прицел М4

Поддерживаемое подмножество C++: int/bool/void/char/string, арифметическое, побитовое (`&`,`|`,`^`) и
сравнения (включая лексикографическое упорядочение строк), составные присваивания, локальные переменные,
if/else-if, while, do- while, for, перерыв, продолжение, вызовы функций, возврат, рекурсия (включая
взаимная рекурсия). Защищенные функции работают сквозно через ABI (аргументы и результат) и
вернуть тот же результат, что и исходная версия.

Конструкции вне этого подмножества (массивы, указатели/ссылки, плавающая запятая,`++`/`--`,`const`,`switch`,`struct`/`class`, тройной`?:`,`sizeof`, оператор запятая, лямбды, глобальные переменные, сдвиги,
неподдерживаемые строковые операторы/методы, присвоение не-lvalue,`break`/`continue`внешние циклы)
отклонено из-за ошибки во время анализа/понижения или полностью завершилось сбоем во время выполнения для неизвестных функций и
деление на ноль; видеть`scarlett_unsupported_tests`.

### Струны

`string`тип (записывается как`string`или`std::string`) и`char`типа первоклассные — они
работать с локальными переменными, параметрами и возвращаемыми значениями защищенных функций. Поддерживаемые операции:

-   строковые литералы`"abc"`(убегает`\n \t \r \0 \\ \"`) и символьные литералы`'a'`(те же побеги),
-   конкатенация с`+`; Конфиденциальность`int`/`bool`/`char`со строкой преобразует значение в текст
    (`int`/`bool`десятичная,`char`один символ), например`"n=" + 5`->`"n=5"`,
-   равенство`==`/ неравенство`!=`(результат`bool`/`int`) и лексикографический порядок`<`,`>`,`<=`,`>=`,
-   длина через`len(s)`/`length(s)`/`size(s)`или методы`s.length()`/`s.size()`,
-   индексация/символы:`s[i]`читает`char`,`s[i] = c`изменяет позицию (семантика значения —
    копии независимы), при этом`char`арифметика/сравнения (`r[i] - 32`,`c >= 'a'`),
-   локальная мутация:`s += x`,`s.append(x)`,`s.push_back(c)`,`s.clear()`,
-   вызовы в стиле метода:`s.length()`,`s.size()`,`s.empty()`,`s.at(i)`,`s.substr(pos[, len])`,`s.front()`,`s.back()`(те же имена также работают как бесплатные функции, например`substr(s, 1, 3)`),
-   Значения char участвуют в ABI как простые целые числа (в`ints[]`когда подпись также использует строки).

Положения индексации и фиксации мутаций выходят за пределы диапазона (считайте выходы`0`, запись невозможна); подстрока
позиции фиксируются, а пропущенная длина доходит до конца строки. Неявное`int`/`char`/`bool`→преобразования строк в`+`и сравнение — это расширения подмножества Scarlett.

Пример (`examples/strings.cpp`и`tests/test_string_ext.cpp`):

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

`len(s)`и встроенные методы (`empty`,`at`,`substr`,`append`,`push_back`,`clear`,`front`,`back`) являются встроенными модулями виртуальной машины — исходный файл, использующий их, компилируется изначально только после обфускации (внутри
защищенная функция, они заменяются байт-кодом). Функции, подпись которых содержит строку, используют
расширенный ABI (`scarlett_call_blob_str`/`ints[]`+`strs[]`вариант), как описано выше.

## Стройте трубопроводы

-   **Стабильный**: Релиз основан на`main`и теги с опубликованными версиями релизов.
-   **Нестабильный**: Отладка строится на основе запросов на включение и ветвей функций, загруженных как
    Артефакты CI без создания релиза.

## Релизы и теги

Рабочие процессы GitHub Actions продолжают работать нестабильно.`latest`тег/выпуск обновлен
при каждом успешном нажатии на`main`. Этот выпуск всегда содержит только что созданные
двоичные файлы для Linux, Windows и macOS. Версия`vX.Y.Z`теги стабильны
канал выпуска.

Версионный тег выпуска (`vX.Y.Z`) вместо этого создается при отправке или сборке
запустить с параметрами выпуска:

-   помещать`[release]`в сообщении фиксации (или измените`VERSION`), или
-   запустить**Строить**рабочий процесс вручную с`release`включен и, при необходимости,`version`, или
-   запустить**Ярлык**рабочий процесс с явным тегом, например`v1.2.3`.

Версионные выпуски также публикуют скомпилированные двоичные файлы для всех платформ, а не только
исходные архивы, созданные GitHub.

## Лицензия

Этот проект распространяется по лицензии PolyForm Perimeter License 1.0.0. Видеть[ЛИЦЕНЗИЯ](LICENSE).
Copyright (c) 2026 Эдмунд Каву и Станислав Гилевский.
