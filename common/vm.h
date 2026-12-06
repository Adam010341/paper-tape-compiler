/* The tape computer's stack machine. */
#ifndef VM_H
#define VM_H
#include <stdint.h>
#include "tape.h"

typedef enum { VM_OK = 0, VM_E_STACK, VM_E_OPCODE, VM_E_DIV0 } vm_err_t;

#define VM_OUT_MAX 8
typedef struct {
    uint8_t  n_out;                 /* how many PRINTs ran (may exceed VM_OUT_MAX) */
    uint16_t out[VM_OUT_MAX];       /* the first VM_OUT_MAX printed values */
} vm_result_t;

/* Runs code[0..len). Variables start at 0 on every run. Values printed before an error are kept. */
vm_err_t vm_run(const uint8_t *code, uint8_t len, vm_result_t *res);
const char *vm_err_text(vm_err_t e);

#endif
