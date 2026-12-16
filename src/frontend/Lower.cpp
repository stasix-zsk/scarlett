// Lower.cpp: etap "lowering" - tlumaczy AST chronionych funkcji na IR
// (Lowerer::lowerExpr/lowerStmt/lowerFunction), przydzielajac rejestry
// zmiennym i generujac etykiety skokow dla if/while.
#include "scarlett/Lower.h"
#include "scarlett/IR.h"
#include <map>
#include <memory>
#include <vector>

namespace scarlett {

namespace {
// Wynik lowerowania wyrazenia: rejestr z wartoscia + jej typ statyczny.
// Typ pozwala wybrac wlasciwy opkod dla napisow (SCAT/SEQ/SNE zamiast ADD/CMP*).
struct LRes { int reg = -1; ValueType type = ValueType::Int; };

struct Lowerer {
    IRFunction fn;
    std::map<std::string,int> vars;
    std::map<std::string,ValueType> varTypes;   // typ kazdej zmiennej (do inferencji napisow)
    std::map<std::string,int> strlits;          // deduplikacja literalow w puli stringow funkcji
    int regCount = 0;
    struct LoopCtx { std::string start, body, end, cont; bool isSwitch=false; };
    std::vector<LoopCtx> loops;
    int newReg() { return regCount++; }
    IRModule& mod;
    const std::map<std::string,std::string>& aliases;
    const std::map<std::string,ValueType>& funcRet;  // typ zwracany funkcji (po nazwie zrodlowej)

    Lowerer(IRModule& m, const std::map<std::string,std::string>& a, const std::map<std::string,ValueType>& fr)
        : mod(m), aliases(a), funcRet(fr) {}

    // Zapamietuje pierwszy blad tlumaczenia (konstrukcja poza podzbiorem).
    void fail(const std::string& msg) { if (mod.error.empty()) mod.error = msg; }

    // Zwraca zastepcza wartosc po bledzie, by dalsze lowerowanie bylo bezpieczne.
    LRes failInt(const std::string& msg) {
        fail(msg);
        int r = newReg();
        IRInst i; i.op = IROp::LOADI; i.dst = r; i.imm = 0; fn.code.push_back(i);
        return {r, ValueType::Int};
    }

    // Interuje literal napisowy w puli funkcji, zwracajac jego indeks.
    int internStr(const std::string& s) {
        auto it = strlits.find(s);
        if (it != strlits.end()) return it->second;
        int idx = (int)fn.strpool.size();
        fn.strpool.push_back(s);
        strlits[s] = idx;
        return idx;
    }

    // Wymusza reprezentacje napisowa: int/bool -> dziesietnie, char -> jednobajtowy napis.
    LRes toStr(LRes v) {
        if (v.type == ValueType::Str) return v;
        int r = newReg();
        IRInst i;
        i.op = (v.type == ValueType::Char) ? IROp::CTOS : IROp::ITOS;
        i.dst = r; i.a = v.reg;
        fn.code.push_back(i);
        return {r, ValueType::Str};
    }

    // Konkatenuje dwa wyrazenia jako napisy (z niejawna konwersja int/char/bool).
    LRes concatStrings(LRes L, LRes R) {
        LRes A = toStr(L), B = toStr(R);
        int t = newReg();
        IRInst i; i.op=IROp::SCAT; i.dst=t; i.a=A.reg; i.b=B.reg;
        fn.code.push_back(i);
        return {t, ValueType::Str};
    }

    LRes lowerExpr(const std::shared_ptr<Expr>& e) {
        if (!e) return {-1, ValueType::Int};
        if (e->kind == Expr::IntLit) {
            int r = newReg();
            IRInst i; i.op=IROp::LOADI; i.dst=r; i.imm=e->intVal; fn.code.push_back(i);
            return {r, ValueType::Int};
        }
        if (e->kind == Expr::BoolLit) {
            int r = newReg();
            IRInst i; i.op=IROp::LOADI; i.dst=r; i.imm=e->boolVal?1:0; fn.code.push_back(i);
            return {r, ValueType::Bool};
        }
        if (e->kind == Expr::StrLit) {
            int r = newReg();
            IRInst i; i.op=IROp::LOADS; i.dst=r; i.imm=internStr(e->strVal); fn.code.push_back(i);
            return {r, ValueType::Str};
        }
        if (e->kind == Expr::CharLit) {
            int r = newReg();
            IRInst i; i.op=IROp::LOADI; i.dst=r; i.imm=e->intVal; fn.code.push_back(i);
            return {r, ValueType::Char};
        }
        if (e->kind == Expr::Var) {
            auto it = vars.find(e->name);
            if (it == vars.end()) {
                int r = newReg(); vars[e->name]=r; varTypes[e->name]=ValueType::Int;
                IRInst i; i.op=IROp::LOADI; i.dst=r; i.imm=0; fn.code.push_back(i);
                return {r, ValueType::Int};
            }
            ValueType t = ValueType::Int;
            auto vt = varTypes.find(e->name); if (vt != varTypes.end()) t = vt->second;
            return {it->second, t};
        }
        if (e->kind == Expr::Index) {
            LRes base = lowerExpr(e->left);
            LRes idx = lowerExpr(e->right);
            if (base.type == ValueType::Arr) {
                // indeksowanie tablicy: odczyt elementu int (poza zakresem => 0)
                int r = newReg();
                IRInst i; i.op=IROp::AGET; i.dst=r; i.a=base.reg; i.b=idx.reg; fn.code.push_back(i);
                return {r, ValueType::Int};
            }
            LRes h = toStr(base);
            int r = newReg();
            IRInst i; i.op=IROp::SIDX; i.dst=r; i.a=h.reg; i.b=idx.reg; fn.code.push_back(i);
            return {r, ValueType::Char};
        }
        if (e->kind == Expr::Unary) {
            LRes v = lowerExpr(e->operand);
            if (v.type == ValueType::Str || v.type == ValueType::Arr)
                return failInt("nieobslugiwany operator jednoargumentowy na " + std::string(v.type==ValueType::Arr?"tablicy":"napisie") + ": " + e->op);
            int r = newReg();
            IRInst i;
            if (e->op == "-") { i.op=IROp::NEG; }
            else { i.op=IROp::NOT; }
            i.dst=r; i.a=v.reg; fn.code.push_back(i);
            return {r, e->op=="-" ? ValueType::Int : ValueType::Bool};
        }
        if (e->kind == Expr::Binary) {
            if (e->op == "=") {
                if (e->left && e->left->kind == Expr::Index) {
                    if (!(e->left->left && e->left->left->kind == Expr::Var))
                        return failInt("nieobslugiwany cel przypisania");
                    // zapis do indeksu: s[i] = c (nowy uchwyt => semantyka wartosci)
                    LRes base = lowerExpr(e->left->left);
                    LRes idx = lowerExpr(e->left->right);
                    LRes rhs = lowerExpr(e->right);
                    if (base.type == ValueType::Arr) {
                        // zapis do elementu tablicy: mutacja w miejscu (semantyka referencji)
                        IRInst i; i.op=IROp::ASET; i.dst=base.reg; i.a=base.reg; i.b=idx.reg; i.c=rhs.reg;
                        fn.code.push_back(i);
                        return {rhs.reg, ValueType::Int};
                    }
                    int outReg = base.reg;
                    IRInst i; i.op=IROp::SIDXSET; i.dst=outReg; i.a=base.reg; i.b=idx.reg; i.c=rhs.reg;
                    fn.code.push_back(i);
                    return {outReg, ValueType::Char};
                }
                LRes rhs = lowerExpr(e->right);
                if (e->left && e->left->kind == Expr::Var) {
                    auto it = vars.find(e->left->name);
                    int vr;
                    if (it == vars.end()) { vr = newReg(); vars[e->left->name]=vr; varTypes[e->left->name]=rhs.type; }
                    else vr = it->second;
                    IRInst m; m.op=IROp::MOV; m.dst=vr; m.a=rhs.reg; fn.code.push_back(m);
                    ValueType t = rhs.type;
                    auto vt = varTypes.find(e->left->name); if (vt != varTypes.end()) t = vt->second;
                    return {vr, t};
                }
                return failInt("nieobslugiwany cel przypisania");
            }
            LRes L = lowerExpr(e->left);
            LRes R = lowerExpr(e->right);
            std::string op = e->op;
            if (L.type==ValueType::Arr || R.type==ValueType::Arr)
                return failInt("nieobslugiwana operacja na tablicy: " + op);
            bool hasStr = (L.type==ValueType::Str || R.type==ValueType::Str);
            // '+' na napisach (z niejawna konwersja int/char) => konkatenacja
            if (op == "+") {
                if (hasStr) return concatStrings(L, R);
                int t = newReg();
                IRInst i; i.op=IROp::ADD; i.dst=t; i.a=L.reg; i.b=R.reg; fn.code.push_back(i);
                return {t, ValueType::Int};
            }
            // rownosc/nierownosc z udzialem napisu (String/Char/Int konwertowane do napisu)
            if (hasStr && (op=="==" || op=="!=")) {
                LRes A=toStr(L), B=toStr(R);
                int t=newReg();
                IRInst i; i.op=(op=="==")?IROp::SEQ:IROp::SNE; i.dst=t; i.a=A.reg; i.b=B.reg; fn.code.push_back(i);
                return {t, ValueType::Bool};
            }
            // porzadek leksykograficzny napisow: <, >, <=, >=
            if (hasStr && (op=="<"||op==">"||op=="<="||op==">=")) {
                LRes A=toStr(L), B=toStr(R);
                int cmp=newReg();
                IRInst c; c.op=IROp::SCMP; c.dst=cmp; c.a=A.reg; c.b=B.reg; fn.code.push_back(c);
                int z=newReg();
                IRInst zz; zz.op=IROp::LOADI; zz.dst=z; zz.imm=0; fn.code.push_back(zz);
                int t=newReg();
                IRInst j; j.dst=t; j.a=cmp; j.b=z;
                if (op=="<") j.op=IROp::CMPLT;
                else if (op==">") j.op=IROp::CMPGT;
                else if (op=="<=") j.op=IROp::CMPLE;
                else j.op=IROp::CMPGE;
                fn.code.push_back(j);
                return {t, ValueType::Bool};
            }
            if (hasStr)
                return failInt("nieobslugiwany operator na napisach: " + op);
            // operatory liczbowe/bitowe/logiczne (char promuje sie do int)
            int t = newReg();
            IRInst i; i.dst=t; i.a=L.reg; i.b=R.reg;
            ValueType rt = ValueType::Int;
            if (op=="+") i.op=IROp::ADD;
            else if (op=="-") i.op=IROp::SUB;
            else if (op=="*") i.op=IROp::MUL;
            else if (op=="/") i.op=IROp::DIV;
            else if (op=="%") i.op=IROp::MOD;
            else if (op=="==") { i.op=IROp::CMPEQ; rt=ValueType::Bool; }
            else if (op=="!=") { i.op=IROp::CMPNE; rt=ValueType::Bool; }
            else if (op=="<")  { i.op=IROp::CMPLT; rt=ValueType::Bool; }
            else if (op=="<=") { i.op=IROp::CMPLE; rt=ValueType::Bool; }
            else if (op==">")  { i.op=IROp::CMPGT; rt=ValueType::Bool; }
            else if (op==">=") { i.op=IROp::CMPGE; rt=ValueType::Bool; }
            else if (op=="&&") { i.op=IROp::AND; rt=ValueType::Bool; }
            else if (op=="||") { i.op=IROp::OR; rt=ValueType::Bool; }
            else if (op=="&") i.op=IROp::BAND;
            else if (op=="|") i.op=IROp::BOR;
            else if (op=="^") i.op=IROp::XOR;
            else return failInt("nieobslugiwany operator: " + op);
            fn.code.push_back(i);
            return {t, rt};
        }
        if (e->kind == Expr::Call) {
            static const char* kBuiltinNames[] = {"len","length","size","empty","at","substr",
                                                  "append","push_back","clear","front","back"};
            bool isBuiltin = false;
            for (const char* n : kBuiltinNames) if (e->name == n) { isBuiltin = true; break; }
            if (e->method && !isBuiltin)
                return failInt("nieobslugiwana metoda: " + e->name);
            if (isBuiltin) {
                int minArgs = 1, maxArgs = 1;
                if (e->name=="at" || e->name=="append" || e->name=="push_back") { minArgs = 2; maxArgs = 2; }
                else if (e->name=="substr") { minArgs = 2; maxArgs = 3; }
                if ((int)e->args.size() < minArgs || (int)e->args.size() > maxArgs)
                    return failInt(std::string(e->method ? "zla liczba argumentow metody: "
                                                         : "zla liczba argumentow funkcji: ") + e->name);
            }
            // wbudowane napisowe (dzialaja jako funkcje oraz jako metody: s.length(), s.at(i), ...)
            if ((e->name=="len" || e->name=="length" || e->name=="size") && e->args.size()==1) {
                LRes a = lowerExpr(e->args[0]);
                if (a.type == ValueType::Arr) {
                    // dlugosc tablicy int (len(a) / a.size())
                    int r = newReg();
                    IRInst i; i.op=IROp::ALEN; i.dst=r; i.a=a.reg; fn.code.push_back(i);
                    return {r, ValueType::Int};
                }
                LRes h = toStr(a);
                int r = newReg();
                IRInst i; i.op=IROp::SLEN; i.dst=r; i.a=h.reg; fn.code.push_back(i);
                return {r, ValueType::Int};
            }
            if (e->name=="empty" && e->args.size()==1) {
                LRes h = toStr(lowerExpr(e->args[0]));
                int lr = newReg(); IRInst li; li.op=IROp::SLEN; li.dst=lr; li.a=h.reg; fn.code.push_back(li);
                int zr = newReg(); IRInst zi; zi.op=IROp::LOADI; zi.dst=zr; zi.imm=0; fn.code.push_back(zi);
                int t = newReg(); IRInst ci; ci.op=IROp::CMPEQ; ci.dst=t; ci.a=lr; ci.b=zr; fn.code.push_back(ci);
                return {t, ValueType::Bool};
            }
            if (e->name=="at" && e->args.size()==2) {
                LRes h = toStr(lowerExpr(e->args[0]));
                LRes idx = lowerExpr(e->args[1]);
                int r = newReg();
                IRInst i; i.op=IROp::SIDX; i.dst=r; i.a=h.reg; i.b=idx.reg; fn.code.push_back(i);
                return {r, ValueType::Char};
            }
            if (e->name=="substr" && (e->args.size()==2 || e->args.size()==3)) {
                LRes h = toStr(lowerExpr(e->args[0]));
                int posReg = lowerExpr(e->args[1]).reg;
                int lenReg;
                if (e->args.size()==3) lenReg = lowerExpr(e->args[2]).reg;
                else { lenReg = newReg(); IRInst li; li.op=IROp::LOADI; li.dst=lenReg; li.imm=-1; fn.code.push_back(li); }
                int r = newReg();
                IRInst i; i.op=IROp::SSUB; i.dst=r; i.a=h.reg; i.b=posReg; i.c=lenReg; fn.code.push_back(i);
                return {r, ValueType::Str};
            }
            if (e->name=="append" && e->args.size()==2) {
                LRes recv = lowerExpr(e->args[0]);
                LRes arg = lowerExpr(e->args[1]);
                LRes cat = concatStrings(recv, arg);
                // metoda mutuje odbiorce (z zachowaniem semantyki wartosci)
                if (e->method && e->args[0] && e->args[0]->kind == Expr::Var) {
                    IRInst m; m.op=IROp::MOV; m.dst=recv.reg; m.a=cat.reg; fn.code.push_back(m);
                    return {recv.reg, ValueType::Str};
                }
                return cat;
            }
            if (e->name=="push_back" && e->args.size()==2) {
                LRes recv = lowerExpr(e->args[0]);
                LRes arg = lowerExpr(e->args[1]);
                LRes h = toStr(recv);
                LRes astr;
                if (arg.type == ValueType::Str) {
                    astr = arg;
                } else {
                    // push_back(65) i push_back('A') doklejaja znak o danym kodzie
                    int cr = newReg(); IRInst ci; ci.op=IROp::CTOS; ci.dst=cr; ci.a=arg.reg; fn.code.push_back(ci);
                    astr = {cr, ValueType::Str};
                }
                int catReg = newReg();
                IRInst sc; sc.op=IROp::SCAT; sc.dst=catReg; sc.a=h.reg; sc.b=astr.reg; fn.code.push_back(sc);
                if (e->method && e->args[0] && e->args[0]->kind == Expr::Var) {
                    IRInst m; m.op=IROp::MOV; m.dst=recv.reg; m.a=catReg; fn.code.push_back(m);
                    return {recv.reg, ValueType::Str};
                }
                return {catReg, ValueType::Str};
            }
            if (e->name=="clear" && e->args.size()==1) {
                LRes recv = lowerExpr(e->args[0]);
                int er = newReg();
                IRInst li; li.op=IROp::LOADS; li.dst=er; li.imm=internStr(""); fn.code.push_back(li);
                if (e->args[0] && e->args[0]->kind == Expr::Var) {
                    IRInst m; m.op=IROp::MOV; m.dst=recv.reg; m.a=er; fn.code.push_back(m);
                    return {recv.reg, ValueType::Void};
                }
                return {er, ValueType::Str};
            }
            if (e->name=="front" && e->args.size()==1) {
                LRes h = toStr(lowerExpr(e->args[0]));
                int zr = newReg(); IRInst zi; zi.op=IROp::LOADI; zi.dst=zr; zi.imm=0; fn.code.push_back(zi);
                int r = newReg(); IRInst i; i.op=IROp::SIDX; i.dst=r; i.a=h.reg; i.b=zr; fn.code.push_back(i);
                return {r, ValueType::Char};
            }
            if (e->name=="back" && e->args.size()==1) {
                LRes h = toStr(lowerExpr(e->args[0]));
                int lr = newReg(); IRInst li; li.op=IROp::SLEN; li.dst=lr; li.a=h.reg; fn.code.push_back(li);
                int one = newReg(); IRInst oi; oi.op=IROp::LOADI; oi.dst=one; oi.imm=1; fn.code.push_back(oi);
                int idx = newReg(); IRInst si; si.op=IROp::SUB; si.dst=idx; si.a=lr; si.b=one; fn.code.push_back(si);
                int r = newReg();                 IRInst i; i.op=IROp::SIDX; i.dst=r; i.a=h.reg; i.b=idx; fn.code.push_back(i);
                return {r, ValueType::Char};
            }
            if (e->method)
                return failInt("nieobslugiwana metoda: " + e->name);
            std::vector<int> argRegs;
            // petla tlumaczy kolejne argumenty wywolania na rejestry
            for (auto& a : e->args) argRegs.push_back(lowerExpr(a).reg);
            int dst = newReg();
            std::string callee = e->name;
            auto it = aliases.find(callee);
            if (it != aliases.end()) callee = it->second;
            IRInst i; i.op=IROp::CALL; i.dst=dst; i.func=callee; i.args=argRegs; fn.code.push_back(i);
            ValueType rt = ValueType::Int;
            auto ct = funcRet.find(e->name); if (ct != funcRet.end()) rt = ct->second;
            return {dst, rt};
        }
        int r=newReg();
        IRInst i; i.op=IROp::LOADI; i.dst=r; i.imm=0; fn.code.push_back(i);
        return {r, ValueType::Int};
    }

    void lowerStmt(const std::shared_ptr<Stmt>& s) {
        if (!s) return;
        if (s->kind == Stmt::Block) {
            // petla tlumaczy kolejne instrukcje bloku
            for (auto& st : s->stmts) lowerStmt(st);
            return;
        }
        if (s->kind == Stmt::VarDecl && s->isArray) {
            // tablica lokalna int: alokacja na stercie tablic, rejestr trzyma uchwyt
            int arrReg = newReg();
            vars[s->name]=arrReg;
            varTypes[s->name]=ValueType::Arr;
            int sizeReg;
            if (s->arrSize) {
                sizeReg = lowerExpr(s->arrSize).reg;        // jawny rozmiar: int a[N]
            } else {
                sizeReg = newReg();                         // rozmiar wywnioskowany z inicjalizatora
                IRInst li; li.op=IROp::LOADI; li.dst=sizeReg; li.imm=(long long)s->elems.size(); fn.code.push_back(li);
            }
            IRInst an; an.op=IROp::ANEW; an.dst=arrReg; an.a=sizeReg; fn.code.push_back(an);
            // inicjalizacja klamrowa {e0, e1, ...}: zapis kolejnych elementow
            for (size_t k=0;k<s->elems.size();++k) {
                int idxReg = newReg();
                IRInst li; li.op=IROp::LOADI; li.dst=idxReg; li.imm=(long long)k; fn.code.push_back(li);
                LRes val = lowerExpr(s->elems[k]);
                IRInst as; as.op=IROp::ASET; as.dst=arrReg; as.a=arrReg; as.b=idxReg; as.c=val.reg; fn.code.push_back(as);
            }
            return;
        }
        if (s->kind == Stmt::VarDecl) {
            int r = newReg();
            vars[s->name]=r;
            varTypes[s->name]=s->type;
            if (s->init) {
                LRes v = lowerExpr(s->init);
                IRInst m; m.op=IROp::MOV; m.dst=r; m.a=v.reg; fn.code.push_back(m);
            } else if (s->type == ValueType::Str) {
                // niezainicjalizowany napis = pusty napis (poprawny uchwyt na stercie)
                IRInst i; i.op=IROp::LOADS; i.dst=r; i.imm=internStr(""); fn.code.push_back(i);
            } else {
                IRInst i; i.op=IROp::LOADI; i.dst=r; i.imm=0; fn.code.push_back(i);
            }
            return;
        }
        if (s->kind == Stmt::Assign) {
            LRes rhs = lowerExpr(s->expr);
            auto it = vars.find(s->name);
            int vr;
            if (it == vars.end()) { vr = newReg(); vars[s->name]=vr; varTypes[s->name]=rhs.type; }
            else vr = it->second;
            IRInst m; m.op=IROp::MOV; m.dst=vr; m.a=rhs.reg; fn.code.push_back(m);
            return;
        }
        if (s->kind == Stmt::ExprStmt) {
            if (s->expr) lowerExpr(s->expr);
            return;
        }
        if (s->kind == Stmt::If) {
            int c = lowerExpr(s->cond).reg;
            std::string Lthen = "L"+std::to_string(fn.code.size())+"t";
            std::string Lend = "L"+std::to_string(fn.code.size())+"e";
            IRInst bif; bif.op=IROp::JMPIF; bif.a=c; bif.label=Lthen; fn.code.push_back(bif);
            if (s->elseStmt) lowerStmt(s->elseStmt);
            IRInst jmp; jmp.op=IROp::JMP; jmp.label=Lend; fn.code.push_back(jmp);
            IRInst lab; lab.op=IROp::LABEL; lab.label=Lthen; fn.code.push_back(lab);
            lowerStmt(s->thenStmt);
            IRInst lab2; lab2.op=IROp::LABEL; lab2.label=Lend; fn.code.push_back(lab2);
            return;
        }
        if (s->kind == Stmt::While) {
            std::string Lstart = "L"+std::to_string(fn.code.size())+"s";
            std::string Lbody = "L"+std::to_string(fn.code.size())+"b";
            std::string Lend = "L"+std::to_string(fn.code.size())+"w";
            IRInst lab; lab.op=IROp::LABEL; lab.label=Lstart; fn.code.push_back(lab);
            int c = lowerExpr(s->cond).reg;
            IRInst bif; bif.op=IROp::JMPIF; bif.a=c; bif.label=Lbody; fn.code.push_back(bif);
            IRInst jmp; jmp.op=IROp::JMP; jmp.label=Lend; fn.code.push_back(jmp);
            IRInst labb; labb.op=IROp::LABEL; labb.label=Lbody; fn.code.push_back(labb);
            loops.push_back({Lstart, Lbody, Lend, Lstart});
            lowerStmt(s->body);
            loops.pop_back();
            IRInst jmp2; jmp2.op=IROp::JMP; jmp2.label=Lstart; fn.code.push_back(jmp2);
            IRInst labe; labe.op=IROp::LABEL; labe.label=Lend; fn.code.push_back(labe);
            return;
        }
        if (s->kind == Stmt::For) {
            // for desugaruje sie do: init ; start: if(cond) goto body else goto end ;
            //                        body: <cialo> ; cont: <krok> ; goto start ; end:
            if (s->forInit) lowerStmt(s->forInit);
            std::string Lstart = "L"+std::to_string(fn.code.size())+"fs";
            std::string Lbody  = "L"+std::to_string(fn.code.size())+"fb";
            std::string Lcont  = "L"+std::to_string(fn.code.size())+"fc";
            std::string Lend   = "L"+std::to_string(fn.code.size())+"fe";
            IRInst lab; lab.op=IROp::LABEL; lab.label=Lstart; fn.code.push_back(lab);
            if (s->cond) {
                // pusty warunek (for(;;)) = petla bez testu, wychodzi tylko przez return
                int c = lowerExpr(s->cond).reg;
                IRInst bif; bif.op=IROp::JMPIF; bif.a=c; bif.label=Lbody; fn.code.push_back(bif);
                IRInst jmp; jmp.op=IROp::JMP; jmp.label=Lend; fn.code.push_back(jmp);
                IRInst labb; labb.op=IROp::LABEL; labb.label=Lbody; fn.code.push_back(labb);
            }
            loops.push_back({Lstart, Lbody, Lend, Lcont});
            lowerStmt(s->body);
            loops.pop_back();
            IRInst labc; labc.op=IROp::LABEL; labc.label=Lcont; fn.code.push_back(labc);
            if (s->forPost) lowerExpr(s->forPost);
            IRInst jmp2f; jmp2f.op=IROp::JMP; jmp2f.label=Lstart; fn.code.push_back(jmp2f);
            IRInst labe; labe.op=IROp::LABEL; labe.label=Lend; fn.code.push_back(labe);
            return;
        }
        if (s->kind == Stmt::Switch) {
            // switch desugaruje sie do: oblicz wartosc raz; sekcja rozsylania
            // (porownaj z kazda etykieta case i skocz do jej ciala); jesli nic nie
            // pasuje -> default albo koniec. Ciala wypisywane w kolejnosci zrodlowej,
            // bez skokow miedzy nimi, co zachowuje przechodzenie (fallthrough).
            // break w switch wychodzi do Lend; continue odnosi sie do najblizszej petli.
            LRes v = lowerExpr(s->cond);
            int base = (int)fn.code.size();
            std::string Lend = "L"+std::to_string(base)+"swe";
            std::vector<std::string> clauseLabels(s->stmts.size());
            std::string defaultLabel;
            // sekcja rozsylania: dla kazdego case porownanie rownosciowe + skok warunkowy
            for (size_t k=0;k<s->stmts.size();++k) {
                if (s->stmts[k]->kind == Stmt::Case) {
                    clauseLabels[k] = "L"+std::to_string(base)+"sc"+std::to_string(k);
                    LRes cv = lowerExpr(s->stmts[k]->expr);
                    int t = newReg();
                    IRInst cmp; cmp.op=IROp::CMPEQ; cmp.dst=t; cmp.a=v.reg; cmp.b=cv.reg; fn.code.push_back(cmp);
                    IRInst bif; bif.op=IROp::JMPIF; bif.a=t; bif.label=clauseLabels[k]; fn.code.push_back(bif);
                } else if (s->stmts[k]->kind == Stmt::Default) {
                    clauseLabels[k] = "L"+std::to_string(base)+"sd"+std::to_string(k);
                    defaultLabel = clauseLabels[k];
                }
            }
            IRInst jmp; jmp.op=IROp::JMP; jmp.label = defaultLabel.empty() ? Lend : defaultLabel; fn.code.push_back(jmp);
            // sekcja cial: etykieta w miejscu kazdego case/default, reszta to zwykle instrukcje
            loops.push_back({Lend, Lend, Lend, "", true});
            for (size_t k=0;k<s->stmts.size();++k) {
                if (s->stmts[k]->kind == Stmt::Case || s->stmts[k]->kind == Stmt::Default) {
                    IRInst lab; lab.op=IROp::LABEL; lab.label=clauseLabels[k]; fn.code.push_back(lab);
                } else {
                    lowerStmt(s->stmts[k]);
                }
            }
            loops.pop_back();
            IRInst labe; labe.op=IROp::LABEL; labe.label=Lend; fn.code.push_back(labe);
            return;
        }
        if (s->kind == Stmt::DoWhile) {
            std::string Lbody = "L"+std::to_string(fn.code.size())+"d";
            std::string Lcond = "L"+std::to_string(fn.code.size())+"dc";
            std::string Lend  = "L"+std::to_string(fn.code.size())+"de";
            IRInst lab; lab.op=IROp::LABEL; lab.label=Lbody; fn.code.push_back(lab);
            loops.push_back({Lbody, Lbody, Lend, Lcond});
            lowerStmt(s->body);
            loops.pop_back();
            IRInst labc; labc.op=IROp::LABEL; labc.label=Lcond; fn.code.push_back(labc);
            int c = lowerExpr(s->cond).reg;
            IRInst bif; bif.op=IROp::JMPIF; bif.a=c; bif.label=Lbody; fn.code.push_back(bif);
            IRInst labe; labe.op=IROp::LABEL; labe.label=Lend; fn.code.push_back(labe);
            return;
        }
        if (s->kind == Stmt::Break) {
            if (loops.empty()) { fail("break poza petla"); return; }
            IRInst jmp; jmp.op=IROp::JMP; jmp.label=loops.back().end; fn.code.push_back(jmp);
            return;
        }
        if (s->kind == Stmt::Continue) {
            // continue odnosi sie do najblizszej PETLI (switch pomijamy, jak w C++)
            int li = -1;
            for (int k=(int)loops.size()-1; k>=0; --k) if (!loops[k].isSwitch) { li = k; break; }
            if (li < 0) { fail("continue poza petla"); return; }
            IRInst jmp; jmp.op=IROp::JMP; jmp.label=loops[li].cont; fn.code.push_back(jmp);
            return;
        }
        if (s->kind == Stmt::Return) {
            if (s->expr) {
                int v = lowerExpr(s->expr).reg;
                IRInst r; r.op=IROp::RET; r.a=v; fn.code.push_back(r);
            } else {
                IRInst r; r.op=IROp::RETV; fn.code.push_back(r);
            }
            return;
        }
    }

    IRFunction lowerFunction(const Function& f) {
        fn = IRFunction();
        std::string vmn = f.vmName.empty() ? f.name : f.vmName;
        fn.name = vmn;
        fn.vmName = vmn;
        fn.retType = f.retType;
        fn.isProtected = f.protect;
        vars.clear();
        varTypes.clear();
        strlits.clear();
        regCount = 0;
        // petla przydziela rejestry kolejnym parametrom funkcji
        for (auto& p : f.params) {
            fn.params.push_back({p.type, p.name});
            vars[p.name] = regCount++;
            varTypes[p.name] = p.type;
        }
        if (f.body) lowerStmt(f.body);
        if (fn.code.empty() || (fn.code.back().op != IROp::RET && fn.code.back().op != IROp::RETV)) {
            if (fn.retType == ValueType::Void) { IRInst r; r.op=IROp::RETV; fn.code.push_back(r); }
            else { IRInst r; r.op=IROp::LOADI; r.dst=newReg(); r.imm=0; fn.code.push_back(r); IRInst rr; rr.op=IROp::RET; rr.a=fn.code.back().dst; fn.code.push_back(rr); }
        }
        fn.regCount = regCount;
        if (fn.regCount < (int)fn.params.size()) fn.regCount = (int)fn.params.size();
        return fn;
    }
};

}

IRModule lowerProgram(const Program& prog, const std::map<std::string,std::string>& aliases) {
    IRModule mod;
    // mapa typow zwracanych (po nazwie zrodlowej funkcji) - do inferencji typu
    // wyniku wywolania (np. konkatenacja wyniku funkcji zwracajacej string).
    std::map<std::string,ValueType> funcRet;
    for (auto& f : prog.functions) funcRet[f.name] = f.retType;
    // petla tlumaczy kazda chroniona funkcje programu na funkcje IR
    for (auto& f : prog.functions) {
        if (!f.protect) continue;
        Lowerer L(mod, aliases, funcRet);
        IRFunction irf = L.lowerFunction(f);
        mod.functions.push_back(irf);
    }
    return mod;
}
}
