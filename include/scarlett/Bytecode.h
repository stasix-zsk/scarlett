#pragma once
// Bytecode.h: zestaw opkodow VMOp, pojedyncza instrukcja VMInst oraz
// VM_OP_COUNT (uzywane przy tasowaniu opkodow w Codec.cpp).
// Brak petli w tym pliku - same deklaracje danych.
#include "Types.h"
#include <cstdint>
#include <string>
#include <vector>

constexpr int VM_OP_COUNT = 42;

namespace scarlett {
enum class VMOp : uint8_t {
    NOP=0, LOADI, MOV,
    ADD,SUB,MUL,DIV,MOD,
    NEG,
    CMPEQ,CMPNE,CMPLT,CMPLE,CMPGT,CMPGE,
    AND,OR,XOR,NOT,
    JMP,JMPIF,
    CALL,RET,RETV,
    LOADS,      // zaladuj literal napisowy z puli stringow funkcji (imm = indeks w puli)
    SCAT,       // konkatenacja: dst = str(a) + str(b)
    SLEN,       // dlugosc: dst = len(str(a))  (wynik int)
    SEQ,        // rownosc napisow: dst = (str(a)==str(b)) ? 1 : 0
    SNE,        // nierownosc napisow: dst = (str(a)!=str(b)) ? 1 : 0
    SIDX,       // indeksowanie: dst = kod znaku str(a)[b]
    SIDXSET,    // zapis znaku: dst = kopia str(a) z [b]=c
    SSUB,       // podciag: dst = str(a).substr(b, c) (c < 0 => do konca)
    CTOS,       // char -> string: dst = jednobajtowy napis z kodu a
    ITOS,       // int -> string: dst = dziesietna reprezentacja a
    SCMP,       // porzadek leksykograficzny: dst = znak(porownania) w -1/0/1
    BAND,       // bitowe AND: dst = a & b
    BOR,        // bitowe OR: dst = a | b
    ANEW,       // alokacja tablicy int: dst = uchwyt nowej tablicy o dlugosci reg(a), wyzerowanej
    AGET,       // odczyt elementu: dst = tab(a)[b]  (poza zakresem => 0)
    ASET,       // zapis elementu: tab(a)[b] = c  (mutacja w miejscu; dst = a, semantyka referencji)
    ALEN,       // dlugosc tablicy: dst = len(tab(a))  (wynik int)
    HALT,
    COUNT
};

struct VMInst {
    VMOp op = VMOp::NOP;
    int dst = -1, a = -1, b = -1, c = -1;   // indeksy rejestrow docelowego/zrodlowych
    long long imm = 0;              // wartosc natychmiastowa (dla LOADI)
    int target = -1;                // docelowy adres instrukcji (dla JMP/JMPIF)
    std::string func;               // nazwa funkcji (dla CALL, gdy funcIndex nieznany)
    std::vector<int> args;          // rejestry z argumentami wywolania (dla CALL)
    int funcIndex = -1;             // indeks funkcji w module (dla CALL)
};

inline int vmOpCount() { return (int)VMOp::COUNT; }
}
