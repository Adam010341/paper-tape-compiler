/* One-line compiler: "x=3*(4+5);print x" -> stack bytecode.
 * Statements are separated by ';'. Two kinds:  <var> = <expression>   and   print <var>
 * Variables are single letters a..z, numbers are 0..255, operators + - * / and parentheses.
 * No heap, no recursion: it runs unchanged on the PIC18 and on a PC. */
#ifndef COMPILER_H
#define COMPILER_H
#include <stdint.h>
#include "tape.h"

typedef enum {
    TC_OK = 0,
    TC_E_EMPTY,        /* nothing to compile                         */
    TC_E_STATEMENT,    /* not "<var> = ..." and not "print <var>"    */
    TC_E_NEED_OP,      /* a value where an operator was expected     */
    TC_E_NEED_VALUE,   /* an operator or ')' where a value was expected */
    TC_E_RANGE,        /* number above 255                           */
    TC_E_PAREN,        /* parentheses do not match                   */
    TC_E_CHAR,         /* character that is not part of the language */
    TC_E_INCOMPLETE,   /* expression ends too early                  */
    TC_E_TOO_LONG,     /* more than CODE_MAX bytes of bytecode       */
    TC_E_DEPTH         /* needs more than VM_STACK stack slots       */
} tc_err_t;

/* code must hold CODE_MAX bytes. On error *len is 0 and *err_pos is the
 * column (0-based, capped at 255) where the problem was noticed. */
tc_err_t tc_compile(const char *src, uint8_t *code, uint8_t *len, uint8_t *err_pos);
/* short text for a 16-column LCD */
const char *tc_err_text(tc_err_t e);

#endif
