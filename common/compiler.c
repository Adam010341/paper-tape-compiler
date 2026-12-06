#include "compiler.h"

#define OPS_MAX 32            /* pending operators and open parentheses */

static uint8_t  *g_code;
static uint16_t  g_len;       /* keeps counting past CODE_MAX so the overflow is reported at the end */
static uint16_t  g_pos;       /* column being looked at, for error reports */

static void emit(uint8_t b)
{
    if (g_len < CODE_MAX) g_code[g_len] = b;
    if (g_len <= CODE_MAX) g_len++;
}

static uint8_t is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static uint8_t is_digit(char c) { return c >= '0' && c <= '9'; }
static char    lower(char c)    { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static uint8_t is_var(char c)   { return c >= 'a' && c <= 'z'; }
static uint8_t prec(char op)    { return (op == '*' || op == '/') ? 2 : 1; }

static uint8_t opcode_of(char op)
{
    switch (op) {
    case '+': return OP_ADD;
    case '-': return OP_SUB;
    case '*': return OP_MUL;
    default:  return OP_DIV;
    }
}

/* shunting-yard over src[a..e) */
static tc_err_t expression(const char *src, uint16_t a, uint16_t e)
{
    char     ops[OPS_MAX];
    uint8_t  nops = 0, want = 1;      /* want = 1: a value must come next */
    uint16_t j = a, v;
    char     c;

    while (j < e) {
        c = lower(src[j]);
        g_pos = j;
        if (is_space(c)) { j++; continue; }
        if (is_digit(c)) {
            v = 0;
            while (j < e && is_digit(src[j])) {
                if (v < 1000) v = (uint16_t)(v * 10 + (uint16_t)(src[j] - '0'));
                j++;
            }
            if (!want) return TC_E_NEED_OP;
            if (v > 255) return TC_E_RANGE;
            emit(OP_PUSH); emit((uint8_t)v);
            want = 0;
            continue;
        }
        j++;
        if (is_var(c)) {
            if (!want) return TC_E_NEED_OP;
            emit(OP_LOAD); emit((uint8_t)(c - 'a'));
            want = 0;
        } else if (c == '+' || c == '-' || c == '*' || c == '/') {
            if (want) return TC_E_NEED_VALUE;
            while (nops && ops[nops - 1] != '(' && prec(ops[nops - 1]) >= prec(c))
                emit(opcode_of(ops[--nops]));
            if (nops >= OPS_MAX) return TC_E_DEPTH;
            ops[nops++] = c;
            want = 1;
        } else if (c == '(') {
            if (!want) return TC_E_NEED_OP;
            if (nops >= OPS_MAX) return TC_E_DEPTH;
            ops[nops++] = c;
        } else if (c == ')') {
            if (want) return TC_E_NEED_VALUE;
            while (nops && ops[nops - 1] != '(')
                emit(opcode_of(ops[--nops]));
            if (!nops) return TC_E_PAREN;
            nops--;
        } else {
            return TC_E_CHAR;
        }
    }
    g_pos = e;
    if (want) return TC_E_INCOMPLETE;
    while (nops) {
        c = ops[--nops];
        if (c == '(') return TC_E_PAREN;
        emit(opcode_of(c));
    }
    return TC_OK;
}

/* one trimmed statement src[s..e), s < e */
static tc_err_t statement(const char *src, uint16_t s, uint16_t e)
{
    static const char kw[] = "print";
    uint16_t j;
    uint8_t  k;
    char     c;
    tc_err_t r;

    g_pos = s;
    /* print <var> */
    if (e - s >= 7) {
        for (k = 0; k < 5; k++)
            if (lower(src[s + k]) != kw[k]) break;
        if (k == 5 && is_space(src[s + 5])) {
            j = s + 5;
            while (j < e && is_space(src[j])) j++;
            c = lower(src[j]);
            if (j == e - 1 && is_var(c)) {
                emit(OP_LOAD); emit((uint8_t)(c - 'a')); emit(OP_PRINT);
                return TC_OK;
            }
        }
    }
    /* <var> = <expression> */
    c = lower(src[s]);
    if (!is_var(c)) return TC_E_STATEMENT;
    j = s + 1;
    while (j < e && is_space(src[j])) j++;
    if (j >= e || src[j] != '=') return TC_E_STATEMENT;
    r = expression(src, j + 1, e);
    if (r != TC_OK) return r;
    emit(OP_STORE); emit((uint8_t)(c - 'a'));
    return TC_OK;
}

tc_err_t tc_compile(const char *src, uint8_t *code, uint8_t *len, uint8_t *err_pos)
{
    uint16_t i = 0, s, e;
    uint8_t  any = 0, depth = 0, deepest = 0, op;
    tc_err_t r = TC_OK;

    g_code = code; g_len = 0; g_pos = 0;
    *len = 0; *err_pos = 0;

    for (;;) {
        s = i;
        while (src[i] && src[i] != ';') i++;
        e = i;
        while (s < e && is_space(src[s])) s++;
        while (e > s && is_space(src[e - 1])) e--;
        if (s < e) {
            any = 1;
            r = statement(src, s, e);
            if (r != TC_OK) break;
        }
        if (!src[i]) break;
        i++;
    }
    if (r == TC_OK && !any) r = TC_E_EMPTY;
    if (r == TC_OK) {
        emit(OP_HALT);
        if (g_len > CODE_MAX) r = TC_E_TOO_LONG;
    }
    if (r == TC_OK) {
        /* deepest the value stack ever gets */
        for (i = 0; i < g_len; i++) {
            op = code[i];
            if (op == OP_PUSH || op == OP_LOAD) { depth++; i++; }
            else if (op == OP_STORE) { depth--; i++; }
            else if (op != OP_HALT) depth--;      /* PRINT and the four operators */
            if (depth > deepest) deepest = depth;
        }
        if (deepest > VM_STACK) r = TC_E_DEPTH;
    }
    if (r != TC_OK) {
        *err_pos = (g_pos > 255) ? 255 : (uint8_t)g_pos;
        return r;
    }
    *len = (uint8_t)g_len;
    return TC_OK;
}

const char *tc_err_text(tc_err_t e)
{
    switch (e) {
    case TC_OK:           return "OK";
    case TC_E_EMPTY:      return "EMPTY INPUT";
    case TC_E_STATEMENT:  return "BAD STATEMENT";
    case TC_E_NEED_OP:    return "MISSING OPERATOR";
    case TC_E_NEED_VALUE: return "MISSING VALUE";
    case TC_E_RANGE:      return "NUMBER OVER 255";
    case TC_E_PAREN:      return "BAD PARENTHESES";
    case TC_E_CHAR:       return "BAD CHARACTER";
    case TC_E_INCOMPLETE: return "INCOMPLETE EXPR";
    case TC_E_TOO_LONG:   return "PROGRAM TOO LONG";
    default:              return "TOO COMPLEX";
    }
}
