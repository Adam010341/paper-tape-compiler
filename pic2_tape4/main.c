// ?? LED + LCD + ????4 bit ???? sensor test 3?
//
//   LED?? 19 ? RD0 = ? 1 ? bit?20 ? RD1 = ? 2 ??21 ? RD2 = ? 3 ??22 ? RD3 = ? 4 ?
//   ???PIC ? ? 330 ??1 k? ? LED ???LED ?? ? GND
//   ?? 1?1 ????? ?????? 0?0 ????? ???
//   ?? 1101 ? 19 ??20 ??21 ??22 ?
//   ? RB0 ? RB2 = ????????LCD ????? 1 ?????????????????????????
//   ?? 4 ???????? bit ?? LED?????????
//
// ????HS1206A????????????? bit ?????1 ?????0 ?????
//   ???????????
//   ?? 4 ??DONE????? 4 ? bit ?????????????????
//   5V ? ??? +???????? ?????? NPN ??? C?RC2?? 17 ??? 1 k? ? ??? B???? E ? GND
//   ???????????RC2 ? 100 ? ? ??? +???? ? ? GND??????
//
// LCD1602???? pic2_reader ??????????????
//   LCD 1 VSS ? GND        LCD 2 VDD ? 5V         LCD 3 V0 ? ??????????????? 5V?GND?
//   LCD 4 RS  ? RE0?? 8 ??   LCD 5 RW ? GND    LCD 6 E ? RE1?? 9 ??
//   LCD 11 D4 ? RA2?? 4 ??  12 D5 ? RA3?? 5 ??  13 D6 ? RA4?? 6 ??  14 D7 ? RA5?? 7 ??
//   LCD 15 A ? 5V?????????? 100 ??   LCD 16 K ? GND    ?LCD 7?10 ???
//   ?????LCD INIT OK ? PUT PAPER UNDER SENSORS 3 2 1 ? MEASURING PAPER ? PAPER (mV) ? HOLE BELOW (mV) ? READY
//   ????????? MEASURING PAPER ???????
//   ??????
//     ? 1 ?  BITS: 110_        ? ??? bit?_ = ??????? 4 ????? DONE
//     ? 2 ?  T0 3820 T1 3905    ? ????????mV??? 200 ms ??
//
// ????? sensor test 3 ????
//
// ??????????
//   ???? Timer2 ?????? 1 ms ?????????
//   ???????????????????????????????????
//
//   Timer2 ???? 1 ms??? RA0?RA1 ? ??????? ? ????? ? ????? bit ????
//   ?????????    ????? bit ????? LIVE_MS ??????????
//
// ?????LIVE_MS ?? 0 ?????
//   T0 3820 mV ###############..... low 3790       | T1 3905 mV ###############..... low 3890       | holes 3/2  bits 01011
//   low  = ?????????????????????????
//   bits = ????????????? bit
//
// ????RD4 = 0 ??RD5 = 1 ???????????
// ???RB0 ? RB2 ? GND???? = ???? LED + ????
// UART?USB ? TTL ????RXD?? RC6?? 25 ?????? GND
//
// ??????? MPLAB ?? ????Project Properties ? General ? Encoding ?? UTF-8?
// ??????? ??? ???????

#pragma config OSC = INTIO67
#pragma config FCMEN = OFF
#pragma config IESO = ON
#pragma config PWRT = OFF
#pragma config BOREN = SBORDIS
#pragma config BORV = 3
#pragma config WDT = OFF
#pragma config CCP2MX = PORTC
#pragma config PBADEN = OFF
#pragma config LPT1OSC = OFF
#pragma config MCLRE = OFF
#pragma config STVREN = ON
#pragma config LVP = OFF
#pragma config XINST = OFF

#include <xc.h>
#include <stdio.h>
#define _XTAL_FREQ 8000000

// ======== ??? ========
#define ENTER_PCT  60   // ???? 60% ???????????
#define LEAVE_PCT  80   // ???? 80% ?????????? ENTER_PCT ?
#define IN_MS       3   // ??? ms ???????
#define OUT_MS      8   // ??? ms ????????
#define TRACK_PAPER 0   // 0 = ???????1 = ????????
// ========================

// ======== ?? ========
#define LIVE_MS   200   // ?? ms ???????????????0 = ?? bit
#define BAUD     9600   // 9600 ? 57600????????
// ======================

// ======== ??? ========
#define BEEP        1   // 1 = ?? bit ???0 = ??
#define BEEP0_MS   40   // ?? 0 ????ms?
#define BEEP1_MS  120   // ?? 1 ????ms?????????? 0?1
#define PASSIVE     0   // 0 = ??????????1 = ??????? 500 Hz ???
// ?? = ????? ms??? ms??? ms??? ms ?????? 0 ????
const unsigned int SND_BIT0[]  = {BEEP0_MS, 0};
const unsigned int SND_BIT1[]  = {BEEP1_MS, 0};
const unsigned int SND_DONE0[] = {BEEP0_MS, 200, 80, 80, 80, 80, 500, 0};   // ? 4 ?? 0 + ???
const unsigned int SND_DONE1[] = {BEEP1_MS, 200, 80, 80, 80, 80, 500, 0};   // ? 4 ?? 1 + ???
// ========================

#define PAPER_MIN_MV 1500

// ---- ??????????? ----
volatile unsigned int  raw[2];              // ??? ADC ?
volatile unsigned int  low[2] = {1023, 1023};
volatile unsigned int  holes[2];
volatile unsigned char inHole[2];
volatile unsigned int  ms;                  // ???????? 1 ms ? 1
volatile unsigned char q[64];               // bit ???????????????
volatile unsigned char qHead, qTail;
#define NLED 4
const unsigned char ledMask[NLED] = {0x01, 0x02, 0x04, 0x08};   // RD0 RD1 RD2 RD3
volatile unsigned char ledIdx;              // ??? bit ????? LED?0..3??4 = ??
volatile char lcdBits[NLED + 1];            // ? LCD ??? bit ????? "110_"
volatile unsigned char lcdDirty;            // 1 = ? 1 ????
// ?????????????
const unsigned int *snd;                    // ???????0 = ???
unsigned char sndIdx;                       // ????????? = ????? = ??
unsigned int  sndLeft;                      // ?????? ms
unsigned char sndDone;                      // 1 = ????????? bit ??????

// ---- ?????? ----
unsigned int  paper[2];
unsigned int  enterT[2], leaveT[2];         // ???????????????????
unsigned char run[2], nAvg[2];
unsigned int  sum[2];

unsigned int readAdc(unsigned char ch) {
    ADCON0 = (unsigned char)((ch << 2) | 0x01);
    __delay_us(10);
    ADCON0bits.GO = 1;
    while (ADCON0bits.GO) { }
    return ((unsigned int)ADRESH << 8) | ADRESL;
}

unsigned int toMv(unsigned int r) {
    return (unsigned int)((unsigned long)r * 5000UL / 1023UL);
}

unsigned int pct(unsigned int v, unsigned char p) {
    return (unsigned int)((unsigned long)v * p / 100UL);
}

void setThresholds(unsigned char k) {
    enterT[k] = pct(paper[k], ENTER_PCT);
    leaveT[k] = pct(paper[k], LEAVE_PCT);
}

void putch(char c) {
    while (!TXSTAbits.TRMT) { }
    TXREG = c;
}

// ======== LCD1602?4-bit ???? repo ? common/lcd.c ??? ========
#define LCD_RS LATEbits.LATE0
#define LCD_E  LATEbits.LATE1

void lcdNibble(unsigned char n) {
    LATA = (unsigned char)((LATA & 0xC3) | ((n & 0x0F) << 2));   // D4..D7 = RA2..RA5
    LCD_E = 1; __delay_us(5); LCD_E = 0; __delay_us(100);   // ????????? LCD ????
}
void lcdSend(unsigned char rs, unsigned char b) {
    LCD_RS = rs;
    lcdNibble((unsigned char)(b >> 4));
    lcdNibble(b);
}
void lcdInit(void) {
    __delay_ms(100);                // LCD ?????????
    LCD_RS = 0;
    lcdNibble(0x3); __delay_ms(5);
    lcdNibble(0x3); __delay_ms(1);
    lcdNibble(0x3);
    lcdNibble(0x2);                 // 4-bit
    lcdSend(0, 0x28);               // 2 ??5x8
    lcdSend(0, 0x0C);               // ????????
    lcdSend(0, 0x06);
    lcdSend(0, 0x01); __delay_ms(5);
}
// ?? row ??0 ? 1???????? 16 ?????
void lcdLine(unsigned char row, const char *s) {
    unsigned char n = 0;
    lcdSend(0, (unsigned char)(0x80 | (row ? 0x40 : 0x00)));
    while (*s && n < 16) { lcdSend(1, (unsigned char)*s++); n++; }
    while (n < 16) { lcdSend(1, ' '); n++; }
}

// ? 1 ??BITS: 110__   ???? DONE
void lcdShowBits(void) {
    char buf[17];
    unsigned char k, full;
    INTCONbits.GIE = 0;
    for (k = 0; k < NLED; k++) buf[6 + k] = lcdBits[k];
    full = (ledIdx >= NLED);
    lcdDirty = 0;
    INTCONbits.GIE = 1;
    buf[0] = 'B'; buf[1] = 'I'; buf[2] = 'T'; buf[3] = 'S'; buf[4] = ':'; buf[5] = ' ';
    buf[6 + NLED] = 0;
    lcdLine(0, buf);
    if (full) { lcdSend(0, 0x80 | 12); lcdSend(1, 'D'); lcdSend(1, 'O'); lcdSend(1, 'N'); lcdSend(1, 'E'); }
}

// ? 2 ??????
void lcdShowVolts(void) {
    char buf[17];
    unsigned int r0, r1;
    INTCONbits.GIE = 0; r0 = raw[0]; r1 = raw[1]; INTCONbits.GIE = 1;
    sprintf(buf, "T0 %4u T1 %4u", toMv(r0), toMv(r1));
    lcdLine(1, buf);
}

// ????????????????????? 1
unsigned char step(unsigned char k, unsigned int a) {
    if (!inHole[k]) {
        if (a < enterT[k]) {
            if (++run[k] >= IN_MS) {
                inHole[k] = 1; run[k] = 0; nAvg[k] = 0; sum[k] = 0;
                return 1;
            }
        } else {
            run[k] = 0;
            if (TRACK_PAPER && a >= leaveT[k]) {
                sum[k] += a;
                if (++nAvg[k] >= 32) {
                    paper[k] = (unsigned int)((3UL * paper[k] + (sum[k] >> 5)) >> 2);
                    setThresholds(k);
                    sum[k] = 0; nAvg[k] = 0;
                }
            }
        }
    } else {
        if (a > leaveT[k]) {
            if (++run[k] >= OUT_MS) { inHole[k] = 0; run[k] = 0; }
        } else {
            run[k] = 0;
        }
    }
    return 0;
}

// ??? ms ????????????????????????????
void beepBlocking(unsigned int t) {
    unsigned int i;
    for (i = 0; i < t; i++) {
        if (PASSIVE) LATCbits.LATC2 ^= 1;   // ????? 1 ms ??? = 500 Hz
        else         LATCbits.LATC2 = 1;
        __delay_ms(1);
    }
    LATCbits.LATC2 = 0;
}

void playSound(const unsigned int *p) {
    snd = p; sndIdx = 0; sndLeft = p[0];
}

void pushBit(unsigned char b) {
    unsigned char next = (unsigned char)((qHead + 1) & 63);
    holes[b]++;

    if (next != qTail) { q[qHead] = b; qHead = next; }   // ??????????????

    // ??????? LED???????????????
    if (ledIdx < NLED) {
        if (b) LATD |= ledMask[ledIdx];
        else   LATD &= (unsigned char)~ledMask[ledIdx];
        lcdBits[ledIdx] = b ? '1' : '0';
        ledIdx++;
        lcdDirty = 1;                           // LCD ???????????
        if (BEEP && ledIdx == NLED) {           // ???? 4 ??bit ? + ???
            playSound(b ? SND_DONE1 : SND_DONE0);
            sndDone = 1;
            return;
        }
    }
    if (BEEP && !sndDone) playSound(b ? SND_BIT1 : SND_BIT0);   // ??? bit ?
}

// ======== Timer2 ???? 1 ms ??? ========
void __interrupt() isr(void) {
    unsigned char k;
    unsigned int a;
    if (PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF = 0;
        ms++;
        for (k = 0; k < 2; k++) {
            a = readAdc(k);
            raw[k] = a;
            if (a < low[k]) low[k] = a;
            if (step(k, a)) pushBit(k);
        }
        LATDbits.LATD4 = inHole[0];
        LATDbits.LATD5 = inHole[1];

        // ???????????????
        if (snd && sndLeft == 0) {              // ?????????
            sndIdx++;
            if (snd[sndIdx] == 0) { snd = 0; sndDone = 0; }
            else sndLeft = snd[sndIdx];
        }
        if (snd && !(sndIdx & 1)) {             // ??? = ?
            sndLeft--;
            if (PASSIVE) LATCbits.LATC2 ^= 1;   // ? 1 ms ??? = 500 Hz
            else         LATCbits.LATC2 = 1;
        } else {                                // ??? = ??????
            if (snd) sndLeft--;
            LATCbits.LATC2 = 0;
        }
    }
}

// ?????????? 16-bit ?????????????
unsigned int get16(volatile unsigned int *p) {
    unsigned int v;
    INTCONbits.GIE = 0; v = *p; INTCONbits.GIE = 1;
    return v;
}

void measurePaper(void) {
    unsigned long s0 = 0, s1 = 0;
    unsigned char k;
    char buf[17];
    PIE1bits.TMR2IE = 0;                        // ????????????
    snd = 0; sndDone = 0; LATCbits.LATC2 = 0;   // ??????
    lcdLine(0, "MEASURING PAPER");
    lcdLine(1, "keep paper still");
    LATDbits.LATD4 = 1; LATDbits.LATD5 = 1;
    for (k = 0; k < 64; k++) {
        s0 += readAdc(0);
        s1 += readAdc(1);
        __delay_ms(2);
    }
    paper[0] = (unsigned int)(s0 / 64);
    paper[1] = (unsigned int)(s1 / 64);
    for (k = 0; k < 2; k++) {
        inHole[k] = 0; run[k] = 0; nAvg[k] = 0; sum[k] = 0; holes[k] = 0; low[k] = 1023;
        setThresholds(k);
    }
    qHead = 0; qTail = 0;
    ledIdx = 0;
    LATD &= (unsigned char)~0x0F;               // ?? LED ???RD0..RD3?
    for (k = 0; k < NLED; k++) lcdBits[k] = '_';
    lcdBits[NLED] = 0;
    lcdDirty = 1;
    LATDbits.LATD4 = 0; LATDbits.LATD5 = 0;

    printf("\r\npaper  T0 %4u mV  T1 %4u mV\r\n", toMv(paper[0]), toMv(paper[1]));
    printf("hole if below  T0 %4u mV  T1 %4u mV  (%u%%)\r\n",
           toMv(enterT[0]), toMv(enterT[1]), ENTER_PCT);
    printf("hole ends above T0 %4u mV  T1 %4u mV  (%u%%)\r\n",
           toMv(leaveT[0]), toMv(leaveT[1]), LEAVE_PCT);
    for (k = 0; k < 2; k++) {
        if (toMv(paper[k]) < PAPER_MIN_MV) {
            printf("!! T%u paper is only %u mV\r\n", k, toMv(paper[k]));
        }
    }

    // LCD?????????????
    lcdLine(0, "PAPER (mV)");
    sprintf(buf, "T0 %4u T1 %4u", toMv(paper[0]), toMv(paper[1]));
    lcdLine(1, buf);
    __delay_ms(1500);

    lcdLine(0, "HOLE BELOW (mV)");
    sprintf(buf, "T0 %4u T1 %4u", toMv(enterT[0]), toMv(enterT[1]));
    lcdLine(1, buf);
    __delay_ms(1500);

    for (k = 0; k < 2; k++) {
        if (toMv(paper[k]) < PAPER_MIN_MV) {
            sprintf(buf, "!! T%u PAPER LOW", k);
            lcdLine(0, buf);
            lcdLine(1, "check sensor");
            __delay_ms(2000);
        }
    }

    lcdLine(0, "READY");
    lcdLine(1, "pull the tape");
    __delay_ms(1000);
    lcdLine(1, "");
    lcdDirty = 1;                               // ?? BITS ??

    TMR2 = 0; PIR1bits.TMR2IF = 0;
    PIE1bits.TMR2IE = 1;                        // ?????
}

void bar(unsigned int mv) {
    unsigned char i, n = (unsigned char)(mv / 250u);
    for (i = 0; i < 20; i++) putch(i < n ? '#' : '.');
}

void liveLine(void) {
    unsigned int r0, r1, l0, l1, h0, h1;
    unsigned char in0, in1;

    INTCONbits.GIE = 0;                         // ???????????
    r0 = raw[0]; r1 = raw[1]; l0 = low[0]; l1 = low[1];
    h0 = holes[0]; h1 = holes[1]; in0 = inHole[0]; in1 = inHole[1];
    low[0] = 1023; low[1] = 1023;
    INTCONbits.GIE = 1;

    printf("T0 %4u mV ", toMv(r0)); bar(toMv(r0)); printf(" low %4u%s| ", toMv(l0), in0 ? " HOLE " : "      ");
    printf("T1 %4u mV ", toMv(r1)); bar(toMv(r1)); printf(" low %4u%s| ", toMv(l1), in1 ? " HOLE " : "      ");
    printf("holes %u/%u  bits ", h0, h1);
    while (qTail != qHead) {                    // ???????? bit
        putch(q[qTail] ? '1' : '0');
        qTail = (unsigned char)((qTail + 1) & 63);
    }
    printf("\r\n");
}

void main(void) {
    unsigned int lastLine = 0, lastBit = 0, lastLcd = 0;
    unsigned char k, nbits = 0, byteVal = 0, b;

    OSCCON = 0x70;                  // 8 MHz
    ADCON1 = 0x0D;                  // AN0?AN1 ??
    ADCON2 = 0x91;
    LATD = 0; TRISD = 0x00;         // RD0..RD3 = ?? LED?RD4/RD5 = ??????
    LATA = 0; TRISA = 0xC3;         // RA0?RA1 = ????????RA2..RA5 = LCD D4..D7????
    LATE = 0; TRISE = 0x00;         // RE0 = LCD RS?RE1 = LCD E
    TRISB = 0xFF; INTCON2bits.RBPU = 0;
    LATCbits.LATC2 = 0;
    TRISC = 0xFB;                   // RC2 = ?????????????RC6/RC7 ? UART?
    TXSTA = 0x24; RCSTA = 0x80;
#if BAUD == 57600
    BAUDCONbits.BRG16 = 1; SPBRG = 34;
#else
    BAUDCONbits.BRG16 = 0; SPBRG = 51;
#endif

    // Timer2?8 MHz/4 = 2 MHz ? ?? 4 = 500 kHz ? ? 125 ? = 4 kHz ? ?? 4 = 1 kHz?? 1 ms ?????
    PR2 = 124;
    T2CON = 0x1D;                   // ?? 1:4?Timer2 ???? 1:4
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;

    // ---- ???? ----
    lcdInit();
    beepBlocking(100);              // ??????????????
    lcdLine(0, "LCD INIT OK");
    lcdLine(1, "4-BIT TAPE TEST");
    __delay_ms(1500);

    lcdLine(0, "PUT PAPER UNDER");
    for (k = 3; k > 0; k--) {       // ?? 3 ??????????????
        char buf[17];
        sprintf(buf, "SENSORS ...  %u", k);
        lcdLine(1, buf);
        LATDbits.LATD4 = 1; LATDbits.LATD5 = 1; __delay_ms(500);
        LATDbits.LATD4 = 0; LATDbits.LATD5 = 0; __delay_ms(500);
    }
    printf("\r\n--- sensor test 3 (interrupt) ---  enter %u%%  leave %u%%  in %u ms  out %u ms\r\n",
           ENTER_PCT, LEAVE_PCT, IN_MS, OUT_MS);
    measurePaper();

    while (1) {
        // ??????? LED + ????
        if (!PORTBbits.RB0 || !PORTBbits.RB2) {
            __delay_ms(30);
            while (!PORTBbits.RB0 || !PORTBbits.RB2) { }
            printf("\r\n(reset: 4 LEDs off, re-measure paper)");
            PIE1bits.TMR2IE = 0;            // ??????????????????
            snd = 0; sndDone = 0;
            if (BEEP) { beepBlocking(60); __delay_ms(60); beepBlocking(60); }   // ??????
            measurePaper();
            nbits = 0; byteVal = 0;
            lastLine = get16(&ms); lastBit = lastLine;
        }

        // LCD??? bit ?????? 1 ??? 200 ms ??? 2 ???
        if (lcdDirty) lcdShowBits();
        if ((unsigned int)(get16(&ms) - lastLcd) >= 200) {
            lastLcd = get16(&ms);
            lcdShowVolts();
        }

        if (LIVE_MS) {
            // ??????????????bit ????????
            if ((unsigned int)(get16(&ms) - lastLine) >= LIVE_MS) {
                lastLine = get16(&ms);
                liveLine();
            }
        } else {
            // bit ????? bit ????? 8 ???? byte
            while (qTail != qHead) {
                b = q[qTail];
                qTail = (unsigned char)((qTail + 1) & 63);
                putch(b ? '1' : '0');
                byteVal = (unsigned char)((byteVal << 1) | b);
                if (++nbits == 8) { printf(" = %02X\r\n", byteVal); nbits = 0; byteVal = 0; }
                lastBit = get16(&ms);
            }
            // 2 ???????????
            if ((unsigned int)(get16(&ms) - lastBit) >= 2000) {
                lastBit = get16(&ms);
                if (nbits) { printf("  (%u bits not finished)\r\n", nbits); nbits = 0; byteVal = 0; }
                printf("T0 %4u mV  T1 %4u mV  holes %u/%u\r\n",
                       toMv(get16(&raw[0])), toMv(get16(&raw[1])),
                       get16(&holes[0]), get16(&holes[1]));
            }
        }
    }
}