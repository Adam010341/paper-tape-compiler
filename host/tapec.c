/* PC tool: reads programs from stdin (one per line) and shows what the two
 * machines would do with them.  Used by hand and by fuzz.py.
 *   ./tapec          human-readable: bytecode, the two tracks of every byte, result
 *   ./tapec --fuzz   one machine-readable line per input line            */
#include <stdio.h>
#include <string.h>
#include "compiler.h"
#include "vm.h"
#include "reader.h"

static const char *const err_name[] = {
    "OK", "EMPTY", "STATEMENT", "NEED_OP", "NEED_VALUE", "RANGE", "PAREN", "CHAR", "INCOMPLETE", "TOO_LONG", "DEPTH"
};

int main(int argc, char **argv)
{
    static char line[4096];
    static reader_t rd;
    uint8_t code[CODE_MAX], len, pos, crc;
    vm_result_t res;
    int fuzz = argc > 1 && !strcmp(argv[1], "--fuzz");

    while (fgets(line, sizeof line, stdin)) {
        size_t n = strlen(line);
        tc_err_t e;
        vm_err_t ve;
        uint16_t i, rows;
        uint8_t k;

        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        e = tc_compile(line, code, &len, &pos);
        if (e != TC_OK) {
            if (fuzz) printf("ERR %s\n", err_name[e]);
            else printf("%s\n%*s^ %s\n", line, pos, "", tc_err_text(e));
            continue;
        }
        ve = vm_run(code, len, &res);
        if (fuzz) {
            printf("OK");
            for (i = 0; i < len; i++) printf(" %02X", code[i]);
            printf(" |");
            for (k = 0; k < res.n_out && k < VM_OUT_MAX; k++) printf(" %u", res.out[k]);
            if (ve != VM_OK) printf(" %s", vm_err_text(ve));
            printf("\n");
            continue;
        }
        printf("%s\n%u bytes:", line, len);
        for (i = 0; i < len; i++) printf(" %02X", code[i]);
        printf("\n");
        crc = tape_crc(code, len);
        rows = tape_total_bytes(len);
        reader_reset(&rd);
        printf("%u bytes on the tape = %u cells (upper line: track 1, lower line: track 0)\n", rows, tape_total_cells(len));
        for (i = 0; i < rows; i++) {
            uint8_t b = tape_byte(code, len, crc, i);
            rd_event_t ev = reader_feed_byte(&rd, b);
            printf("  %3u  %02X  ", i, b);
            for (k = 0; k < 8; k++) putchar((b >> (7 - k)) & 1 ? 'O' : '.');
            if (ev == RD_EV_START) printf("   start");
            if (ev == RD_EV_DONE) printf("   checksum and end code ok");
            printf("\n           ");
            for (k = 0; k < 8; k++) putchar((b >> (7 - k)) & 1 ? '.' : 'O');
            printf("\n");
        }
        printf("output:");
        for (k = 0; k < res.n_out && k < VM_OUT_MAX; k++) printf(" %u", res.out[k]);
        if (ve != VM_OK) printf(" %s", vm_err_text(ve));
        printf("\n\n");
    }
    return 0;
}
