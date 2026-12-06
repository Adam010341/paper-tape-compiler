#include "vm.h"

static uint16_t g_stack[VM_STACK];
static uint16_t g_vars[VM_VARS];

vm_err_t vm_run(const uint8_t *code, uint8_t len, vm_result_t *res)
{
    uint8_t  pc = 0, sp = 0, op, i;
    uint16_t a, b;

    res->n_out = 0;
    for (i = 0; i < VM_VARS; i++) g_vars[i] = 0;

    while (pc < len) {
        op = code[pc++];
        if (op == OP_HALT) break;
        if (op == OP_PUSH || op == OP_LOAD) {
            if (sp >= VM_STACK) return VM_E_STACK;
            if (pc >= len) return VM_E_OPCODE;          /* operand missing */
            a = code[pc++];
            g_stack[sp++] = (op == OP_PUSH) ? a : g_vars[a % VM_VARS];
        } else if (op == OP_STORE) {
            if (!sp) return VM_E_STACK;
            if (pc >= len) return VM_E_OPCODE;
            g_vars[code[pc++] % VM_VARS] = g_stack[--sp];
        } else if (op == OP_PRINT) {
            if (!sp) return VM_E_STACK;
            a = g_stack[--sp];
            if (res->n_out < VM_OUT_MAX) res->out[res->n_out] = a;
            if (res->n_out < 255) res->n_out++;
        } else if (op >= OP_ADD && op <= OP_DIV) {
            if (sp < 2) return VM_E_STACK;
            b = g_stack[--sp];
            a = g_stack[--sp];
            if (op == OP_ADD) a = (uint16_t)(a + b);
            else if (op == OP_SUB) a = (uint16_t)(a - b);
            else if (op == OP_MUL) a = (uint16_t)(a * b);
            else { if (!b) return VM_E_DIV0; a = (uint16_t)(a / b); }
            g_stack[sp++] = a;
        } else {
            return VM_E_OPCODE;
        }
    }
    return VM_OK;
}

const char *vm_err_text(vm_err_t e)
{
    switch (e) {
    case VM_OK:       return "OK";
    case VM_E_STACK:  return "ERR STACK";
    case VM_E_OPCODE: return "ERR OPCODE";
    default:          return "DIV BY 0";
    }
}
