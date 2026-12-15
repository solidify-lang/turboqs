#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

static void die(const char *s);

typedef enum { TK_ID, TK_NUM, TK_STR, TK_SYM, TK_EOF } TokKind;
typedef struct { TokKind k; long long n; char s[200]; } Tok;

static char src[1 << 20];
static int slen, tp;
static Tok toks[20000];
static int nt;

static void lex(void) {
  int i = 0; nt = 0;
  while (i < slen) {
    char c = src[i];
    if (isspace((unsigned char)c)) { i++; continue; }
    if (c == '#') { while (i < slen && src[i] != '\n') i++; continue; }
    if (c == '/' && i + 1 < slen && src[i + 1] == '*') {
      i += 2;
      while (i + 1 < slen && !(src[i] == '*' && src[i + 1] == '/')) i++;
      if (i + 1 < slen) i += 2;
      continue;
    }
    Tok t; memset(&t, 0, sizeof(t));
    if (isalpha((unsigned char)c) || c == '_' || c == '$') {
      int j = i;
      while (j < slen && (isalnum((unsigned char)src[j]) || src[j] == '_' || src[j] == '$')) j++;
      int len = j - i; if (len > 199) len = 199;
      t.k = TK_ID; memcpy(t.s, src + i, len); i = j;
    } else if (isdigit((unsigned char)c)) {
      long long v = 0;
      while (i < slen && (isdigit((unsigned char)src[i]) || src[i] == '_')) {
        if (src[i] != '_') v = v * 10 + (src[i] - '0');
        i++;
      }
      t.k = TK_NUM; t.n = v;
    } else if (c == '"') {
      int j = i + 1, len = 0;
      while (j < slen && src[j] != '"') {
        if (src[j] == '\\' && j + 1 < slen) {
          char e = src[j + 1];
          t.s[len++] = e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e;
          j += 2;
        } else {
          if (len < 199) t.s[len++] = src[j];
          j++;
        }
      }
      if (j < slen) j++;
      t.k = TK_STR; i = j;
    } else {
      t.k = TK_SYM; t.s[0] = c; i++;
      if (c == '-' && i < slen && src[i] == '>') { t.s[1] = '>'; i++; }
      if (c == '.' && i < slen && src[i] == '.') { t.s[1] = '.'; i++; }
      if ((c == '=' || c == '!' || c == '<' || c == '>') && i < slen && src[i] == '=') { t.s[1] = '='; i++; }
      if ((c == '&' || c == '|') && i < slen && src[i] == c) { t.s[1] = c; i++; }
    }
    if (nt >= 20000) die("too many tokens");
    toks[nt++] = t;
  }
  Tok e; memset(&e, 0, sizeof(e)); e.k = TK_EOF; toks[nt++] = e;
  tp = 0;
}

static Tok *cur(void) { return &toks[tp]; }
static int at(const char *s) { return strcmp(cur()->s, s) == 0; }
static int eat(const char *s) { if (at(s)) { tp++; return 1; } return 0; }
static void expect(const char *s) {
  if (!eat(s)) { fprintf(stderr, "vm: expected '%s' near '%s'\n", s, cur()->s); exit(1); }
}
static void die(const char *s) { fprintf(stderr, "vm: %s\n", s); exit(1); }

typedef enum { N_PROG, N_FUNC, N_BLOCK, N_LET, N_RET, N_IF, N_WHILE, N_FOR,
  N_EXPRSTMT, N_CALL, N_BIN, N_UN, N_NUM, N_STR, N_VAR, N_RANGE } NodeKind;

typedef struct Node Node;
struct Node {
  NodeKind k;
  char s[200];
  long long n;
  Node *a, *b, *c;
  Node *kids[512];
  int nkids;
};

static Node *newnode(NodeKind k) {
  Node *p = calloc(1, sizeof(Node)); p->k = k; return p;
}
static void addkid(Node *p, Node *k) { if (p->nkids >= 512) die("too many child nodes"); p->kids[p->nkids++] = k; }

static Node *expr(void);

static Node *primary(void) {
  Tok *t = cur();
  if (t->k == TK_NUM) { tp++; Node *p = newnode(N_NUM); p->n = t->n; return p; }
  if (t->k == TK_STR) { tp++; Node *p = newnode(N_STR); strcpy(p->s, t->s); return p; }
  if (eat("(")) { Node *p = expr(); expect(")"); return p; }
  if (eat("-")) { Node *p = newnode(N_UN); strcpy(p->s, "-"); p->a = primary(); return p; }
  if (t->k == TK_ID) {
    tp++;
    if (at("(")) {
      tp++;
      Node *p = newnode(N_CALL); strcpy(p->s, t->s);
      while (!at(")") && cur()->k != TK_EOF) {
        addkid(p, expr());
        if (!eat(",")) break;
      }
      expect(")");
      return p;
    }
    Node *p = newnode(N_VAR); strcpy(p->s, t->s); return p;
  }
  die("bad expression");
  return NULL;
}

static Node *binexpr(int min) {
  Node *l = primary();
  while (1) {
    char op[4]; int prec = 0;
    const char *s = cur()->s;
    if (!strcmp(s, "||")) prec = 1;
    else if (!strcmp(s, "&&")) prec = 2;
    else if (!strcmp(s, "==") || !strcmp(s, "!=")) prec = 3;
    else if (!strcmp(s, "<") || !strcmp(s, "<=") || !strcmp(s, ">") || !strcmp(s, ">=")) prec = 4;
    else if (!strcmp(s, "+") || !strcmp(s, "-")) prec = 5;
    else if (!strcmp(s, "*") || !strcmp(s, "/") || !strcmp(s, "%")) prec = 6;
    if (prec == 0 || prec < min) break;
    strcpy(op, s); tp++;
    Node *p = newnode(N_BIN); strcpy(p->s, op); p->a = l; p->b = binexpr(prec + 1); l = p;
  }
  return l;
}
static Node *expr(void) { return binexpr(1); }

static Node *block(void) {
  expect("{");
  Node *p = newnode(N_BLOCK);
  while (!at("}") && cur()->k != TK_EOF) {
    Node *s = NULL;
    if (eat("let")) {
      eat("mut");
      s = newnode(N_LET); strcpy(s->s, cur()->s); tp++;
      if (eat(":")) { while (!at("=") && cur()->k != TK_EOF) tp++; }
      expect("="); s->a = expr(); expect(";");
    } else if (eat("return")) {
      s = newnode(N_RET);
      if (!at(";")) s->a = expr();
      expect(";");
    } else if (eat("if")) {
      s = newnode(N_IF); s->a = expr(); s->b = block();
      if (eat("else")) s->c = block();
    } else if (eat("while")) {
      s = newnode(N_WHILE); s->a = expr(); s->b = block();
    } else if (eat("for")) {
      s = newnode(N_FOR); strcpy(s->s, cur()->s); tp++;
      expect("in");
      Node *lo = expr(); expect(".."); Node *hi = expr();
      Node *r = newnode(N_RANGE); r->a = lo; r->b = hi; s->a = r; s->b = block();
    } else {
      s = newnode(N_EXPRSTMT); s->a = expr(); expect(";");
    }
    addkid(p, s);
  }
  expect("}");
  return p;
}

static Node *program(void) {
  Node *p = newnode(N_PROG);
  while (cur()->k != TK_EOF) {
    int save = tp;
    eat("export"); eat("extern");
    if (!eat("func")) { tp = save; tp++; continue; }
    Node *f = newnode(N_FUNC);
    strcpy(f->s, cur()->s); tp++;
    expect("(");
    while (!at(")") && cur()->k != TK_EOF) {
      Node *par = newnode(N_VAR); strcpy(par->s, cur()->s); tp++;
      if (eat(":")) { while (!at(")") && !at(",") && cur()->k != TK_EOF) tp++; }
      addkid(f, par);
      if (!eat(",")) break;
    }
    expect(")");
    if (eat("->")) { while (!at("{") && cur()->k != TK_EOF) tp++; }
    f->a = block();
    addkid(p, f);
  }
  return p;
}

typedef enum { V_INT, V_STR } VKind;
typedef struct { VKind k; long long i; char *s; } Value;
static Value mkint(long long v) { Value x; x.k = V_INT; x.i = v; x.s = NULL; return x; }
static Value mkstr(const char *s) { Value x; x.k = V_STR; x.i = 0; x.s = strdup(s); return x; }

enum {
  OP_PUSH, OP_LOAD, OP_STORE, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
  OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE, OP_NEG, OP_JMP, OP_JZ,
  OP_CALL, OP_RET, OP_PRINT, OP_PRINTLN, OP_PRINTINT, OP_HALT,
  OP_ITSTART, OP_ITNEXT, OP_PAUSE
};

typedef struct { int op; int a; int b; } Ins;
typedef struct { Ins code[8192]; int n; char *params[64]; int nparams; } Func;

static Func funcs[256];
static int nfunc;
static char *names[4096];
static int nnames;
static Value consts[4096];
char *funcnames[256];
static int nconst;

static int nameidx(const char *s) {
  if (nnames >= 4096) die("too many names");
  for (int i = 0; i < nnames; i++) if (!strcmp(names[i], s)) return i;
  names[nnames] = strdup(s); return nnames++;
}
static int constidx(Value v) {
  if (nconst >= 4096) die("too many constants");
  for (int i = 0; i < nconst; i++) {
    if (v.k == V_INT && consts[i].k == V_INT && consts[i].i == v.i) return i;
    if (v.k == V_STR && consts[i].k == V_STR && !strcmp(consts[i].s, v.s)) return i;
  }
  consts[nconst] = v; return nconst++;
}
static void emit(Func *f, int op, int a) {
  if (f->n >= 8192) die("function too large"); f->code[f->n].op = op; f->code[f->n].a = a; f->code[f->n].b = 0; f->n++; }
static void emit2(Func *f, int op, int a, int b) {
  if (f->n >= 8192) die("function too large"); f->code[f->n].op = op; f->code[f->n].a = a; f->code[f->n].b = b; f->n++; }
static int emitj(Func *f, int op) { emit(f, op, 0); return f->n - 1; }
static void patch(Func *f, int at, int to) { f->code[at].a = to; }

static void gencode(Func *f, Node *n);

static void genexpr(Func *f, Node *n) {
  if (!n) { emit(f, OP_PUSH, constidx(mkint(0))); return; }
  switch (n->k) {
    case N_NUM: emit(f, OP_PUSH, constidx(mkint(n->n))); return;
    case N_STR: emit(f, OP_PUSH, constidx(mkstr(n->s))); return;
    case N_VAR: emit(f, OP_LOAD, nameidx(n->s)); return;
    case N_UN: genexpr(f, n->a); emit(f, OP_NEG, 0); return;
    case N_BIN:
      if (!strcmp(n->s, "&&")) {
        genexpr(f, n->a); int j = emitj(f, OP_JZ);
        genexpr(f, n->b); int e = emitj(f, OP_JMP);
        patch(f, j, f->n); emit(f, OP_PUSH, constidx(mkint(0))); patch(f, e, f->n);
        return;
      }
      if (!strcmp(n->s, "||")) {
        genexpr(f, n->a); int j = emitj(f, OP_JZ);
        emit(f, OP_PUSH, constidx(mkint(1))); int e = emitj(f, OP_JMP);
        patch(f, j, f->n); genexpr(f, n->b); patch(f, e, f->n);
        return;
      }
      genexpr(f, n->a); genexpr(f, n->b);
      if (!strcmp(n->s, "+")) emit(f, OP_ADD, 0);
      else if (!strcmp(n->s, "-")) emit(f, OP_SUB, 0);
      else if (!strcmp(n->s, "*")) emit(f, OP_MUL, 0);
      else if (!strcmp(n->s, "/")) emit(f, OP_DIV, 0);
      else if (!strcmp(n->s, "%")) emit(f, OP_MOD, 0);
      else if (!strcmp(n->s, "==")) emit(f, OP_EQ, 0);
      else if (!strcmp(n->s, "!=")) emit(f, OP_NE, 0);
      else if (!strcmp(n->s, "<")) emit(f, OP_LT, 0);
      else if (!strcmp(n->s, "<=")) emit(f, OP_LE, 0);
      else if (!strcmp(n->s, ">")) emit(f, OP_GT, 0);
      else if (!strcmp(n->s, ">=")) emit(f, OP_GE, 0);
      return;
    case N_RANGE:
      genexpr(f, n->a); genexpr(f, n->b); return;
    case N_CALL: {
      int idx = -1;
      for (int i = 0; i < nfunc; i++) if (!strcmp(funcnames[i], n->s)) idx = i;
      if (!strcmp(n->s, "$print") || !strcmp(n->s, "print")) {
        genexpr(f, n->kids[0]); emit(f, OP_PRINT, 0); return;
      }
      if (!strcmp(n->s, "$println") || !strcmp(n->s, "println")) {
        genexpr(f, n->kids[0]); emit(f, OP_PRINTLN, 0); return;
      }
      if (!strcmp(n->s, "print_int")) {
        genexpr(f, n->kids[0]); emit(f, OP_PRINTINT, 0); return;
      }
      if (!strcmp(n->s, "$write")) {
        genexpr(f, n->kids[1]); emit(f, OP_PRINT, 0); return;
      }
      if (idx < 0) die("unknown function in call");
      for (int i = 0; i < n->nkids; i++) genexpr(f, n->kids[i]);
      emit2(f, OP_CALL, idx, n->nkids); return;
    }
    default: die("bad expression node");
  }
}

static void gencode(Func *f, Node *n) {
  switch (n->k) {
    case N_BLOCK:
      for (int i = 0; i < n->nkids; i++) gencode(f, n->kids[i]);
      return;
    case N_LET: genexpr(f, n->a); emit(f, OP_STORE, nameidx(n->s)); return;
    case N_EXPRSTMT: genexpr(f, n->a); return;
    case N_RET: genexpr(f, n->a); emit(f, OP_RET, 0); return;
    case N_IF: {
      genexpr(f, n->a); int j = emitj(f, OP_JZ);
      gencode(f, n->b);
      if (n->c) { int e = emitj(f, OP_JMP); patch(f, j, f->n); gencode(f, n->c); patch(f, e, f->n); }
      else patch(f, j, f->n);
      return;
    }
    case N_WHILE: {
      int start = f->n;
      genexpr(f, n->a); int j = emitj(f, OP_JZ);
      gencode(f, n->b); emit(f, OP_JMP, start); patch(f, j, f->n);
      return;
    }
    case N_FOR: {
      int it = nameidx("__it");
      genexpr(f, n->a); emit(f, OP_ITSTART, 0); emit(f, OP_STORE, it);
      int start = f->n;
      emit(f, OP_LOAD, it); emit(f, OP_ITNEXT, 0); int j = emitj(f, OP_JZ);
      emit(f, OP_STORE, nameidx(n->s));
      gencode(f, n->b); emit(f, OP_JMP, start); patch(f, j, f->n);
      return;
    }
    default: die("bad statement node");
  }
}

typedef struct { int name; Value v; } Local;
typedef struct { Func *f; int ip; int base; int retbase; } Frame;
static Frame frames[128];
static int nf;
static Value stack[65536];
static int sp;
static int itlo[256], ithi[256], itidx[256], nit;

static void push(Value v) { if (sp >= 65536) die("stack overflow"); stack[sp++] = v; }
static Value pop(void) { if (sp <= 0) die("stack underflow"); return stack[--sp]; }
static long long asint(Value v) { return v.k == V_INT ? v.i : 0; }

static void builtin_print(Value v, int nl) {
  if (v.k == V_STR) fputs(v.s, stdout);
  else printf("%lld", v.i);
  if (nl) putchar('\n');
}

static void runfunc(int idx, int argc, Value *args) {
  if (idx < 0 || idx >= nfunc) die("bad function index");
  Func *f = &funcs[idx];
  if (nf >= 128) die("call depth exceeded");
  Frame *fr = &frames[nf++];
  fr->f = f; fr->ip = 0; fr->base = sp; sp += 512;
  for (int i = 0; i < argc; i++) push(args[i]);
  int locals[512]; int nlocals = 0;
  if (f->nparams > 512) die("too many parameters");
  for (int i = 0; i < f->nparams && i < 64; i++) { locals[nlocals] = nameidx(f->params[i]); stack[fr->base + nlocals] = i < argc ? args[i] : mkint(0); nlocals++; }
  while (1) {
    Ins in = f->code[fr->ip++];
    switch (in.op) {
      case OP_PUSH: push(consts[in.a]); break;
      case OP_LOAD: {
        int found = 0;
        for (int i = nlocals - 1; i >= 0; i--) if (locals[i] == in.a) { push(stack[fr->base + i]); found = 1; break; }
        if (!found) push(mkint(0));
        break;
      }
      case OP_STORE: {
        int found = 0;
        for (int i = 0; i < nlocals; i++) if (locals[i] == in.a) { stack[fr->base + i] = pop(); found = 1; break; }
        if (!found) { if (nlocals >= 512) die("too many locals"); locals[nlocals++] = in.a; stack[fr->base + nlocals - 1] = pop(); }
        break;
      }
      case OP_ADD: { long long b = asint(pop()), a = asint(pop()); push(mkint(a + b)); break; }
      case OP_SUB: { long long b = asint(pop()), a = asint(pop()); push(mkint(a - b)); break; }
      case OP_MUL: { long long b = asint(pop()), a = asint(pop()); push(mkint(a * b)); break; }
      case OP_DIV: { long long b = asint(pop()), a = asint(pop()); if (!b) die("division by zero"); push(mkint(a / b)); break; }
      case OP_MOD: { long long b = asint(pop()), a = asint(pop()); if (!b) die("division by zero"); push(mkint(a % b)); break; }
      case OP_EQ: { Value y = pop(), x = pop(); push(mkint(x.k == V_STR && y.k == V_STR ? !strcmp(x.s, y.s) : asint(x) == asint(y))); break; }
      case OP_NE: { Value y = pop(), x = pop(); push(mkint(x.k == V_STR && y.k == V_STR ? strcmp(x.s, y.s) : asint(x) != asint(y))); break; }
      case OP_LT: { long long b = asint(pop()), a = asint(pop()); push(mkint(a < b)); break; }
      case OP_LE: { long long b = asint(pop()), a = asint(pop()); push(mkint(a <= b)); break; }
      case OP_GT: { long long b = asint(pop()), a = asint(pop()); push(mkint(a > b)); break; }
      case OP_GE: { long long b = asint(pop()), a = asint(pop()); push(mkint(a >= b)); break; }
      case OP_NEG: push(mkint(-asint(pop()))); break;
      case OP_JMP: fr->ip = in.a; break;
      case OP_JZ: if (!asint(pop())) fr->ip = in.a; break;
      case OP_CALL: {
        Value argv[64]; int n = in.b;
        for (int i = 0; i < n; i++) argv[i] = mkint(0);
        for (int i = n - 1; i >= 0; i--) argv[i] = pop();
        runfunc(in.a, n, argv);
        break;
      }
      case OP_PRINT: builtin_print(pop(), 0); break;
      case OP_PRINTLN: builtin_print(pop(), 1); break;
      case OP_PRINTINT: builtin_print(pop(), 0); break;
      case OP_ITSTART: {
        if (nit >= 256) die("too many iterators");
        long long hi = asint(pop()), lo = asint(pop());
        itlo[nit] = (int)lo; ithi[nit] = (int)hi; itidx[nit] = (int)lo; push(mkint(nit)); nit++;
        break;
      }
      case OP_ITNEXT: {
        int id = (int)asint(pop());
        if (itidx[id] >= ithi[id]) { push(mkint(0)); break; }
        push(mkint(itidx[id]++)); push(mkint(1));
        break;
      }
      case OP_RET: {
        Value r = pop(); sp = fr->base; nf--; push(r); return;
      }
      case OP_HALT: return;
      default: die("bad opcode");
    }
  }
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "turboQS VM: usage: turboqs_vm <file.sld>\n"); return 1; }
  FILE *fp = fopen(argv[1], "rb");
  if (!fp) { perror(argv[1]); return 1; }
  slen = fread(src, 1, sizeof(src) - 1, fp); fclose(fp); src[slen] = 0;
  lex();
  Node *prog = program();
  for (int i = 0; i < prog->nkids; i++) {
    Node *f = prog->kids[i];
    int idx = nfunc++;
    funcnames[idx] = strdup(f->s);
    for (int j = 0; j < f->nkids; j++) funcs[idx].params[funcs[idx].nparams++] = strdup(f->kids[j]->s);
    gencode(&funcs[idx], f->a);
    emit(&funcs[idx], OP_PUSH, constidx(mkint(0)));
    emit(&funcs[idx], OP_RET, 0);
  }
  int mainidx = -1;
  for (int i = 0; i < nfunc; i++) if (!strcmp(funcnames[i], "main")) mainidx = i;
  if (mainidx < 0) die("no main function");
  Value args[1];
  runfunc(mainidx, 0, args);
  printf("\nexit 0\n");
  return 0;
}
