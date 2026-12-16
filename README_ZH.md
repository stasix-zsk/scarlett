# 斯嘉丽虚拟机

[![CI](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/ci.yml)[![Build](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/build.yml)[![Latest release](https://img.shields.io/github/v/release/stasix-zsk/scarlett?include_prereleases&label=latest)](https://github.com/stasix-zsk/scarlett/releases/latest)[![CodeQL](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml/badge.svg)](https://github.com/stasix-zsk/scarlett/actions/workflows/codeql.yml)

基于虚拟机（M4核心）的C++代码混淆器。

## 建筑

Windows（Visual Studio 2022，来自项目目录中的 PowerShell）：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
ctest --test-dir build -C Release
```

构建输出放置在`build\Release\`（包括`scarlett.exe`和`scarlett_runtime.lib`）。
在 PowerShell 中从项目目录运行任何内容时，请记住`.\`路径之前的前缀
（例如`.\build\Release\scarlett.exe`， 不是`build\Release\scarlett.exe`) — 没有它 PowerShell 可能
有时尝试将第一个路径组件视为要导入的模块名称。

## 用法 — 生成受保护的版本

```powershell
.\build\Release\scarlett.exe --input examples\demo.cpp --protect mul,factorial --outdir out --seed 42
.\build\Release\scarlett.exe --input examples\more.cpp --protect fib,sum,max2 --outdir out --seed 42
```

每次调用都会生成三个文件`out`文件夹：`<name>.protected.cpp`,`<name>.scarlett`,`<name>.meta`。
这`.scarlett`和`.meta`文件只是加密块的预览/元数据 - 运行程序
的`.protected.cpp`单独的文件就足够了，因为加密的字节码直接嵌入到其代码中
作为静态字节数组。

## 运行受保护的版本

`<name>.protected.cpp`不是独立的——它调用`scarlett::scarlett_call_blob`从`scarlett_runtime`库，所以它必须链接到它（就像`CMakeLists.txt`为了`scarlett_runtime`/`scarlett`).

该项目已经为以下示例提供了条件 CMake 目标`examples/`:`demo_protected`（从`out/demo.protected.cpp`),`more_protected`（从`out/more.protected.cpp`),`strings_protected`（从`out/strings.protected.cpp`),`arrays_protected`（从`out/arrays.protected.cpp`） 和`switch_protected`（从`out/switch.protected.cpp`）。
它们仅在构建之后出现
相应的`.protected.cpp`文件已生成并重新配置项目：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
.\build\Release\demo_protected.exe
.\build\Release\more_protected.exe
```

重要：简单`cmake --build`生成新的后还不够`.protected.cpp`文件——
你必须首先重新运行`cmake -S . -B build ...`以便 CMake 注意到新文件并添加构建
为它设定的目标。

与未受保护的版本进行比较（证明混淆不会改变结果）：

```powershell
cl /std:c++17 /EHsc examples\demo.cpp /Fe:demo_original.exe
.\demo_original.exe
```

（需要从“Developer PowerShell for VS 2022”运行，以便`cl`被认可）。

要为您自己的另一个源文件添加保护，请在中添加匹配的条件目标`CMakeLists.txt`(`add_executable(<name>_protected out/<name>.protected.cpp)`+`target_link_libraries(... PRIVATE scarlett_runtime)`) — 现有目标是硬编码的
为了`demo`和`more`，不会为任意文件名自动生成。

## 测试

运行整个套件`ctest --test-dir build -C Release --output-on-failure`（或反对`build-debug`，其中内部断言也处于活动状态）。测试二进制文件：

-   `scarlett_tests`– VM基础知识、递归、篡改/完整性检查
-   `scarlett_diff_tests`– 与本机 C++ for 循环和算术的差异一致
-   `scarlett_fuzz_tests`– 1000 次随机差分迭代
-   `scarlett_for_tests`–`for`循环降低和执行（空子句，`break`/`continue`，模糊）
-   `scarlett_string_tests`– 基本字符串操作和字符串 ABI
-   `scarlett_string_ext_tests`– 扩展字符串/字符子集：索引、字典顺序、
    原地突变，方法（`length`/`size`/`empty`/`at`/`substr`/`append`/`push_back`/`clear`/`front`/`back`),`int`/`char`mixing,`+=`、值语义、ABI 蹦床、篡改完整性
-   `scarlett_string_escapes_tests`– 字符串/字符文字中的转义序列（简单、十六进制`\xHH`,
    八进制`\ooo`)、嵌入的 NUL 字节和安全超出范围的索引/`substr`夹紧
-   `scarlett_array_tests`–`int[]`数组：与本机 C++ 的差异一致（填充/求和，
    冒泡排序、就地反转、两个数组的点积）、大括号初始化`int a[]={...}`,
    明确的`int a[N]`和动态的`int a[n]`浆纱，`len(a)`/`a.size()`, 超出范围读/写
    行为、1000 次迭代模糊和篡改完整性
-   `scarlett_control_tests`–`do-while`,`break`和`continue`控制流程
-   `scarlett_switch_tests`–`switch`/`case`/`default`：与原生 C++ 的差异协议
    （调度、失败、`break`结束失败，`switch`在循环内，其中`break`结束`switch`尽管`continue`目标循环，`switch`在`char`, 嵌套`switch`，仅默认和
    no-match-without-default）、1000 次迭代模糊和篡改完整性
-   `scarlett_subset_ext_tests`– 更广泛支持的子集：`if`/`else-if`链、算术、
    比较、逻辑和位运算符 (`&`,`|`,`^`)、复合赋值、嵌套循环、
    早期返回、递归和互递归，`bool`/`char`/`void`函数、字符算术、
    固定索引/子字符串边界（模糊）、链式方法、转义包括`\0`
-   `scarlett_unsupported_tests`– 负边界测试（子集之外的构造失败
    干净地而不是错误编译）：解析指针/引用、浮点的错误，`++`/`--`,`const`， 当地的`struct`/`class`, 三元`?:`, 演员表,`sizeof`, 逗号
    运算符、lambda、`goto`、全局变量；降低班次、字符串的错误`-`/`*`/`/`/`%`/逻辑/按位运算符、字符串上的一元运算符、未知或误用的方法
    （`find`,`insert`,`erase`,`replace`,`pop_back`,`resize`,`compare`,`c_str`，错误数量），
    非左值赋值目标，以及`break`/`continue`外循环；未知的运行时错误
    功能（包括`std::`-限定名称）和除/模为零

## M4瞄准镜

支持的 C++ 子集：int/bool/void/char/string 和 local`int[]`数组、算术、按位
（`&`,`|`,`^`）和比较（包括字典字符串排序）、复合赋值、
局部变量、if/else-if、while、do-while、for、switch/case/default（带失败）、break、
continue、函数调用、返回、递归（包括相互递归）。受保护的功能通过 ABI 端到端工作
（参数和结果）并返回与本机版本相同的结果。

在此子集之外进行构造（指针/引用、浮点、`++`/`--`,`const`,`struct`/`class`, 三元`?:`, 演员表,`sizeof`、逗号运算符、lambda、全局变量、移位、
不支持的字符串运算符/方法、非左值赋值、`break`/`continue`外循环）是
在解析/降低时因错误而被拒绝，或者在运行时因未知函数而彻底失败，并且
除以零；看`scarlett_unsupported_tests`.

### 弦乐

这`string`类型（写为`string`或者`std::string`）和`char`类型是一流的——他们
适用于受保护函数的局部变量、参数和返回值。支持的操作：

-   字符串文字`"abc"`和 char 文字`'a'`与逃脱`\n \t \r \a \b \f \v \\ \" \' \?`,
    十六进制`\xHH...`和八进制`\ooo`(`\0`是 NUL 字节）；保留嵌入的 NUL 字节
    （长度算在内），
-   连接与`+`; mixing`int`/`bool`/`char`使用字符串将值转换为文本
    （`int`/`bool`小数，`char`单个字符），例如`"n=" + 5`->`"n=5"`,
-   平等`==`/ 不平等`!=`（结果`bool`/`int`) 和字典顺序`<`,`>`,`<=`,`>=`,
-   长度通过`len(s)`/`length(s)`/`size(s)`或方法`s.length()`/`s.size()`,
-   索引/字符：`s[i]`读到`char`,`s[i] = c`改变位置（值语义 -
    副本是独立的），其中`char`算术/比较 (`r[i] - 32`,`c >= 'a'`),
-   原地突变：`s += x`,`s.append(x)`,`s.push_back(c)`,`s.clear()`,
-   方法风格的调用：`s.length()`,`s.size()`,`s.empty()`,`s.at(i)`,`s.substr(pos[, len])`,`s.front()`,`s.back()`（相同的名称也可以用作自由函数，例如`substr(s, 1, 3)`),
-   char 值作为普通整数参与 ABI（在`ints[]`当签名也使用字符串时）。

索引和突变钳位超出范围的位置（读取产量`0`，写入是无操作）；子串
位置被夹紧，省略的长度延伸到字符串的末尾。隐含的`int`/`char`/`bool`→字符串转换`+`和比较是 Scarlett 子集扩展。

例子 （`examples/strings.cpp`和`tests/test_string_ext.cpp`):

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

`len(s)`以及内置方法（`empty`,`at`,`substr`,`append`,`push_back`,`clear`,`front`,`back`）是 VM 内置函数 - 使用它们的源文件仅在混淆后才进行本机编译（内部
受保护的函数，它们被字节码替换）。签名包含字符串的函数使用
扩展 ABI (`scarlett_call_blob_str`/ 这`ints[]`+`strs[]`变体），如上所述。

### 数组

当地的`int[]`受保护函数内部支持数组。支持的操作：

-   具有明确大小的声明`int a[N];`（元素开始归零），其中`N`可能是一个
    常量或任何运行时`int`表达 （`int a[n];`，标准 C++ 上的 Scarlett 扩展），
-   大括号初始化`int a[] = {1, 2, 3};`（尺寸推断）和`int a[5] = {1, 2};`（剩余
    元素归零），
-   元素读取`a[i]`并就地写入`a[i] = v`,
-   长度通过`len(a)`/`size(a)`或方法形式`a.size()`.

数组有引用语义：写法`a[i] = v`就地改变数组（没有数组
复制）。超出范围的访问是安全的——读取会产生结果`0`并且写入是无操作的，因此受保护的代码
永远不会越界读取或破坏内存。数组仅是函数局部的；他们（还）不是
作为参数或返回值在 ABI 中传递。它们由专用数组堆支持
VM运行时，与字符串堆分开，通过`ANEW`/`AGET`/`ASET`/`ALEN`操作码（字节码
格式`v3`).

例子 （`examples/arrays.cpp`和`tests/test_array.cpp`):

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

由于该示例使用固定大小的 C 数组和普通索引，因此它的编译和运行方式相同
无论是本机构建还是混淆后构建。 （`len(a)`/`a.size()`在 VM 子集中工作，但不在 VM 子集中工作
本机 C 数组，因此该示例显式传递长度。）

### 转变

`switch`/`case`/`default`标准 C++ 的受保护函数内部支持语句
语义：开关值被评估一次，与每个值匹配`case`标签（整数/`char`常量），并且控制输入匹配子句 - 或`default`（可能出现在任何
位置），或过去`switch`如果没有任何匹配并且没有`default`。执行力下降
从一个子句到下一个子句，除非`break`结束它。一个`break`离开最近的
包围`switch`或循环；一个`continue`里面一个`switch`目标是封闭循环，如 C++ 中那样。`switch`降低到现有的比较/分支操作码，因此它不需要新的字节码并且不
更改字节码格式。

例子 （`examples/switch.cpp`和`tests/test_switch.cpp`):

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

## 建设管道

-   **稳定的**：发布建立在`main`和标签，以及已发布的版本。
-   **不稳定**：调试基于拉取请求和功能分支，上传为
    CI 工件无需创建版本。

## 版本和标签

GitHub Actions 工作流程不稳定`latest`标签/发布已更新
每一次成功的推动`main`。该版本始终包含新构建的
适用于 Linux、Windows 和 macOS 的二进制文件。版本控制`vX.Y.Z`标签是稳定的
发布通道。

版本化的发布标签（`vX.Y.Z`) 是在推送或构建时创建的
使用发布参数运行：

-   放`[release]`在提交消息中（或更改`VERSION`）， 或者
-   运行**建造**手动工作流程`release`启用并可选`version`， 或者
-   运行**标签**具有显式标签的工作流程，例如`v1.2.3`.

版本化版本还发布适用于所有平台的编译二进制文件，而不仅仅是
GitHub 生成的源档案。

## 执照

该项目根据 PolyForm Perimeter License 1.0.0 获得许可。看[执照](LICENSE)。
版权所有 (c) 2026 Edmund Kavu 和 Stanisław Gilewski。

## 社区

参与受我们的约束[行为守则](CODE_OF_CONDUCT.md).
