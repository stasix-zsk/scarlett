// Parser.cpp: implementacja tokenizera i parsera prostego podzbioru C++
// (int/bool/void, arytmetyka, if/while, wywolania funkcji, return) -
// zamienia kod zrodlowy na drzewo AST zgodne z opisem w Parser.h.
#include "scarlett/Parser.h"
#include <cctype>
#include <stdexcept>

namespace scarlett {

static bool isIdentStart(char c){ return std::isalpha((unsigned char)c) || c=='_'; }
static bool isIdentChar(char c){ return std::isalnum((unsigned char)c) || c=='_'; }

// Dekoduje sekwencje ucieczki zaczynajaca sie od src[j] == '\\' (backslash).
// Zwraca kod wynikowego bajtu i przesuwa j za koniec sekwencji. Wspolne dla
// literalow napisowych ("...") i znakowych ('...'), by obie sciezki obslugiwaly
// ten sam zestaw: proste (\n \t \r \a \b \f \v \0 \\ \" \' \?), szesnastkowe
// (\xHH... - dowolna liczba cyfr hex, brany mlodszy bajt) oraz osemkowe
// (\ooo - do trzech cyfr 0-7). Nieznana sekwencja zwraca sam znak po backslashu.
static unsigned char decodeEscape(const std::string& src, size_t& j) {
    ++j; // pomin backslash
    if (j >= src.size()) return (unsigned char)'\\';
    char e = src[j];
    // osemkowe: \ooo (1-3 cyfry 0-7) - obejmuje tez \0 jako bajt zerowy
    if (e >= '0' && e <= '7') {
        int val = 0, n = 0;
        while (j < src.size() && src[j] >= '0' && src[j] <= '7' && n < 3) {
            val = val * 8 + (src[j] - '0'); ++j; ++n;
        }
        return (unsigned char)val;
    }
    // szesnastkowe: \xHH... (co najmniej jedna cyfra hex, inaczej zwykle 'x')
    if (e == 'x') {
        ++j;
        if (j >= src.size() || !std::isxdigit((unsigned char)src[j])) return (unsigned char)'x';
        int val = 0;
        while (j < src.size() && std::isxdigit((unsigned char)src[j])) {
            char h = src[j];
            int d = (h>='0'&&h<='9') ? h-'0' : (std::tolower((unsigned char)h)-'a'+10);
            val = val * 16 + d; ++j;
        }
        return (unsigned char)val;
    }
    // proste sekwencje jednoznakowe
    ++j;
    switch (e) {
        case 'n': return (unsigned char)'\n';
        case 't': return (unsigned char)'\t';
        case 'r': return (unsigned char)'\r';
        case 'a': return (unsigned char)'\a';
        case 'b': return (unsigned char)'\b';
        case 'f': return (unsigned char)'\f';
        case 'v': return (unsigned char)'\v';
        case '\\': return (unsigned char)'\\';
        case '"': return (unsigned char)'"';
        case '\'': return (unsigned char)'\'';
        case '?': return (unsigned char)'?';
        default: return (unsigned char)e;
    }
}

Parser::Parser(const std::string& src): src_(src) { tokenize(); }

void Parser::tokenize() {
    size_t i = 0;
    // petla glowna: przechodzi przez caly kod zrodlowy znak po znaku
    while (i < src_.size()) {
        char c = src_[i];
        if (c==' '||c=='\t'||c=='\r'||c=='\n') { ++i; continue; }
        if (c=='#') { while (i<src_.size() && src_[i]!='\n') ++i; continue; } // pomija dyrektywy preprocesora (#include itp.)
        if (c=='/' && i+1<src_.size() && src_[i+1]=='/') { while (i<src_.size() && src_[i]!='\n') ++i; continue; } // pomija komentarz //
        if (c=='/' && i+1<src_.size() && src_[i+1]=='*') { i+=2; while (i+1<src_.size() && !(src_[i]=='*'&&src_[i+1]=='/')) ++i; i+=2; continue; } // pomija komentarz /* */
        Token t; t.pos=i;
        if (isIdentStart(c)) {
            size_t j=i; while (j<src_.size() && isIdentChar(src_[j])) ++j; // zbiera znaki identyfikatora
            t.type=Token::Ident; t.text=src_.substr(i,j-i); i=j;
            if (t.text=="int"||t.text=="bool"||t.text=="void"||t.text=="string"||t.text=="char"||t.text=="if"||t.text=="else"||t.text=="while"||t.text=="do"||t.text=="for"||t.text=="switch"||t.text=="case"||t.text=="default"||t.text=="break"||t.text=="continue"||t.text=="return"||t.text=="true"||t.text=="false") t.type=Token::Kw;
            // ergonomia podzbioru: "std::string" (z dowolnymi odstepami) traktujemy
            // jak pojedynczy typ "string", by akceptowac naturalny zapis C++.
            if (t.text=="std") {
                size_t k=i;
                while (k<src_.size() && (src_[k]==' '||src_[k]=='\t'||src_[k]=='\r'||src_[k]=='\n')) ++k;
                if (k+1<src_.size() && src_[k]==':' && src_[k+1]==':') {
                    k+=2;
                    while (k<src_.size() && (src_[k]==' '||src_[k]=='\t'||src_[k]=='\r'||src_[k]=='\n')) ++k;
                    size_t m=k; while (m<src_.size() && isIdentChar(src_[m])) ++m;
                    if (src_.substr(k,m-k)=="string") { t.text="string"; t.type=Token::Kw; i=m; }
                }
            }
        } else if (std::isdigit((unsigned char)c)) {
            size_t j=i; while (j<src_.size() && std::isdigit((unsigned char)src_[j])) ++j; // zbiera cyfry liczby
            t.type=Token::Number; t.text=src_.substr(i,j-i); i=j;
        } else if (c=='"') {
            size_t j=i+1; std::string s;
            // zbiera znaki napisu, obslugujac sekwencje ucieczki (zob. decodeEscape)
            while (j<src_.size() && src_[j]!='"') {
                if (src_[j]=='\\' && j+1<src_.size()) {
                    s += (char)decodeEscape(src_, j);
                } else { s+=src_[j]; ++j; }
            }
            t.type=Token::Str; t.text=s; i=j+1;
        } else if (c=='\'') {
            size_t j=i+1; unsigned char code=0;
            // pojedynczy znak w apostrofach, z sekwencjami ucieczki (zob. decodeEscape)
            if (j<src_.size() && src_[j]=='\\' && j+1<src_.size()) {
                code = decodeEscape(src_, j);
            } else if (j<src_.size()) {
                code=(unsigned char)src_[j]; ++j;
            }
            while (j<src_.size() && src_[j]!='\'') ++j; // pomija ewentualne znaki do zamykajacego apostrofu
            t.type=Token::Char; t.text=std::to_string((unsigned)code); i=j+1;
        } else {
            std::string two = src_.substr(i,2);
            if (two=="=="||two=="!="||two=="<="||two==">="||two=="&&"||two=="||"||two=="<<"||two==">>"||two=="::"||two=="+="||two=="-="||two=="*="||two=="/="||two=="%="||two=="->") { t.type=Token::Op; t.text=two; i+=2; }
            else if (c=='['||c==']'||c=='('||c==')'||c=='{'||c=='}'||c==';'||c==','||c=='=') { t.type=Token::Punct; t.text=std::string(1,c); i++; }
            else { t.type=Token::Op; t.text=std::string(1,c); i++; }
        }
        toks_.push_back(t);
    }
    Token eof; eof.type=Token::Eof; eof.text=""; eof.pos=src_.size(); toks_.push_back(eof);
}

Token& Parser::peek(size_t off){
    size_t idx=i_+off; if (idx>=toks_.size()) idx=toks_.size()-1; return toks_[idx];
}
Token Parser::next(){ if (i_<toks_.size()) return toks_[i_++]; return toks_.back(); }
bool Parser::match(const std::string& t){ if (i_<toks_.size() && toks_[i_].text==t){ ++i_; return true;} return false; }
bool Parser::matchType(Token::Type t){ if (i_<toks_.size() && toks_[i_].type==t){ ++i_; return true;} return false; }
void Parser::expect(const std::string& t){
    if (!match(t)) { if (error_.empty()) error_="expected "+t+" at pos "+std::to_string(peek().pos); }
}

ValueType Parser::parseType(){
    Token t=next();
    if (t.text=="int") return ValueType::Int;
    if (t.text=="bool") return ValueType::Bool;
    if (t.text=="void") return ValueType::Void;
    if (t.text=="string") return ValueType::Str;
    if (t.text=="char") return ValueType::Char;
    if (error_.empty()) error_="expected type";
    return ValueType::Int;
}

Program Parser::parse(){
    Program prog;
    // petla glowna: znajduje i parsuje kolejne definicje funkcji do konca pliku
    while (peek().type!=Token::Eof) {
        // petla pomija wszystko, co nie jest poczatkiem typu/atrybutu [[...]]
        while (peek().type!=Token::Eof && !(peek().text=="int"||peek().text=="bool"||peek().text=="void"||peek().text=="string"||peek().text=="char"||peek().text=="[")) {
            next();
        }
        if (peek().type==Token::Eof) break;
        bool protectAttr=false;

        // petla rozpoznaje atrybut C++ w stylu [[...]], np. [[vm_protect]]
        while (peek().text=="[" && i_+1<toks_.size() && toks_[i_+1].text=="[") {
            ++i_; ++i_;
            std::string content;
            // petla zbiera zawartosc atrybutu az do zamykajacego ]]
            while (!(peek().text=="]" && i_+1<toks_.size() && toks_[i_+1].text=="]") && peek().type!=Token::Eof) {
                content += peek().text; ++i_;
            }
            if (peek().text=="]") ++i_;
            if (peek().text=="]") ++i_;
            if (content.find("vm_protect")!=std::string::npos) protectAttr=true;
        }
        if (peek().type==Token::Eof) break;
        if (prog.functions.empty()) firstFuncPos_ = peek().pos;
        Function f = parseFunction(protectAttr);
        if (!error_.empty()) break;
        prog.functions.push_back(f);
    }
    return prog;
}

Function Parser::parseFunction(bool protectAttr){
    Function f;
    f.protect = protectAttr;
    f.sourceStart = peek().pos;
    f.retType = parseType();
    if (peek().type==Token::Ident) { f.name = next().text; }
    else { if(error_.empty()) error_="expected function name"; }
    expect("(");
    if (peek().text!=")") {
        // petla parsuje liste parametrow rozdzielonych przecinkami
        while (true) {
            Param p; p.type=parseType();
            if (peek().type==Token::Ident) p.name=next().text; else { if(error_.empty()) error_="param name"; }
            f.params.push_back(p);
            if (!match(",")) break;
        }
    }
    expect(")");
    while (peek().text!="{" && peek().type!=Token::Eof) next(); // pomija ewentualne specyfikatory przed cialem funkcji
    auto blk = parseBlock();
    f.body = blk;
    f.sourceEnd = peek().pos;
    return f;
}

std::shared_ptr<Stmt> Parser::parseBlock(){
    auto s = std::make_shared<Stmt>(); s->kind=Stmt::Block;
    expect("{");
    // petla parsuje kolejne instrukcje bloku az do klamry zamykajacej
    while (peek().text!="}" && peek().type!=Token::Eof) {
        s->stmts.push_back(parseStmt());
        if (!error_.empty()) return s;
    }
    expect("}");
    return s;
}

std::shared_ptr<Stmt> Parser::parseStmt(){
    if (peek().text=="if") {
        next();
        expect("(");
        auto c=parseExpr();
        expect(")");
        auto th=parseStmt();
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::If; s->cond=c; s->thenStmt=th;
        if (peek().text=="else") { next(); s->elseStmt=parseStmt(); }
        return s;
    }
    if (peek().text=="while") {
        next();
        expect("(");
        auto c=parseExpr();
        expect(")");
        auto b=parseStmt();
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::While; s->cond=c; s->body=b;
        return s;
    }
    if (peek().text=="do") {
        next();
        auto b=parseStmt();
        expect("while");
        expect("(");
        auto c=parseExpr();
        expect(")");
        expect(";");
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::DoWhile; s->body=b; s->cond=c;
        return s;
    }
    if (peek().text=="break") {
        next();
        expect(";");
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::Break;
        return s;
    }
    if (peek().text=="continue") {
        next();
        expect(";");
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::Continue;
        return s;
    }
    if (peek().text=="for") {
        // for ( init ; cond ; post ) body
        // kazda z trzech klauzul moze byc pusta (np. for(;;) to nieskonczona petla)
        next();
        expect("(");
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::For;
        // klauzula inicjujaca: deklaracja zmiennej (int/bool) albo wyrazenie, moze byc pusta
        if (peek().text!=";") {
            if (peek().text=="int"||peek().text=="bool"||peek().text=="void"||peek().text=="string"||peek().text=="char") {
                ValueType t=parseType();
                auto d=std::make_shared<Stmt>(); d->kind=Stmt::VarDecl; d->type=t;
                if (peek().type==Token::Ident) d->name=next().text;
                if (match("=")) d->init=parseExpr();
                s->forInit=d;
            } else {
                auto e=parseExpr();
                auto es=std::make_shared<Stmt>(); es->kind=Stmt::ExprStmt; es->expr=e;
                s->forInit=es;
            }
        }
        expect(";");
        // klauzula warunku: pusta oznacza warunek zawsze prawdziwy
        if (peek().text!=";") s->cond=parseExpr();
        expect(";");
        // klauzula kroku: wyrazenie wykonywane po kazdej iteracji, moze byc puste
        if (peek().text!=")") s->forPost=parseExpr();
        expect(")");
        s->body=parseStmt();
        return s;
    }
    if (peek().text=="switch") {
        // switch ( expr ) { case K: ... default: ... }
        // cialo przechowujemy jako plaska liste instrukcji w s->stmts, z markerami
        // Case (etykieta w s->expr) i Default pomieszanymi ze zwyklymi instrukcjami.
        // Pozwala to zachowac przechodzenie (fallthrough) i dowolna kolejnosc default.
        next();
        expect("(");
        auto cond=parseExpr();
        expect(")");
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::Switch; s->cond=cond;
        expect("{");
        // petla zbiera etykiety case/default oraz instrukcje cial az do klamry zamykajacej
        while (peek().text!="}" && peek().type!=Token::Eof) {
            if (peek().text=="case") {
                next();
                auto ce=parseExpr();
                expect(":");
                auto cs=std::make_shared<Stmt>(); cs->kind=Stmt::Case; cs->expr=ce;
                s->stmts.push_back(cs);
            } else if (peek().text=="default") {
                next();
                expect(":");
                auto ds=std::make_shared<Stmt>(); ds->kind=Stmt::Default;
                s->stmts.push_back(ds);
            } else {
                s->stmts.push_back(parseStmt());
                if (!error_.empty()) return s;
            }
        }
        expect("}");
        return s;
    }
    if (peek().text=="return") {
        next();
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::Return;
        if (peek().text!=";") s->expr=parseExpr();
        expect(";");
        return s;
    }
    if (peek().text==";") { next(); auto s=std::make_shared<Stmt>(); s->kind=Stmt::Block; return s; } // pusta instrukcja, np. cialo for(;;); lub while(cond);
    if (peek().text=="{") return parseBlock();
    if (peek().text=="int"||peek().text=="bool"||peek().text=="void"||peek().text=="string"||peek().text=="char") {
        ValueType t=parseType();
        auto s=std::make_shared<Stmt>(); s->kind=Stmt::VarDecl; s->type=t;
        if (peek().type==Token::Ident) s->name=next().text;
        if (peek().text=="[") {
            // deklaracja tablicy: int a[N]; / int a[] = {...}; / int a[N] = {...};
            // rozmiar moze byc pominiety przy inicjalizacji klamrowej (wnioskowany z liczby elementow)
            next();
            s->isArray = true;
            if (peek().text!="]") s->arrSize = parseExpr();
            expect("]");
            if (match("=")) {
                expect("{");
                // petla zbiera elementy inicjalizatora klamrowego rozdzielone przecinkami
                if (peek().text!="}") {
                    while (true) {
                        s->elems.push_back(parseExpr());
                        if (!match(",")) break;
                    }
                }
                expect("}");
            }
            expect(";");
            return s;
        }
        if (match("=")) s->init=parseExpr();
        expect(";");
        return s;
    }
    auto e=parseExpr();
    expect(";");
    auto s=std::make_shared<Stmt>(); s->kind=Stmt::ExprStmt; s->expr=e;
    return s;
}

std::shared_ptr<Expr> Parser::parseExpr(){ return parseAssign(); }

std::shared_ptr<Expr> Parser::parseAssign(){
    auto e=parseOr();
    // operatory zlozone (+=, -=, *=, /=, %=) desugaryzowane do x = x op rhs
    if (peek().text=="+="||peek().text=="-="||peek().text=="*="||peek().text=="/="||peek().text=="%=") {
        std::string cop=next().text;
        auto rhs=parseAssign();
        auto sum=std::make_shared<Expr>(); sum->kind=Expr::Binary; sum->op=cop.substr(0,1); sum->left=e; sum->right=rhs;
        auto a=std::make_shared<Expr>(); a->kind=Expr::Binary; a->op="="; a->left=e; a->right=sum;
        return a;
    }
    if (peek().text=="=") {
        next();
        auto rhs=parseAssign();
        auto a=std::make_shared<Expr>(); a->kind=Expr::Binary; a->op="="; a->left=e; a->right=rhs;
        return a;
    }
    return e;
}
std::shared_ptr<Expr> Parser::parseOr(){
    auto e=parseAnd();
    // petla laczy kolejne skladniki operatorem || (lewostronnie)
    while (peek().text=="||") { next(); auto r=parseAnd(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op="||"; b->left=e; b->right=r; e=b; }
    return e;
}
std::shared_ptr<Expr> Parser::parseAnd(){
    auto e=parseBitOr();
    // petla laczy kolejne skladniki operatorem && (lewostronnie)
    while (peek().text=="&&") { next(); auto r=parseBitOr(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op="&&"; b->left=e; b->right=r; e=b; }
    return e;
}
std::shared_ptr<Expr> Parser::parseBitOr(){
    auto e=parseBitXor();
    // petla laczy kolejne skladniki operatorem | (lewostronnie)
    while (peek().text=="|") { next(); auto r=parseBitXor(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op="|"; b->left=e; b->right=r; e=b; }
    return e;
}
std::shared_ptr<Expr> Parser::parseBitXor(){
    auto e=parseBitAnd();
    // petla laczy kolejne skladniki operatorem ^ (lewostronnie)
    while (peek().text=="^") { next(); auto r=parseBitAnd(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op="^"; b->left=e; b->right=r; e=b; }
    return e;
}
std::shared_ptr<Expr> Parser::parseBitAnd(){
    auto e=parseEq();
    // petla laczy kolejne skladniki operatorem & (lewostronnie)
    while (peek().text=="&") { next(); auto r=parseEq(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op="&"; b->left=e; b->right=r; e=b; }
    return e;
}
std::shared_ptr<Expr> Parser::parseEq(){
    auto e=parseRel();
    // petla laczy kolejne skladniki operatorami == / != (lewostronnie)
    while (peek().text=="=="||peek().text=="!=") {
        std::string op=next().text; auto r=parseRel(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op=op; b->left=e; b->right=r; e=b;
    }
    return e;
}
std::shared_ptr<Expr> Parser::parseRel(){
    auto e=parseAdd();
    // petla laczy kolejne skladniki operatorami porownania (lewostronnie)
    while (peek().text=="<"||peek().text==">"||peek().text=="<="||peek().text==">=") {
        std::string op=next().text; auto r=parseAdd(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op=op; b->left=e; b->right=r; e=b;
    }
    return e;
}
std::shared_ptr<Expr> Parser::parseAdd(){
    auto e=parseMul();
    // petla laczy kolejne skladniki operatorami +, -, <<, >> (lewostronnie)
    while (peek().text=="+"||peek().text=="-"||peek().text=="<<"||peek().text==">>") {
        std::string op=next().text; auto r=parseMul(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op=op; b->left=e; b->right=r; e=b;
    }
    return e;
}
std::shared_ptr<Expr> Parser::parseMul(){
    auto e=parseUnary();
    // petla laczy kolejne skladniki operatorami *, /, % (lewostronnie)
    while (peek().text=="*"||peek().text=="/"||peek().text=="%") {
        std::string op=next().text; auto r=parseUnary(); auto b=std::make_shared<Expr>(); b->kind=Expr::Binary; b->op=op; b->left=e; b->right=r; e=b;
    }
    return e;
}
std::shared_ptr<Expr> Parser::parseUnary(){
    if (peek().type==Token::Op && (peek().text=="-"||peek().text=="!")) {
        std::string op=next().text; auto e=parseUnary(); auto u=std::make_shared<Expr>(); u->kind=Expr::Unary; u->op=op; u->operand=e; return u;
    }
    return parsePrimary();
}
std::shared_ptr<Expr> Parser::parsePrimary(){
    std::shared_ptr<Expr> e;
    if (peek().type==Token::Number) {
        e=std::make_shared<Expr>(); e->kind=Expr::IntLit; e->intVal=std::stoll(next().text);
    } else if (peek().type==Token::Str) {
        std::string s=next().text;
        e=std::make_shared<Expr>(); e->kind=Expr::StrLit; e->strVal=s;
    } else if (peek().type==Token::Char) {
        e=std::make_shared<Expr>(); e->kind=Expr::CharLit; e->intVal=std::stoll(next().text);
    } else if (peek().text=="true") {
        next(); e=std::make_shared<Expr>(); e->kind=Expr::BoolLit; e->boolVal=true;
    } else if (peek().text=="false") {
        next(); e=std::make_shared<Expr>(); e->kind=Expr::BoolLit; e->boolVal=false;
    } else if (peek().type==Token::Ident) {
        std::string name=next().text;
        // kwalifikacja przez :: (np. foo::bar) - skleja czlony nazwy
        while (peek().text=="::") {
            next();
            if (peek().type==Token::Ident) name += next().text;
            else break;
        }
        if (peek().text=="(") {
            next();
            e=std::make_shared<Expr>(); e->kind=Expr::Call; e->name=name;
            // miejsce na liste argumentow wypelnia wspolna petla ponizej
            std::vector<std::shared_ptr<Expr>> callArgs;
            if (peek().text!=")") {
                while (true) {
                    callArgs.push_back(parseExpr());
                    if (!match(",")) break;
                }
            }
            expect(")");
            e->args = callArgs;
        } else {
            e=std::make_shared<Expr>(); e->kind=Expr::Var; e->name=name;
        }
    } else if (peek().text=="(") {
        next(); e=parseExpr(); expect(")");
    } else {
        if (error_.empty()) error_="unexpected token "+peek().text+" at pos "+std::to_string(peek().pos);
        next();
        e=std::make_shared<Expr>();
    }
    // petla postfiksowa: indeksowanie [i] oraz wywolania metod obj.metoda(...)
    while (true) {
        if (peek().text=="[") {
            next();
            auto idx=parseExpr();
            expect("]");
            auto ix=std::make_shared<Expr>(); ix->kind=Expr::Index; ix->left=e; ix->right=idx;
            e=ix;
        } else if (peek().text=="." || peek().text=="->") {
            next();
            if (peek().type!=Token::Ident) { if (error_.empty()) error_="expected method name"; break; }
            std::string mname=next().text;
            if (peek().text!="(") { if (error_.empty()) error_="expected ( after method name"; break; }
            next();
            auto c=std::make_shared<Expr>(); c->kind=Expr::Call; c->name=mname; c->method=true;
            c->args.push_back(e); // odbiorca (this) jest pierwszym argumentem
            if (peek().text!=")") {
                while (true) {
                    c->args.push_back(parseExpr());
                    if (!match(",")) break;
                }
            }
            expect(")");
            e=c;
        } else {
            break;
        }
    }
    return e;
}

}
