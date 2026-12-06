/* Tape format, opcodes and limits shared by both machines and the PC tests. */
#ifndef TAPE_H
#define TAPE_H
#include <stdint.h>

/* bytecode: a small stack machine, 16-bit unsigned values, variables a..z */
#define OP_PUSH  0x01   /* PUSH n   (n = 0..255)        */
#define OP_LOAD  0x02   /* LOAD v   (v = 0..25)         */
#define OP_STORE 0x03   /* STORE v                      */
#define OP_ADD   0x10
#define OP_SUB   0x11
#define OP_MUL   0x12
#define OP_DIV   0x13
#define OP_PRINT 0x20
#define OP_HALT  0xFF

#define CODE_MAX 255    /* the length field on the tape is one byte */
#define VM_STACK 8
#define VM_VARS  26

/* Two tracks run along the tape. Every cell has exactly ONE hole:
 * in track 0 for a 0 bit, in track 1 for a 1 bit. A byte is 8 cells, MSB first.
 * A cell is its own clock, so the spacing between cells does not have to be exact.
 *
 * Frame: 00 x LEAD | A5 | 5A | LEN | ~LEN | code[LEN] | CRC-8 | A5 | 5A
 * CRC-8: polynomial 0x07, initial value 0xFF, over LEN and the code bytes.
 * The reader looks for the first 1 cell after at least TAPE_MIN_ZERO_CELLS 0 cells:
 * that cell is the first bit of the start code A5. The trailer is checked too,
 * so a lost or doubled cell near the end cannot leave a frame that still passes. */
#define TAPE_START1 0xA5
#define TAPE_START2 0x5A
#define TAPE_END1   0xA5
#define TAPE_END2   0x5A
#ifndef TAPE_LEAD_BYTES
#define TAPE_LEAD_BYTES 2
#endif
#define TAPE_MIN_ZERO_CELLS 8

uint8_t  crc8_update(uint8_t crc, uint8_t b);
uint8_t  tape_crc(const uint8_t *code, uint8_t n);
uint16_t tape_total_bytes(uint8_t n);
/* i-th byte of the frame (0 .. tape_total_bytes(n)-1); crc = tape_crc(code, n) */
uint8_t  tape_byte(const uint8_t *code, uint8_t n, uint8_t crc, uint16_t i);
uint16_t tape_total_cells(uint8_t n);
/* k-th cell of the frame: 0 = hole in track 0, 1 = hole in track 1 */
uint8_t  tape_cell(const uint8_t *code, uint8_t n, uint8_t crc, uint16_t k);

#endif
