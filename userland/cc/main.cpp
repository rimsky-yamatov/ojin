// A minimal C compiler for Ojin. int/char, functions with int params,
// locals, if/else, while, for, return, arithmetic/comparison/logical
// ops, pointers (&, *, indexing), string literals, recursion. Has a real
// text preprocessor (#define object/function-like macros, #undef,
// #ifdef/#ifndef/#else/#endif, #include). #include <stdio.h>,
// <string.h>, or <stdlib.h> all link in the same small runtime
// (compiled separately by a real compiler, spliced in as a machine-code
// blob -- see userland/cc_runtime/), providing: a genuine variadic
// printf, putchar/puts, fopen/fclose/fread/fwrite/fgets/fputs,
// malloc/free (a simple bump allocator -- free() is a documented no-op),
// atoi/abs, and strlen/strcmp/strncmp/strcpy/strncpy/strcat/strchr/
// strrchr/memcpy/memset/memmove/memcmp. Other #include targets are
// accepted and ignored. No structs, no floats (no FPU context switch in
// the scheduler), single translation unit, functions must be defined
// before use.
#include "ojin.h"
#include "cc_runtime_blob.h"
using namespace ojin;

namespace {

constexpr u32 ELF_HEADER_SIZE = 84; // sizeof(Elf32_Ehdr) + sizeof(Elf32_Phdr), defined below

// ------------------------------------------------------------ preprocessor --

constexpr int MAX_MACROS = 128;
struct Macro {
    char name[32];
    bool is_function_like;
    int param_count;
    char params[8][32];
    char body[256];
};
Macro g_macros[MAX_MACROS];
int g_macro_count = 0;
bool g_want_stdio = false;

bool pp_is_id_start(char c) { return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'; }
bool pp_is_id_char(char c) { return pp_is_id_start(c)||(c>='0'&&c<='9'); }
void pp_skip_ws(const char*& p) { while (*p==' '||*p=='\t') p++; }
void pp_read_ident(const char*& p, char* out, int cap) {
    int i = 0;
    while (pp_is_id_char(*p) && i < cap-1) out[i++] = *p++;
    out[i] = 0;
}
bool pp_contains(const char* haystack, const char* needle) {
    u32 nlen = (u32)strlen(needle);
    for (const char* h = haystack; *h; h++) if (strncmp(h, needle, nlen) == 0) return true;
    return false;
}
Macro* pp_find_macro(const char* name) {
    for (int i = 0; i < g_macro_count; i++) if (strcmp(g_macros[i].name, name) == 0) return &g_macros[i];
    return nullptr;
}
void pp_undef(const char* name) {
    for (int i = 0; i < g_macro_count; i++) if (strcmp(g_macros[i].name, name) == 0) {
        for (int j = i; j < g_macro_count - 1; j++) g_macros[j] = g_macros[j + 1];
        g_macro_count--; return;
    }
}
void pp_handle_define(const char* p) {
    pp_skip_ws(p);
    char name[32]; pp_read_ident(p, name, sizeof(name));
    if (!name[0]) return;
    Macro* m = pp_find_macro(name);
    if (!m) { if (g_macro_count >= MAX_MACROS) return; m = &g_macros[g_macro_count++]; }
    strcpy(m->name, name);
    if (*p == '(') {
        m->is_function_like = true;
        p++;
        m->param_count = 0;
        pp_skip_ws(p);
        while (*p && *p != ')' && m->param_count < 8) {
            char pname[32]; pp_read_ident(p, pname, sizeof(pname));
            strcpy(m->params[m->param_count++], pname);
            pp_skip_ws(p);
            if (*p == ',') { p++; pp_skip_ws(p); }
        }
        if (*p == ')') p++;
    } else {
        m->is_function_like = false;
        m->param_count = 0;
    }
    pp_skip_ws(p);
    strncpy(m->body, p, sizeof(m->body) - 1); m->body[sizeof(m->body) - 1] = 0;
    int len = (int)strlen(m->body);
    while (len > 0 && (m->body[len-1] == ' ' || m->body[len-1] == '\t' || m->body[len-1] == '\r')) m->body[--len] = 0;
}
// Expands macros in one line of (non-directive) source. Skips over string
// literals verbatim so macro names inside quotes are never substituted.
void pp_expand_line(const char* line, char* out, u32 out_cap) {
    const char* p = line;
    u32 opos = 0;
    while (*p && opos < out_cap - 1) {
        if (*p == '"') {
            out[opos++] = *p++;
            while (*p && *p != '"' && opos < out_cap - 1) {
                if (*p == '\\' && p[1]) { out[opos++] = *p++; if (opos < out_cap - 1) out[opos++] = *p++; }
                else out[opos++] = *p++;
            }
            if (*p == '"' && opos < out_cap - 1) out[opos++] = *p++;
            continue;
        }
        if (pp_is_id_start(*p)) {
            char ident[64]; pp_read_ident(p, ident, sizeof(ident));
            Macro* m = pp_find_macro(ident);
            if (!m) { for (const char* q = ident; *q && opos < out_cap - 1; q++) out[opos++] = *q; continue; }
            if (!m->is_function_like) {
                for (const char* q = m->body; *q && opos < out_cap - 1; q++) out[opos++] = *q;
                continue;
            }
            const char* save = p;
            pp_skip_ws(p);
            if (*p != '(') { for (const char* q = ident; *q && opos < out_cap - 1; q++) out[opos++] = *q; p = save; continue; }
            p++;
            static char args[8][128];
            int argc = 0, apos = 0, depth = 1;
            args[0][0] = 0;
            while (*p && depth > 0 && argc < 8) {
                if (*p == '(') { depth++; if (apos < 127) args[argc][apos++] = *p; p++; }
                else if (*p == ')') { depth--; if (depth > 0 && apos < 127) args[argc][apos++] = *p; p++; }
                else if (*p == ',' && depth == 1) { args[argc][apos] = 0; argc++; apos = 0; args[argc][0] = 0; p++; }
                else { if (apos < 127) args[argc][apos++] = *p; p++; }
            }
            args[argc][apos] = 0; argc++;
            const char* b = m->body;
            while (*b && opos < out_cap - 1) {
                if (pp_is_id_start(*b)) {
                    char bident[64]; pp_read_ident(b, bident, sizeof(bident));
                    int pi = -1;
                    for (int i = 0; i < m->param_count; i++) if (strcmp(m->params[i], bident) == 0) { pi = i; break; }
                    if (pi >= 0 && pi < argc) { for (const char* q = args[pi]; *q && opos < out_cap - 1; q++) out[opos++] = *q; }
                    else { for (const char* q = bident; *q && opos < out_cap - 1; q++) out[opos++] = *q; }
                } else out[opos++] = *b++;
            }
            continue;
        }
        out[opos++] = *p++;
    }
    out[opos] = 0;
}
void preprocess(const char* src, char* out, u32 out_cap) {
    bool cond_active[16];
    int cond_depth = 0;
    auto currently_active = [&]() { for (int i = 0; i < cond_depth; i++) if (!cond_active[i]) return false; return true; };

    static char linebuf[512], expanded[600];
    const char* p = src;
    u32 opos = 0;
    while (*p) {
        int lp = 0;
        for (;;) {
            while (*p && *p != '\n' && lp < (int)sizeof(linebuf) - 1) linebuf[lp++] = *p++;
            if (lp > 0 && linebuf[lp-1] == '\\' && *p == '\n') { lp--; p++; continue; }
            break;
        }
        linebuf[lp] = 0;
        if (*p == '\n') p++;

        const char* lp2 = linebuf;
        pp_skip_ws(lp2);
        if (*lp2 == '#') {
            lp2++;
            pp_skip_ws(lp2);
            char directive[16]; pp_read_ident(lp2, directive, sizeof(directive));
            if (strcmp(directive, "define") == 0) { if (currently_active()) pp_handle_define(lp2); }
            else if (strcmp(directive, "undef") == 0) { if (currently_active()) { pp_skip_ws(lp2); char nm[32]; pp_read_ident(lp2, nm, sizeof(nm)); pp_undef(nm); } }
            else if (strcmp(directive, "ifdef") == 0 && cond_depth < 16) { pp_skip_ws(lp2); char nm[32]; pp_read_ident(lp2, nm, sizeof(nm)); bool parent = currently_active(); cond_active[cond_depth++] = parent && (pp_find_macro(nm) != nullptr); }
            else if (strcmp(directive, "ifndef") == 0 && cond_depth < 16) { pp_skip_ws(lp2); char nm[32]; pp_read_ident(lp2, nm, sizeof(nm)); bool parent = currently_active(); cond_active[cond_depth++] = parent && (pp_find_macro(nm) == nullptr); }
            else if (strcmp(directive, "else") == 0 && cond_depth > 0) {
                bool parent_active = true;
                for (int i = 0; i < cond_depth - 1; i++) if (!cond_active[i]) parent_active = false;
                if (parent_active) cond_active[cond_depth - 1] = !cond_active[cond_depth - 1];
            }
            else if (strcmp(directive, "endif") == 0) { if (cond_depth > 0) cond_depth--; }
            else if (strcmp(directive, "include") == 0) {
                if (currently_active() && (pp_contains(lp2, "stdio.h") || pp_contains(lp2, "string.h") || pp_contains(lp2, "stdlib.h"))) g_want_stdio = true;
            }
            continue;
        }
        if (!currently_active()) continue;
        pp_expand_line(linebuf, expanded, sizeof(expanded));
        for (const char* q = expanded; *q && opos < out_cap - 1; q++) out[opos++] = *q;
        if (opos < out_cap - 1) out[opos++] = '\n';
    }
    out[opos] = 0;
}

// ---------------------------------------------------------------- lexer --

enum TokType {
    T_EOF, T_IDENT, T_NUM, T_STR,
    T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE, T_LBRACKET, T_RBRACKET,
    T_SEMI, T_COMMA,
    T_PLUS, T_MINUS, T_STAR, T_SLASH, T_PERCENT,
    T_ASSIGN, T_EQ, T_NE, T_LT, T_GT, T_LE, T_GE,
    T_AND, T_OR, T_NOT, T_AMP,
    T_KW_INT, T_KW_CHAR, T_KW_IF, T_KW_ELSE, T_KW_WHILE, T_KW_FOR, T_KW_RETURN, T_KW_VOID,
};
struct Token { TokType type; char text[64]; int ival; };
constexpr int MAX_TOKENS = 8000;
Token g_tokens[MAX_TOKENS];
int g_token_count = 0;
constexpr int MAX_STRINGS = 256;
char g_strings[MAX_STRINGS][200];
int g_string_count = 0;

bool is_ident_start(char c) { return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'; }
bool is_ident_char(char c) { return is_ident_start(c)||(c>='0'&&c<='9'); }

void lex(const char* src) {
    const char* p = src;
    while (*p) {
        if (*p==' '||*p=='\t'||*p=='\n'||*p=='\r') { p++; continue; }
        if (*p=='/'&&p[1]=='/') { while (*p&&*p!='\n') p++; continue; }
        if (*p=='/'&&p[1]=='*') { p+=2; while (*p&&!(*p=='*'&&p[1]=='/')) p++; if (*p) p+=2; continue; }
        if (*p=='#') { while (*p&&*p!='\n') p++; continue; }
        Token& t = g_tokens[g_token_count];
        memset(&t, 0, sizeof(t));
        if (is_ident_start(*p)) {
            int i=0; while (is_ident_char(*p)&&i<63) t.text[i++]=*p++;
            t.text[i]=0;
            if (strcmp(t.text,"int")==0) t.type=T_KW_INT;
            else if (strcmp(t.text,"char")==0) t.type=T_KW_CHAR;
            else if (strcmp(t.text,"void")==0) t.type=T_KW_VOID;
            else if (strcmp(t.text,"if")==0) t.type=T_KW_IF;
            else if (strcmp(t.text,"else")==0) t.type=T_KW_ELSE;
            else if (strcmp(t.text,"while")==0) t.type=T_KW_WHILE;
            else if (strcmp(t.text,"for")==0) t.type=T_KW_FOR;
            else if (strcmp(t.text,"return")==0) t.type=T_KW_RETURN;
            else t.type=T_IDENT;
            g_token_count++; continue;
        }
        if (*p>='0'&&*p<='9') {
            int v=0; while (*p>='0'&&*p<='9') v=v*10+(*p++-'0');
            t.type=T_NUM; t.ival=v; g_token_count++; continue;
        }
        if (*p=='"') {
            p++; int i=0; char* dst=g_strings[g_string_count];
            while (*p&&*p!='"'&&i<199) {
                if (*p=='\\'&&p[1]) {
                    char e = p[1];
                    char v = (e=='n') ? '\n' : (e=='t') ? '\t' : (e=='r') ? '\r' : (e=='0') ? '\0' : (e=='\\') ? '\\' : (e=='"') ? '"' : (e=='\'') ? '\'' : e;
                    dst[i++] = v; p += 2;
                } else dst[i++]=*p++;
            }
            dst[i]=0; if (*p=='"') p++;
            t.type=T_STR; t.ival=g_string_count; g_string_count++; g_token_count++; continue;
        }
        if (*p=='\'') {
            p++;
            int val;
            if (*p=='\\'&&p[1]) {
                char e = p[1];
                val = (e=='n') ? '\n' : (e=='t') ? '\t' : (e=='r') ? '\r' : (e=='0') ? '\0' : (e=='\\') ? '\\' : (e=='\'') ? '\'' : (e=='"') ? '"' : (unsigned char)e;
                p += 2;
            } else { val = (unsigned char)*p; p++; }
            if (*p=='\'') p++;
            t.type=T_NUM; t.ival=val; g_token_count++; continue;
        }
        switch (*p) {
            case '(': t.type=T_LPAREN; p++; break;
            case ')': t.type=T_RPAREN; p++; break;
            case '{': t.type=T_LBRACE; p++; break;
            case '}': t.type=T_RBRACE; p++; break;
            case '[': t.type=T_LBRACKET; p++; break;
            case ']': t.type=T_RBRACKET; p++; break;
            case ';': t.type=T_SEMI; p++; break;
            case ',': t.type=T_COMMA; p++; break;
            case '+': t.type=T_PLUS; p++; break;
            case '-': t.type=T_MINUS; p++; break;
            case '*': t.type=T_STAR; p++; break;
            case '%': t.type=T_PERCENT; p++; break;
            case '&': if (p[1]=='&') { t.type=T_AND; p+=2; } else { t.type=T_AMP; p++; } break;
            case '|': if (p[1]=='|') { t.type=T_OR; p+=2; } else { p++; continue; } break;
            case '!': if (p[1]=='=') { t.type=T_NE; p+=2; } else { t.type=T_NOT; p++; } break;
            case '=': if (p[1]=='=') { t.type=T_EQ; p+=2; } else { t.type=T_ASSIGN; p++; } break;
            case '<': if (p[1]=='=') { t.type=T_LE; p+=2; } else { t.type=T_LT; p++; } break;
            case '>': if (p[1]=='=') { t.type=T_GE; p+=2; } else { t.type=T_GT; p++; } break;
            case '/': t.type=T_SLASH; p++; break;
            default: p++; continue;
        }
        g_token_count++;
    }
    g_tokens[g_token_count].type = T_EOF; g_token_count++;
}

enum NodeType { N_NUM,N_STR,N_VAR,N_ASSIGN,N_BINOP,N_UNOP,N_CALL,N_IF,N_WHILE,N_FOR,N_RETURN,N_BLOCK,N_VARDECL,N_EXPRSTMT,N_FUNC,N_PROGRAM,N_INDEX,N_ADDR,N_DEREF,N_NOP };
constexpr int MAX_NODES = 8000;
struct Node { NodeType type; int ival; char name[32]; int a=-1,b=-1,c=-1,d=-1; int list[64]; int list_count=0; };
Node g_nodes[MAX_NODES];
int g_node_count = 0;
int new_node(NodeType t) {
    g_nodes[g_node_count].type=t; g_nodes[g_node_count].a=g_nodes[g_node_count].b=g_nodes[g_node_count].c=g_nodes[g_node_count].d=-1;
    g_nodes[g_node_count].list_count=0; g_nodes[g_node_count].ival=0; g_nodes[g_node_count].name[0]=0;
    return g_node_count++;
}
int g_pos = 0; bool g_had_error = false;
Token& cur() { return g_tokens[g_pos]; }
bool check(TokType t) { return cur().type == t; }
Token& advance() { Token& t = g_tokens[g_pos]; if (cur().type != T_EOF) g_pos++; return t; }
void expect(TokType t, const char* what) {
    if (!check(t)) { debug_print("[cc] parse error: expected "); debug_print(what); debug_print("\n"); g_had_error = true; return; }
    advance();
}
int parse_expr(); int parse_stmt();
int parse_primary() {
    if (check(T_NUM)) { int n=new_node(N_NUM); g_nodes[n].ival=advance().ival; return n; }
    if (check(T_STR)) { int n=new_node(N_STR); g_nodes[n].ival=advance().ival; return n; }
    if (check(T_IDENT)) {
        char name[64]; strcpy(name, advance().text);
        if (check(T_LPAREN)) {
            advance(); int n=new_node(N_CALL); strcpy(g_nodes[n].name, name);
            if (!check(T_RPAREN)) { g_nodes[n].list[g_nodes[n].list_count++]=parse_expr(); while (check(T_COMMA)) { advance(); g_nodes[n].list[g_nodes[n].list_count++]=parse_expr(); } }
            expect(T_RPAREN, ")"); return n;
        }
        int n=new_node(N_VAR); strcpy(g_nodes[n].name, name); return n;
    }
    if (check(T_LPAREN)) { advance(); int n=parse_expr(); expect(T_RPAREN, ")"); return n; }
    debug_print("[cc] parse error: expected expression\n"); g_had_error = true;
    return new_node(N_NOP);
}
int parse_postfix() {
    int n = parse_primary();
    while (check(T_LBRACKET)) { advance(); int idx=parse_expr(); expect(T_RBRACKET, "]"); int ix=new_node(N_INDEX); g_nodes[ix].a=n; g_nodes[ix].b=idx; n=ix; }
    return n;
}
int parse_unary() {
    if (check(T_MINUS)) { advance(); int n=new_node(N_UNOP); g_nodes[n].ival='-'; g_nodes[n].a=parse_unary(); return n; }
    if (check(T_NOT)) { advance(); int n=new_node(N_UNOP); g_nodes[n].ival='!'; g_nodes[n].a=parse_unary(); return n; }
    if (check(T_STAR)) { advance(); int n=new_node(N_DEREF); g_nodes[n].a=parse_unary(); return n; }
    if (check(T_AMP)) { advance(); int n=new_node(N_ADDR); g_nodes[n].a=parse_unary(); return n; }
    return parse_postfix();
}
int parse_term() {
    int n = parse_unary();
    while (check(T_STAR)||check(T_SLASH)||check(T_PERCENT)) { int op=check(T_STAR)?'*':check(T_SLASH)?'/':'%'; advance(); int b=new_node(N_BINOP); g_nodes[b].ival=op; g_nodes[b].a=n; g_nodes[b].b=parse_unary(); n=b; }
    return n;
}
int parse_additive() {
    int n = parse_term();
    while (check(T_PLUS)||check(T_MINUS)) { int op=check(T_PLUS)?'+':'-'; advance(); int b=new_node(N_BINOP); g_nodes[b].ival=op; g_nodes[b].a=n; g_nodes[b].b=parse_term(); n=b; }
    return n;
}
int parse_relational() {
    int n = parse_additive();
    while (check(T_LT)||check(T_GT)||check(T_LE)||check(T_GE)) { int op=check(T_LT)?'L':check(T_GT)?'G':check(T_LE)?'l':'g'; advance(); int b=new_node(N_BINOP); g_nodes[b].ival=op; g_nodes[b].a=n; g_nodes[b].b=parse_additive(); n=b; }
    return n;
}
int parse_equality() {
    int n = parse_relational();
    while (check(T_EQ)||check(T_NE)) { int op=check(T_EQ)?'E':'N'; advance(); int b=new_node(N_BINOP); g_nodes[b].ival=op; g_nodes[b].a=n; g_nodes[b].b=parse_relational(); n=b; }
    return n;
}
int parse_and() {
    int n = parse_equality();
    while (check(T_AND)) { advance(); int b=new_node(N_BINOP); g_nodes[b].ival='A'; g_nodes[b].a=n; g_nodes[b].b=parse_equality(); n=b; }
    return n;
}
int parse_or() {
    int n = parse_and();
    while (check(T_OR)) { advance(); int b=new_node(N_BINOP); g_nodes[b].ival='O'; g_nodes[b].a=n; g_nodes[b].b=parse_and(); n=b; }
    return n;
}
int parse_expr() {
    int n = parse_or();
    if (check(T_ASSIGN)) { advance(); int a=new_node(N_ASSIGN); g_nodes[a].a=n; g_nodes[a].b=parse_expr(); return a; }
    return n;
}
bool check_type() { return check(T_KW_INT) || check(T_KW_CHAR); }
void skip_stars() { while (check(T_STAR)) advance(); } // `int*`, `char**`, etc. -- the language doesn't distinguish pointer types from plain words, so we just accept and discard the stars syntactically
int parse_block() {
    expect(T_LBRACE, "{"); int blk = new_node(N_BLOCK);
    while (!check(T_RBRACE) && !check(T_EOF)) g_nodes[blk].list[g_nodes[blk].list_count++] = parse_stmt();
    expect(T_RBRACE, "}"); return blk;
}
int parse_stmt() {
    if (check(T_LBRACE)) return parse_block();
    if (check(T_KW_IF)) {
        advance(); expect(T_LPAREN,"("); int n=new_node(N_IF); g_nodes[n].a=parse_expr(); expect(T_RPAREN,")");
        g_nodes[n].b=parse_stmt();
        if (check(T_KW_ELSE)) { advance(); g_nodes[n].c=parse_stmt(); }
        return n;
    }
    if (check(T_KW_WHILE)) { advance(); expect(T_LPAREN,"("); int n=new_node(N_WHILE); g_nodes[n].a=parse_expr(); expect(T_RPAREN,")"); g_nodes[n].b=parse_stmt(); return n; }
    if (check(T_KW_FOR)) {
        advance(); expect(T_LPAREN,"("); int n=new_node(N_FOR);
        if (!check(T_SEMI)) g_nodes[n].a=parse_expr(); expect(T_SEMI,";");
        if (!check(T_SEMI)) g_nodes[n].b=parse_expr(); expect(T_SEMI,";");
        if (!check(T_RPAREN)) g_nodes[n].c=parse_expr(); expect(T_RPAREN,")");
        g_nodes[n].d=parse_stmt(); return n;
    }
    if (check(T_KW_RETURN)) { advance(); int n=new_node(N_RETURN); if (!check(T_SEMI)) g_nodes[n].a=parse_expr(); expect(T_SEMI,";"); return n; }
    if (check_type()) {
        advance(); skip_stars(); int n=new_node(N_VARDECL); strcpy(g_nodes[n].name, advance().text);
        if (check(T_LBRACKET)) { advance(); g_nodes[n].ival=advance().ival; expect(T_RBRACKET,"]"); g_nodes[n].c=1; }
        else if (check(T_ASSIGN)) { advance(); g_nodes[n].a=parse_expr(); }
        expect(T_SEMI,";"); return n;
    }
    int n=new_node(N_EXPRSTMT); g_nodes[n].a=parse_expr(); expect(T_SEMI,";"); return n;
}
int parse_program() {
    int prog = new_node(N_PROGRAM);
    while (!check(T_EOF)) {
        if (!check_type() && !check(T_KW_VOID)) { debug_print("[cc] parse error: expected type\n"); g_had_error=true; break; }
        advance(); skip_stars();
        if (!check(T_IDENT)) { debug_print("[cc] parse error: expected function name\n"); g_had_error=true; break; }
        int fn = new_node(N_FUNC); strcpy(g_nodes[fn].name, advance().text);
        expect(T_LPAREN, "(");
        if (!check(T_RPAREN)) {
            for (;;) {
                if (check(T_KW_VOID) && g_nodes[fn].list_count==0) { advance(); break; }
                if (!check_type()) { debug_print("[cc] parse error: expected param type\n"); g_had_error=true; break; }
                advance(); skip_stars();
                int p=new_node(N_VAR); strcpy(g_nodes[p].name, advance().text);
                g_nodes[fn].list[g_nodes[fn].list_count++]=p;
                if (check(T_COMMA)) { advance(); continue; }
                break;
            }
        }
        expect(T_RPAREN, ")");
        g_nodes[fn].a = parse_block();
        g_nodes[prog].list[g_nodes[prog].list_count++] = fn;
    }
    return prog;
}

constexpr u32 CODE_CAP = 131072;
u8 g_code[CODE_CAP]; u32 g_code_len = 0;
void emit8(u8 b) { if (g_code_len < CODE_CAP) g_code[g_code_len++] = b; }
void emit32(u32 v) { emit8((u8)v); emit8((u8)(v>>8)); emit8((u8)(v>>16)); emit8((u8)(v>>24)); }
void patch32(u32 at, u32 v) { g_code[at]=(u8)v; g_code[at+1]=(u8)(v>>8); g_code[at+2]=(u8)(v>>16); g_code[at+3]=(u8)(v>>24); }

void op_push_eax() { emit8(0x50); }
void op_pop_eax() { emit8(0x58); }
void op_pop_ecx() { emit8(0x59); }
void op_mov_eax_imm(u32 v) { emit8(0xB8); emit32(v); }
void op_mov_ebp_esp() { emit8(0x89); emit8(0xE5); }
void op_push_ebp() { emit8(0x55); }
void op_pop_ebp() { emit8(0x5D); }
void op_sub_esp_imm(u32 v) { emit8(0x81); emit8(0xEC); emit32(v); }
void op_add_esp_imm(u32 v) { emit8(0x81); emit8(0xC4); emit32(v); }
void op_ret() { emit8(0xC3); }
void op_mov_eax_mem_ebp(i32 disp) { emit8(0x8B); emit8(0x85); emit32((u32)disp); }
void op_mov_mem_ebp_eax(i32 disp) { emit8(0x89); emit8(0x85); emit32((u32)disp); }
void op_lea_eax_mem_ebp(i32 disp) { emit8(0x8D); emit8(0x85); emit32((u32)disp); }
void op_add_eax_ecx() { emit8(0x01); emit8(0xC8); }
void op_sub_eax_ecx() { emit8(0x29); emit8(0xC8); }
void op_imul_eax_ecx() { emit8(0x0F); emit8(0xAF); emit8(0xC1); }
void op_cdq() { emit8(0x99); }
void op_idiv_ecx() { emit8(0xF7); emit8(0xF9); }
void op_neg_eax() { emit8(0xF7); emit8(0xD8); }
void op_cmp_eax_ecx() { emit8(0x39); emit8(0xC8); }
void op_setcc_al(u8 cc) { emit8(0x0F); emit8(cc); emit8(0xC0); }
void op_movzx_eax_al() { emit8(0x0F); emit8(0xB6); emit8(0xC0); }
void op_test_eax_eax() { emit8(0x85); emit8(0xC0); }
u32 op_jz_placeholder() { emit8(0x0F); emit8(0x84); u32 at=g_code_len; emit32(0); return at; }
u32 op_jmp_placeholder() { emit8(0xE9); u32 at=g_code_len; emit32(0); return at; }
u32 op_call_placeholder() { emit8(0xE8); u32 at=g_code_len; emit32(0); return at; }
void op_mov_eax_ind_eax() { emit8(0x8B); emit8(0x00); }
void op_mov_ind_eax_ecx() { emit8(0x89); emit8(0x08); }
void op_int80() { emit8(0xCD); emit8(0x80); }
void op_mov_ebx_eax() { emit8(0x89); emit8(0xC3); }
void op_mov_ecx_eax() { emit8(0x89); emit8(0xC1); }
void op_mov_eax_ecx() { emit8(0x89); emit8(0xC8); }
void op_shl_eax_imm(u8 n) { emit8(0xC1); emit8(0xE0); emit8(n); }

struct LocalVar { char name[32]; i32 offset; bool is_array; };
LocalVar g_locals[128]; int g_local_count; i32 g_next_local_off;
struct FuncSym { char name[32]; u32 code_addr; };
FuncSym g_funcs[128]; int g_func_count = 0;
constexpr u32 LOAD_BASE = 0x40000000;
u32 g_data_base = 0;

int find_local(const char* name) { for (int i=g_local_count-1;i>=0;i--) if (strcmp(g_locals[i].name,name)==0) return i; return -1; }
u32 find_func(const char* name) { for (int i=0;i<g_func_count;i++) if (strcmp(g_funcs[i].name,name)==0) return g_funcs[i].code_addr; return 0; }
bool find_runtime_offset(const char* name, u32& offset) {
    if (!g_want_stdio) return false;
    for (int i = 0; i < CC_RUNTIME_SYM_COUNT; i++) if (strcmp(CC_RUNTIME_SYMS[i].name, name) == 0) { offset = CC_RUNTIME_SYMS[i].offset; return true; }
    return false;
}

void gen_expr(int idx);
void gen_lvalue_addr(int idx) {
    Node& n = g_nodes[idx];
    if (n.type == N_VAR) {
        int li = find_local(n.name);
        if (li < 0) { debug_print("[cc] codegen error: unknown variable\n"); g_had_error=true; return; }
        op_lea_eax_mem_ebp(g_locals[li].offset);
    } else if (n.type == N_DEREF) {
        gen_expr(n.a);
    } else if (n.type == N_INDEX) {
        gen_expr(n.b); op_shl_eax_imm(2); op_push_eax();
        // The base's VALUE is what indexing is relative to -- for a true
        // fixed array that value IS its own address (gen_expr already
        // returns that via LEA for is_array locals); for a pointer
        // variable it's whatever address it currently holds (gen_expr
        // returns that via MOV). Either way gen_expr is the right call
        // here, not gen_lvalue_addr (which would wrongly hand back the
        // pointer VARIABLE's own slot address instead of what it points to).
        gen_expr(n.a); op_pop_ecx(); op_add_eax_ecx();
    } else { debug_print("[cc] codegen error: not an lvalue\n"); g_had_error=true; }
}
void gen_call(int idx) {
    Node& n = g_nodes[idx];
    if (strcmp(n.name,"print")==0 && n.list_count==1) { gen_expr(n.list[0]); op_mov_ebx_eax(); op_mov_eax_imm(SYS_DEBUG_PRINT); op_int80(); return; }
    if (strcmp(n.name,"exit")==0) { if (n.list_count==1) gen_expr(n.list[0]); op_mov_eax_imm(SYS_EXIT); op_int80(); return; }
    u32 rt_off;
    if (find_runtime_offset(n.name, rt_off)) {
        for (int i=n.list_count-1;i>=0;i--) { gen_expr(n.list[i]); op_push_eax(); }
        u32 target = LOAD_BASE + rt_off; // NOT +ELF_HEADER_SIZE -- call_at is g_code_len-relative too; see derivation in comment above the entry-point fix
        u32 call_at = op_call_placeholder();
        i32 rel = (i32)(target - (LOAD_BASE + call_at + 4));
        patch32(call_at, (u32)rel);
        if (n.list_count > 0) op_add_esp_imm((u32)(n.list_count * 4));
        return;
    }
    for (int i=n.list_count-1;i>=0;i--) { gen_expr(n.list[i]); op_push_eax(); }
    u32 target = find_func(n.name);
    if (target == 0) { debug_print("[cc] codegen error: unknown function\n"); g_had_error=true; }
    u32 call_at = op_call_placeholder();
    if (target != 0) { i32 rel = (i32)(target - (LOAD_BASE + call_at + 4)); patch32(call_at, (u32)rel); }
    if (n.list_count > 0) op_add_esp_imm((u32)(n.list_count * 4));
}
void gen_expr(int idx) {
    Node& n = g_nodes[idx];
    if (n.type==N_NUM) { op_mov_eax_imm((u32)n.ival); return; }
    if (n.type==N_STR) { op_mov_eax_imm(g_data_base + (u32)n.ival*200); return; }
    if (n.type==N_VAR) {
        int li = find_local(n.name);
        if (li < 0) { debug_print("[cc] codegen error: unknown variable\n"); g_had_error=true; return; }
        if (g_locals[li].is_array) op_lea_eax_mem_ebp(g_locals[li].offset); else op_mov_eax_mem_ebp(g_locals[li].offset);
        return;
    }
    if (n.type==N_ASSIGN) {
        gen_expr(n.b); op_push_eax();
        gen_lvalue_addr(n.a);
        op_pop_ecx();
        op_mov_ind_eax_ecx();
        op_mov_eax_ecx();
        return;
    }
    if (n.type==N_UNOP) {
        gen_expr(n.a);
        if (n.ival=='-') op_neg_eax();
        else if (n.ival=='!') { op_test_eax_eax(); op_setcc_al(0x94); op_movzx_eax_al(); }
        return;
    }
    if (n.type==N_DEREF) { gen_expr(n.a); op_mov_eax_ind_eax(); return; }
    if (n.type==N_ADDR) { gen_lvalue_addr(n.a); return; }
    if (n.type==N_INDEX) { gen_lvalue_addr(idx); op_mov_eax_ind_eax(); return; }
    if (n.type==N_CALL) { gen_call(idx); return; }
    if (n.type==N_BINOP) {
        if (n.ival=='A') {
            gen_expr(n.a); op_test_eax_eax(); u32 j1=op_jz_placeholder();
            gen_expr(n.b); op_test_eax_eax(); u32 j2=op_jz_placeholder();
            op_mov_eax_imm(1); u32 j3=op_jmp_placeholder();
            patch32(j1,g_code_len-j1-4); patch32(j2,g_code_len-j2-4);
            op_mov_eax_imm(0); patch32(j3,g_code_len-j3-4);
            return;
        }
        if (n.ival=='O') {
            gen_expr(n.a); op_test_eax_eax(); u32 j1=op_jz_placeholder();
            op_mov_eax_imm(1); u32 j2=op_jmp_placeholder();
            patch32(j1,g_code_len-j1-4);
            gen_expr(n.b); op_test_eax_eax(); u32 j3=op_jz_placeholder();
            op_mov_eax_imm(1); u32 j4=op_jmp_placeholder();
            patch32(j3,g_code_len-j3-4);
            op_mov_eax_imm(0);
            patch32(j2,g_code_len-j2-4); patch32(j4,g_code_len-j4-4);
            return;
        }
        gen_expr(n.a); op_push_eax();
        gen_expr(n.b); op_mov_ecx_eax(); op_pop_eax();
        switch (n.ival) {
            case '+': op_add_eax_ecx(); break;
            case '-': op_sub_eax_ecx(); break;
            case '*': op_imul_eax_ecx(); break;
            case '/': op_cdq(); op_idiv_ecx(); break;
            case '%': op_cdq(); op_idiv_ecx(); emit8(0x89); emit8(0xD0); break;
            case 'L': op_cmp_eax_ecx(); op_setcc_al(0x9C); op_movzx_eax_al(); break;
            case 'G': op_cmp_eax_ecx(); op_setcc_al(0x9F); op_movzx_eax_al(); break;
            case 'l': op_cmp_eax_ecx(); op_setcc_al(0x9E); op_movzx_eax_al(); break;
            case 'g': op_cmp_eax_ecx(); op_setcc_al(0x9D); op_movzx_eax_al(); break;
            case 'E': op_cmp_eax_ecx(); op_setcc_al(0x94); op_movzx_eax_al(); break;
            case 'N': op_cmp_eax_ecx(); op_setcc_al(0x95); op_movzx_eax_al(); break;
        }
        return;
    }
    debug_print("[cc] codegen error: bad expr node\n"); g_had_error=true;
}
void gen_stmt(int idx);
void gen_block(int idx) { Node& n=g_nodes[idx]; for (int i=0;i<n.list_count;i++) gen_stmt(n.list[i]); }
void gen_stmt(int idx) {
    Node& n = g_nodes[idx];
    if (n.type==N_BLOCK) { gen_block(idx); return; }
    if (n.type==N_EXPRSTMT) { gen_expr(n.a); return; }
    if (n.type==N_RETURN) { if (n.a>=0) gen_expr(n.a); op_mov_ebp_esp(); op_pop_ebp(); op_ret(); return; }
    if (n.type==N_VARDECL) {
        if (n.c == 1) {
            g_next_local_off -= n.ival * 4;
            g_locals[g_local_count].offset = g_next_local_off;
            strcpy(g_locals[g_local_count].name, n.name);
            g_locals[g_local_count].is_array = true;
        } else {
            g_next_local_off -= 4;
            g_locals[g_local_count].offset = g_next_local_off;
            strcpy(g_locals[g_local_count].name, n.name);
            g_locals[g_local_count].is_array = false;
            if (n.a >= 0) { gen_expr(n.a); op_mov_mem_ebp_eax(g_locals[g_local_count].offset); }
        }
        g_local_count++;
        return;
    }
    if (n.type==N_IF) {
        gen_expr(n.a); op_test_eax_eax(); u32 j1=op_jz_placeholder();
        gen_stmt(n.b);
        if (n.c>=0) { u32 j2=op_jmp_placeholder(); patch32(j1,g_code_len-j1-4); gen_stmt(n.c); patch32(j2,g_code_len-j2-4); }
        else patch32(j1,g_code_len-j1-4);
        return;
    }
    if (n.type==N_WHILE) {
        u32 loop_start=g_code_len;
        gen_expr(n.a); op_test_eax_eax(); u32 j1=op_jz_placeholder();
        gen_stmt(n.b);
        u32 jb=op_jmp_placeholder(); patch32(jb, loop_start-jb-4);
        patch32(j1, g_code_len-j1-4);
        return;
    }
    if (n.type==N_FOR) {
        if (n.a>=0) gen_expr(n.a);
        u32 loop_start=g_code_len; u32 j1=0; bool has_cond=(n.b>=0);
        if (has_cond) { gen_expr(n.b); op_test_eax_eax(); j1=op_jz_placeholder(); }
        gen_stmt(n.d);
        if (n.c>=0) gen_expr(n.c);
        u32 jb=op_jmp_placeholder(); patch32(jb, loop_start-jb-4);
        if (has_cond) patch32(j1, g_code_len-j1-4);
        return;
    }
    debug_print("[cc] codegen error: bad stmt node\n"); g_had_error=true;
}
void gen_function(int idx) {
    Node& n = g_nodes[idx];
    for (int i=0;i<g_func_count;i++) if (strcmp(g_funcs[i].name,n.name)==0) { debug_print("[cc] error: duplicate function\n"); g_had_error=true; return; }
    strcpy(g_funcs[g_func_count].name, n.name);
    g_funcs[g_func_count].code_addr = LOAD_BASE + g_code_len;
    g_func_count++;
    op_push_ebp(); op_mov_ebp_esp();
    u32 frame_fix = g_code_len;
    op_sub_esp_imm(0);
    g_local_count = 0; g_next_local_off = 8;
    for (int i=0;i<n.list_count;i++) {
        strcpy(g_locals[g_local_count].name, g_nodes[n.list[i]].name);
        g_locals[g_local_count].offset = g_next_local_off;
        g_locals[g_local_count].is_array = false;
        g_next_local_off += 4; g_local_count++;
    }
    g_next_local_off = 0;
    gen_stmt(n.a);
    op_mov_eax_imm(0);
    op_mov_ebp_esp(); op_pop_ebp(); op_ret();
    i32 frame_size = -g_next_local_off;
    if (frame_size < 0) frame_size = 0;
    frame_size = (frame_size + 15) & ~15;
    patch32(frame_fix + 2, (u32)frame_size);
}

struct __attribute__((packed)) Elf32_Ehdr {
    u8 e_ident[16]; u16 e_type, e_machine; u32 e_version, e_entry, e_phoff, e_shoff, e_flags;
    u16 e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
};
struct __attribute__((packed)) Elf32_Phdr { u32 p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align; };

bool write_elf(const char* out_path, u32 entry_addr, u32 total_size) {
    static u8 file[CODE_CAP + MAX_STRINGS*200 + 4096];
    u32 pos = 0;
    Elf32_Ehdr eh{};
    eh.e_ident[0]=0x7F; eh.e_ident[1]='E'; eh.e_ident[2]='L'; eh.e_ident[3]='F';
    eh.e_ident[4]=1; eh.e_ident[5]=1; eh.e_ident[6]=1;
    eh.e_type=2; eh.e_machine=3; eh.e_version=1; eh.e_entry=entry_addr;
    eh.e_phoff=sizeof(Elf32_Ehdr); eh.e_ehsize=sizeof(Elf32_Ehdr); eh.e_phentsize=sizeof(Elf32_Phdr); eh.e_phnum=1;
    Elf32_Phdr ph{};
    ph.p_type=1; ph.p_offset=0; ph.p_vaddr=LOAD_BASE; ph.p_paddr=LOAD_BASE;
    ph.p_filesz = sizeof(Elf32_Ehdr)+sizeof(Elf32_Phdr)+total_size;
    ph.p_memsz = ph.p_filesz; ph.p_flags = 7;
    memcpy(file+pos,&eh,sizeof(eh)); pos+=sizeof(eh);
    memcpy(file+pos,&ph,sizeof(ph)); pos+=sizeof(ph);
    memcpy(file+pos,g_code,g_code_len); pos+=g_code_len;
    for (int i=0;i<g_string_count;i++) { memcpy(file+pos,g_strings[i],200); pos+=200; }
    int fd = fs_open(out_path, true);
    if (fd < 0) return false;
    fs_write(fd, file, pos); fs_close(fd);
    return true;
}

} // namespace

int main() {
    const char* arg = launch_arg();
    if (!arg || !arg[0]) { debug_print("[cc] usage: cc <in.c> <out.elf>\n"); return 1; }
    char src_path[128], out_path[128];
    const char* sp = strchr(arg, ' ');
    if (!sp) { debug_print("[cc] usage: cc <in.c> <out.elf>\n"); return 1; }
    u32 n = (u32)(sp - arg);
    memcpy(src_path, arg, n); src_path[n]=0;
    strncpy(out_path, sp+1, sizeof(out_path)-1);

    int fd = fs_open(src_path, false);
    if (fd < 0) { debug_print("[cc] cannot open source file\n"); return 1; }
    static char src[32768];
    u32 total=0, got;
    while ((got = fs_read(fd, src+total, sizeof(src)-1-total)) > 0) total += got;
    fs_close(fd);
    src[total] = 0;

    static char preprocessed[32768];
    preprocess(src, preprocessed, sizeof(preprocessed));

    lex(preprocessed);
    g_pos = 0;
    int prog = parse_program();
    if (g_had_error) { debug_print("[cc] compilation failed (parse errors)\n"); return 1; }
    if (g_want_stdio) { memcpy(g_code, CC_RUNTIME_BLOB, CC_RUNTIME_SIZE); g_code_len = CC_RUNTIME_SIZE; }
    for (int i=0;i<g_nodes[prog].list_count;i++) gen_function(g_nodes[prog].list[i]);
    if (g_had_error) { debug_print("[cc] compilation failed (codegen errors)\n"); return 1; }

    g_data_base = LOAD_BASE + sizeof(Elf32_Ehdr) + sizeof(Elf32_Phdr) + g_code_len;
    g_code_len = 0; g_func_count = 0; g_had_error = false;
    if (g_want_stdio) { memcpy(g_code, CC_RUNTIME_BLOB, CC_RUNTIME_SIZE); g_code_len = CC_RUNTIME_SIZE; }
    for (int i=0;i<g_nodes[prog].list_count;i++) gen_function(g_nodes[prog].list[i]);

    u32 entry = find_func("main");
    if (entry == 0) { debug_print("[cc] error: no main() function\n"); return 1; }
    entry += sizeof(Elf32_Ehdr) + sizeof(Elf32_Phdr); // code_addr is header-relative; e_entry must be absolute
    u32 total_size = g_code_len + (u32)g_string_count * 200;
    if (!write_elf(out_path, entry, total_size)) { debug_print("[cc] failed to write output\n"); return 1; }
    debug_print("[cc] compiled successfully -> ");
    debug_print(out_path);
    debug_print("\n");
    return 0;
}
