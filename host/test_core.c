/* Unit and end-to-end tests for the shared core. Build and run with `make test`. */
#include <stdio.h>
#include <string.h>
#include "compiler.h"
#include "vm.h"
#include "reader.h"
#include "cells.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static uint8_t code[CODE_MAX], len, pos;
static vm_result_t res;

/* compile + run, return the first printed value (or 0xFFFFFFFF on any error) */
static unsigned long eval(const char *src)
{
    if (tc_compile(src, code, &len, &pos) != TC_OK) return 0xFFFFFFFFul;
    if (vm_run(code, len, &res) != VM_OK || res.n_out < 1) return 0xFFFFFFFFul;
    return res.out[0];
}
static tc_err_t cerr(const char *src) { return tc_compile(src, code, &len, &pos); }

static void test_compiler(void)
{
    static const uint8_t want[] = { 0x01,3, 0x01,4, 0x01,5, 0x10, 0x12, 0x03,23, 0x02,23, 0x20, 0xFF };
    char big[1024];
    int i;

    CHECK(tc_compile("x=3*(4+5);print x", code, &len, &pos) == TC_OK);
    CHECK(len == sizeof want && !memcmp(code, want, sizeof want));
    CHECK(eval("x=3*(4+5);print x") == 27);
    CHECK(eval("y=6*7;print y") == 42);
    CHECK(eval("z=(2+8)*10;print z") == 100);
    CHECK(eval("  X = 3 * ( 4 + 5 ) ;  PRINT   X  ;") == 27);      /* spaces, upper case, trailing ';' */
    CHECK(eval("a=2+3*4;print a") == 14);
    CHECK(eval("a=10-3-2;print a") == 5);                           /* left to right */
    CHECK(eval("a=100/7/2;print a") == 7);
    CHECK(eval("a=7/2;print a") == 3);                              /* integer division */
    CHECK(eval("a=255*255;b=a*255;print b") == ((65025ul * 255ul) & 0xFFFF));
    CHECK(eval("a=0-1;print a") == 65535);                          /* unsigned 16-bit wrap */
    CHECK(eval("print q") == 0);                                    /* variables start at 0 */
    CHECK(eval("p=5;print p") == 5);                                /* a variable called p */
    CHECK(eval("a=1+(2+(3+(4+(5+(6+(7+8))))));print a") == 36);    /* exactly 8 stack slots */

    CHECK(cerr("") == TC_E_EMPTY);
    CHECK(cerr(" ; ;") == TC_E_EMPTY);
    CHECK(cerr("hello") == TC_E_STATEMENT);
    CHECK(cerr("print") == TC_E_STATEMENT);
    CHECK(cerr("print xy") == TC_E_STATEMENT);
    CHECK(cerr("printx") == TC_E_STATEMENT);
    CHECK(cerr("3=x") == TC_E_STATEMENT);
    CHECK(cerr("x=3 4") == TC_E_NEED_OP && pos == 4);
    CHECK(cerr("x=a b") == TC_E_NEED_OP);
    CHECK(cerr("x=3(4)") == TC_E_NEED_OP);
    CHECK(cerr("x=*3") == TC_E_NEED_VALUE && pos == 2);
    CHECK(cerr("x=3+*4") == TC_E_NEED_VALUE);
    CHECK(cerr("x=()") == TC_E_NEED_VALUE);
    CHECK(cerr("x=256") == TC_E_RANGE);
    CHECK(cerr("x=99999999999999999999") == TC_E_RANGE);
    CHECK(cerr("x=255") == TC_OK);
    CHECK(cerr("x=(3+4") == TC_E_PAREN);
    CHECK(cerr("x=3+4)") == TC_E_PAREN);
    CHECK(cerr("x=3$4") == TC_E_CHAR && pos == 3);
    CHECK(cerr("x=3=4") == TC_E_CHAR);
    CHECK(cerr("x=") == TC_E_INCOMPLETE);
    CHECK(cerr("x=3+") == TC_E_INCOMPLETE);
    CHECK(cerr("x=1;y=") == TC_E_INCOMPLETE && pos == 6);
    CHECK(cerr("a=1+(2+(3+(4+(5+(6+(7+(8+9)))))))") == TC_E_DEPTH);   /* 9 slots */

    /* "a=1;" is 4 bytes, "print a;" is 3, HALT is 1 */
    big[0] = 0; for (i = 0; i < 63; i++) strcat(big, "a=1;");
    CHECK(cerr(big) == TC_OK && len == 253);
    strcat(big, "print a;");                                        /* 252 + 3 + 1 = 256: one byte too many */
    CHECK(cerr(big) == TC_E_TOO_LONG && len == 0);
    big[0] = 0; for (i = 0; i < 62; i++) strcat(big, "a=1;");
    strcat(big, "print a;print a;");                                /* 248 + 6 + 1 = 255: the largest program */
    CHECK(cerr(big) == TC_OK && len == 255);
    strcat(big, "print a");
    CHECK(cerr(big) == TC_E_TOO_LONG);
}

static void test_vm(void)
{
    static const uint8_t under[] = { OP_ADD, OP_HALT };
    static const uint8_t badop[] = { OP_PUSH, 1, 0x77, OP_HALT };
    static const uint8_t cut[]   = { OP_PUSH };
    static const uint8_t over[]  = { 1,1, 1,1, 1,1, 1,1, 1,1, 1,1, 1,1, 1,1, 1,1, OP_HALT };
    static const uint8_t nohalt[] = { OP_PUSH, 9, OP_PRINT };

    CHECK(tc_compile("a=5;print a;b=a/0;print b", code, &len, &pos) == TC_OK);
    CHECK(vm_run(code, len, &res) == VM_E_DIV0 && res.n_out == 1 && res.out[0] == 5);   /* output before the error is kept */
    CHECK(vm_run(under, sizeof under, &res) == VM_E_STACK);
    CHECK(vm_run(badop, sizeof badop, &res) == VM_E_OPCODE);
    CHECK(vm_run(cut, sizeof cut, &res) == VM_E_OPCODE);
    CHECK(vm_run(over, sizeof over, &res) == VM_E_STACK);
    CHECK(vm_run(nohalt, sizeof nohalt, &res) == VM_OK && res.n_out == 1 && res.out[0] == 9);
    CHECK(tc_compile("a=1;print a;print a;print a;print a;print a;print a;print a;print a;print a;print a", code, &len, &pos) == TC_OK);
    CHECK(vm_run(code, len, &res) == VM_OK && res.n_out == 10);                         /* counts past the 8 it stores */
}

static void test_tape(void)
{
    static const uint8_t a5[8] = { 1, 0, 1, 0, 0, 1, 0, 1 };
    uint8_t crc;
    uint16_t i, n;

    CHECK(crc8_update(0xFF, 0x00) == 0xF3);       /* independent value, see fuzz.py */

    CHECK(tc_compile("x=3*(4+5);print x", code, &len, &pos) == TC_OK);
    crc = tape_crc(code, len);
    n = tape_total_bytes(len);
    CHECK(n == TAPE_LEAD_BYTES + 4 + 14 + 1 + 2);
    for (i = 0; i < TAPE_LEAD_BYTES; i++) CHECK(tape_byte(code, len, crc, i) == 0);
    CHECK(tape_byte(code, len, crc, TAPE_LEAD_BYTES) == 0xA5);
    CHECK(tape_byte(code, len, crc, TAPE_LEAD_BYTES + 1) == 0x5A);
    CHECK(tape_byte(code, len, crc, TAPE_LEAD_BYTES + 2) == 14);
    CHECK(tape_byte(code, len, crc, TAPE_LEAD_BYTES + 3) == (uint8_t)~14);
    CHECK(tape_byte(code, len, crc, TAPE_LEAD_BYTES + 4) == code[0]);
    CHECK(tape_byte(code, len, crc, TAPE_LEAD_BYTES + 4 + 13) == OP_HALT);
    CHECK(tape_byte(code, len, crc, TAPE_LEAD_BYTES + 4 + 14) == crc);
    CHECK(crc == 0xE1);
    CHECK(tape_byte(code, len, crc, n - 2) == 0xA5);        /* checked end code */
    CHECK(tape_byte(code, len, crc, n - 1) == 0x5A);
    CHECK(tape_total_cells(len) == 184);
    for (i = 0; i < 16; i++) CHECK(tape_cell(code, len, crc, i) == 0);            /* lead-in: all in track 0 */
    for (i = 0; i < 8; i++) CHECK(tape_cell(code, len, crc, (uint16_t)(16 + i)) == a5[i]);   /* MSB first */
}

/* ---- end to end: compile -> cells -> (damage) -> reader -> VM ---- */
#define MAXCELLS 2200
static uint8_t  cells[MAXCELLS];
static uint16_t ncells;
static reader_t rd;

static void make_cells(const char *src)
{
    uint8_t crc;
    uint16_t i;
    CHECK(tc_compile(src, code, &len, &pos) == TC_OK);
    crc = tape_crc(code, len);
    ncells = tape_total_cells(len);
    for (i = 0; i < ncells; i++) cells[i] = tape_cell(code, len, crc, i);
}

/* feed c[0..n); returns 1 = got the right program, 0 = nothing accepted, -1 = accepted a WRONG program */
static int play(const uint8_t *c, uint16_t n, int *errs)
{
    uint16_t i;
    int got = 0;
    reader_reset(&rd);
    for (i = 0; i < n; i++) {
        rd_event_t ev = reader_feed_bit(&rd, c[i]);
        if ((ev == RD_EV_LEN_ERROR || ev == RD_EV_CRC_ERROR || ev == RD_EV_END_ERROR) && errs) (*errs)++;
        if (ev == RD_EV_DONE) {
            if (rd.len == len && !memcmp(rd.buf, code, len)) got = got < 0 ? got : 1;
            else got = -1;
        }
    }
    return got;
}

static void test_end_to_end(void)
{
    static uint8_t bad[4 * MAXCELLS];
    uint16_t i, j, lead = TAPE_LEAD_BYTES * 8;
    int r, wrong, ok, cases, errs;

    make_cells("x=3*(4+5);print x");
    CHECK(ncells == 184);
    CHECK(play(cells, ncells, 0) == 1);
    CHECK(vm_run(rd.buf, rd.len, &res) == VM_OK && res.n_out == 1 && res.out[0] == 27);
    CHECK(!reader_busy(&rd));

    /* one hole in the wrong track, anywhere */
    wrong = 0;
    for (i = 0; i < ncells; i++) {
        memcpy(bad, cells, ncells);
        bad[i] ^= 1;
        r = play(bad, ncells, 0);
        if (r == -1) wrong++;
        if (i >= lead) CHECK(r == 0);                 /* inside the frame: must be rejected */
    }
    CHECK(wrong == 0);
    /* one cell lost (two holes punched on the same spot, or a hole not seen) */
    wrong = ok = 0;
    for (i = 0; i < ncells; i++) {
        for (j = 0; j < i; j++) bad[j] = cells[j];
        for (j = (uint16_t)(i + 1); j < ncells; j++) bad[j - 1] = cells[j];
        r = play(bad, (uint16_t)(ncells - 1), 0);
        if (r == -1) wrong++;
        if (r == 1) ok++;
        if (i >= lead) CHECK(r == 0);
    }
    CHECK(wrong == 0);
    printf("  one cell lost: %d places, %d wrong programs accepted, %d still read correctly (lead-in)\n", ncells, wrong, ok);
    /* one cell read twice */
    wrong = ok = 0;
    for (i = 0; i < ncells; i++) {
        for (j = 0; j <= i; j++) bad[j] = cells[j];
        for (j = i; j < ncells; j++) bad[j + 1] = cells[j];
        r = play(bad, (uint16_t)(ncells + 1), 0);
        if (r == -1) wrong++;
        if (r == 1) ok++;
        if (i >= lead && i < ncells - 1) CHECK(r == 0);   /* a doubled last cell falls after the frame: harmless */
    }
    CHECK(wrong == 0);
    printf("  one cell doubled: %d places, %d wrong programs accepted, %d still read correctly (lead-in)\n", ncells, wrong, ok);
    /* two cells lost: count how many wrong programs get through (should be very few) */
    wrong = cases = 0;
    for (i = lead; i < ncells; i++)
        for (j = (uint16_t)(i + 1); j < ncells; j++) {
            uint16_t k, m = 0;
            for (k = 0; k < ncells; k++) if (k != i && k != j) bad[m++] = cells[k];
            if (play(bad, m, 0) == -1) wrong++;
            cases++;
        }
    CHECK(wrong == 0);
    printf("  two cells lost: %d cases, %d wrong programs accepted\n", cases, wrong);
    /* a dead punch or a dead sensor: every cell of one track is missing */
    { uint16_t m = 0; for (i = 0; i < ncells; i++) if (cells[i]) bad[m++] = 1; CHECK(play(bad, m, 0) == 0); }
    { uint16_t m = 0; for (i = 0; i < ncells; i++) if (!cells[i]) bad[m++] = 0; CHECK(play(bad, m, 0) == 0); }

    /* the start code only counts after 8 blank (0) cells */
    for (i = 0; i < 7; i++) bad[i] = 0;
    memcpy(bad + 7, cells + lead, (size_t)(ncells - lead));
    CHECK(play(bad, (uint16_t)(7 + ncells - lead), 0) == 0);
    for (i = 0; i < 8; i++) bad[i] = 0;
    memcpy(bad + 8, cells + lead, (size_t)(ncells - lead));
    CHECK(play(bad, (uint16_t)(8 + ncells - lead), 0) == 1);
    /* whole bytes at once (the virtual tape) */
    { uint8_t crc = tape_crc(code, len); rd_event_t ev = RD_EV_NONE; reader_reset(&rd);
      for (i = 0; i < tape_total_bytes(len); i++) ev = reader_feed_byte(&rd, tape_byte(code, len, crc, i));
      CHECK(ev == RD_EV_DONE); }
    /* an A5 5A pair inside the program does not end or restart the frame */
    make_cells("a=165;b=90;print a");
    CHECK(play(cells, ncells, 0) == 1);
    /* length 0 is refused */
    { static const uint8_t t[] = { 0, 0, 0xA5, 0x5A, 0x00, 0xFF }; rd_event_t ev = RD_EV_NONE; reader_reset(&rd);
      for (i = 0; i < sizeof t; i++) ev = reader_feed_byte(&rd, t[i]);
      CHECK(ev == RD_EV_LEN_ERROR); }
    /* a wrong end code is reported even when the checksum is right */
    make_cells("y=6*7;print y");
    memcpy(bad, cells, ncells); bad[ncells - 1] ^= 1;
    errs = 0; CHECK(play(bad, ncells, &errs) == 0 && errs == 1);
    /* two programs back to back, then a damaged one, then a good one again */
    memcpy(bad, cells, ncells); memcpy(bad + ncells, cells, ncells);
    memcpy(bad + 2 * ncells, cells, ncells); bad[2 * ncells + 70] ^= 1;
    memcpy(bad + 3 * ncells, cells, ncells);
    { int done = 0; errs = 0; reader_reset(&rd);
      for (i = 0; i < 4 * ncells; i++) {
          rd_event_t ev = reader_feed_bit(&rd, bad[i]);
          if (ev == RD_EV_DONE) done++;
          if (ev == RD_EV_LEN_ERROR || ev == RD_EV_CRC_ERROR || ev == RD_EV_END_ERROR) errs++;
      }
      CHECK(done == 3 && errs == 1); }
    /* the longest program */
    { char big[1024]; int k; big[0] = 0; for (k = 0; k < 62; k++) strcat(big, "a=1;"); strcat(big, "print a;print a;");
      make_cells(big); CHECK(len == 255 && ncells == (255 + 9) * 8); CHECK(play(cells, ncells, 0) == 1); }
}

/* ---- the analog decoder against a simple model of the reader head ----
 * Holes of width HOLE pass a slit of width `slit`. The tape moves one cell,
 * stops while the next hole is punched, moves again. Track 1 may sit `skew`
 * mm ahead of or behind track 0 (the two punches are mounted by hand). */
static uint32_t lcg = 12345;
static int rnd(int n) { lcg = lcg * 1103515245u + 12345u; return (int)((lcg >> 16) % (uint32_t)n); }

static double seen(double centre, double hole, double slit)   /* part of the slit that is open, 0..1 */
{
    double lo = centre - hole / 2, hi = centre + hole / 2, a = -slit / 2, b = slit / 2;
    double o = (hi < b ? hi : b) - (lo > a ? lo : a);
    return o <= 0 ? 0 : o / slit;
}

/* returns the number of bits that differ from the tape (0 = perfect), or 9999 when the count is wrong */
static int optics(double pitch, double hole, double slit, double skew, int noise, double drift, double speed_mm_s)
{
    static uint8_t out[MAXCELLS + 64];
    dec_t d;
    const double paper = 780, open = 60;      /* ADC counts: about 3.8 V and 0.3 V */
    double s = -20.0;                         /* tape position; cell k passes the head when s = k * pitch */
    long   t, total;
    int    n = 0, diff = 0, moving_ms = (int)(pitch / speed_mm_s * 1000.0), k;
    const int pause_ms = 200;

    dec_init(&d, (uint16_t)paper, (uint16_t)paper);
    total = (long)(ncells + 12) * (moving_ms + pause_ms);
    for (t = 0; t < total; t++) {
        double lvl = paper * (1.0 - drift * (double)t / (double)total);
        double f[2] = { 0, 0 };
        int    a[2], c, k0;
        uint8_t ev;
        if ((t % (moving_ms + pause_ms)) < moving_ms) s += speed_mm_s / 1000.0;
        k0 = (int)(s / pitch);
        for (k = k0 - 2; k <= k0 + 2; k++) {
            if (k < 0 || k >= ncells) continue;
            c = cells[k];
            f[c] += seen(s - k * pitch - (c ? skew : 0.0), hole, slit);
        }
        for (c = 0; c < 2; c++) {
            double v = lvl - (lvl - open) * (f[c] > 1 ? 1 : f[c]);
            a[c] = (int)v + (noise ? rnd(2 * noise + 1) - noise : 0);
            if (a[c] < 0) a[c] = 0;
            if (a[c] > 1023) a[c] = 1023;
        }
        ev = dec_sample(&d, (uint16_t)a[0], (uint16_t)a[1]);
        if ((ev & DEC_HOLE0) && n < MAXCELLS + 60) out[n++] = 0;
        if ((ev & DEC_HOLE1) && n < MAXCELLS + 60) out[n++] = 1;
    }
    if (n != ncells) return 9999;
    for (k = 0; k < n; k++) if (out[k] != cells[k]) diff++;
    return diff;
}

static void test_decoder(void)
{
    static const double skews[] = { 0.0, 1.5, -1.5, 2.5, -2.5 };
    unsigned i;
    int bad;

    make_cells("x=3*(4+5);print x");
    for (i = 0; i < sizeof skews / sizeof skews[0]; i++) {
        CHECK(optics(5.5, 3.0, 1.0, skews[i], 8, 0.0, 9.25) == 0);     /* as designed */
        CHECK(optics(5.0, 3.0, 1.0, skews[i], 8, 0.0, 9.25) == 0);     /* the smallest pitch allowed */
        CHECK(optics(6.0, 3.0, 1.5, skews[i], 8, 0.10, 9.25) == 0);    /* thick roll, wider slit, level drifting 10% */
    }
    CHECK(optics(5.5, 2.2, 1.0, 1.5, 12, -0.10, 9.25) == 0);           /* small ragged hole, more noise, level rising */
    CHECK(optics(5.5, 3.0, 1.0, 0.0, 8, 0.0, 40.0) == 0);              /* pulled by hand, about 4 cm/s */
    /* without the slit the head cannot separate two holes in a row: this is why the slit is required */
    bad = optics(5.0, 3.0, 4.6, 0.0, 8, 0.0, 9.25);
    CHECK(bad != 0);
    printf("  no slit (4.6 mm opening) at 5 mm pitch: %s\n", bad == 9999 ? "cells merge, wrong count" : "bits wrong");
    /* how much skew is too much at 5.5 mm pitch */
    for (i = 30; i <= 60; i += 5)
        if (optics(5.5, 3.0, 1.0, i / 10.0, 8, 0.0, 9.25) != 0) break;
    printf("  track skew tolerated at 5.5 mm pitch: under %.1f mm\n", i / 10.0);
    CHECK(i >= 30);
}

int main(void)
{
    test_compiler();
    test_vm();
    test_tape();
    test_end_to_end();
    test_decoder();
    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
