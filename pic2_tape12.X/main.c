// 紙帶電腦：讀 12 bit 指令、檢查同位、解碼、執行（格式見 repo 最上層的 tape12_format.md）
//
// 偵測孔的部分（Timer2 每 1 ms 讀兩路感測器、門檻、去彈跳、開機量紙）原封不動沿用隊友的 pic2_tape4，
// 已經在實機上測過，這裡沒有改任何數字。改的是讀到 bit 之後的事：
//   1. 收滿 12 個 bit：前 3 個是功能碼，中間 8 個是參數，最後 1 個是同位檢查
//   2. 12 個 bit 裡 1 的個數要是偶數，不是的話顯示 PARITY ERROR、響警告聲，不執行
//   3. 照功能碼執行：print、servo、led、add、sub、mul、beep、msg
//   4. 讀到一半，超過 BIT_TIMEOUT_MS 沒有新的孔，就放棄這一條（LCD 顯示 INCOMPLETE）
//
// 接線：
//   讀取頭：0 軌接收管 → RA0（AN0），1 軌接收管 → RA1（AN1）（和 pic2_tape4 一樣）
//   LCD 1602：RS → RE0（第 8 腳），E → RE1（第 9 腳），D4–D7 → RA2–RA5（第 4–7 腳），RW 接 GND
//   蜂鳴器（有源，兩腳）：RC2（第 17 腳）→ 100 Ω → 長腳，短腳接 GND
//   伺服馬達 SG90：橘色訊號線 → RC1（第 16 腳），紅色接 5 V，棕色接 GND
//   4 顆 LED：RD0–RD3（第 19–22 腳）各串 330 Ω–1 kΩ 到 GND
//   RD4、RD5：0 軌、1 軌「現在有孔」的指示燈（可不接，和 pic2_tape4 一樣）
//   按鈕：RB0 或 RB2 接 GND，按一下 = 重新量紙、清掉讀到一半的指令
//   UART：TX（RC6，第 25 腳）→ USB 轉 TTL 的 RXD，9600 8N1，印出每個 bit 和執行結果
//
// LCD 顯示：
//   讀的時候  第 1 行  011 0011____ _    已經讀到的 bit，依「功能碼 參數 同位」分三段，_ = 還沒讀到
//             第 2 行  T0 3820 T1 3905   兩路感測器的電壓（mV），每 200 ms 更新
//   執行之後  第 1 行  指令，例如 ADD 3 5
//             第 2 行  結果，例如 3+5=8（一直顯示到下一條指令的第一個孔進來）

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
#include <string.h>
#define _XTAL_FREQ 8000000

// ======== 偵測孔的參數（和 pic2_tape4 一樣，已經實測過）========
#define ENTER_PCT  60   // 電壓低於紙的 60% 算「可能是孔」
#define LEAVE_PCT  80   // 電壓回到紙的 80% 以上算「孔結束了」
#define IN_MS       3   // 連續幾 ms 低於門檻才算進入孔
#define OUT_MS      8   // 連續幾 ms 高於門檻才算離開孔
#define TRACK_PAPER 0   // 0 = 紙的電壓只在開機量一次；1 = 讀的時候慢慢跟著調
#define PAPER_MIN_MV 1500
#define BAUD     9600

// ======== 12 bit 指令的參數 ========
#define NBITS          12       // 一條指令幾個 bit
#define BIT_TIMEOUT_MS 20000    // 讀到一半，超過這麼久沒有新的孔就放棄。洞距 9 公分時一個 bit 大約 8 秒，所以設 20 秒
#define SERVO_MIN_US   500      // 伺服馬達 0 度的脈衝寬度（微秒）。轉不到兩端就微調這兩個數字
#define SERVO_MAX_US   2500     // 伺服馬達 180 度的脈衝寬度
#define SERVO_HOLD_MS  1000     // 送幾 ms 的脈衝讓伺服馬達轉到位（之後停送，馬達會停在原地）
#define BEEP           1        // 1 = 每讀到一個 bit 嗶一聲（0 短、1 長）；0 = 不響

// 聲音 = 響幾 ms、停幾 ms、響幾 ms……，0 代表結束
const unsigned int SND_BIT0[] = {40, 0};
const unsigned int SND_BIT1[] = {120, 0};
const unsigned int SND_OK[]   = {60, 60, 60, 60, 300, 0};       // 同位正確：嗶嗶嗶——
const unsigned int SND_ERR[]  = {600, 200, 600, 200, 600, 0};   // 同位錯誤：長響三聲
unsigned int sndBeep[22];                                       // beep N 用，執行時才填

// msg 指令的 8 句話（每句最多 16 個字）
const char *const msgs[8] = {
    "HELLO NCKU",
    "MICROPROCESSOR",
    "HI PROFESSOR!",
    "PAPER TAPE PC",
    "NO WIRES INSIDE",
    "DATA ON PAPER",
    "THANK YOU",
    "HAVE A NICE DAY"
};

// ---- 中斷和主程式共用的變數（和 pic2_tape4 一樣）----
volatile unsigned int  raw[2];              // 最新一次的 ADC 值
volatile unsigned int  holes[2];            // 兩軌各看到幾個孔
volatile unsigned char inHole[2];           // 1 = 現在正在孔上
volatile unsigned int  ms;                  // 每 1 ms 加 1
volatile unsigned char q[64];               // 中斷讀到的 bit 先放這裡，主程式再拿
volatile unsigned char qHead, qTail;
const unsigned int *snd;                    // 正在播的聲音，0 = 沒有
unsigned char sndIdx;
unsigned int  sndLeft;

unsigned int  paper[2];
unsigned int  enterT[2], leaveT[2];
unsigned char run[2], nAvg[2];
unsigned int  sum[2];

// ---- 12 bit 指令用的變數 ----
unsigned char bitsIn[NBITS];    // 這一條指令已經讀到的 bit
unsigned char nbits = 0;        // 讀到第幾個
unsigned char showingResult = 0;    // 1 = LCD 正在顯示上一條的結果，先不要蓋掉
unsigned char op = 0;           // 功能碼（0–7）
unsigned char arg = 0;          // 參數（0–255）
unsigned char ones = 0;         // 12 個 bit 裡有幾個 1
unsigned char a = 0, b = 0;     // add / sub / mul 的兩個數
char line0[17];
char line1[17];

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

// ======== LCD1602，4 位元模式（和 pic2_tape4 一樣）========
#define LCD_RS LATEbits.LATE0
#define LCD_E  LATEbits.LATE1

void lcdNibble(unsigned char n) {
    LATA = (unsigned char)((LATA & 0xC3) | ((n & 0x0F) << 2));   // D4..D7 = RA2..RA5
    LCD_E = 1; __delay_us(5); LCD_E = 0; __delay_us(100);
}
void lcdSend(unsigned char rs, unsigned char v) {
    LCD_RS = rs;
    lcdNibble((unsigned char)(v >> 4));
    lcdNibble(v);
}
void lcdInit(void) {
    __delay_ms(100);
    LCD_RS = 0;
    lcdNibble(0x3); __delay_ms(5);
    lcdNibble(0x3); __delay_ms(1);
    lcdNibble(0x3);
    lcdNibble(0x2);
    lcdSend(0, 0x28);
    lcdSend(0, 0x0C);
    lcdSend(0, 0x06);
    lcdSend(0, 0x01); __delay_ms(5);
}
void lcdLine(unsigned char row, const char *s) {
    unsigned char n = 0;
    lcdSend(0, (unsigned char)(0x80 | (row ? 0x40 : 0x00)));
    while (*s && n < 16) { lcdSend(1, (unsigned char)*s++); n++; }
    while (n < 16) { lcdSend(1, ' '); n++; }
}

void lcdShowVolts(void) {
    char buf[17];
    unsigned int r0, r1;
    INTCONbits.GIE = 0; r0 = raw[0]; r1 = raw[1]; INTCONbits.GIE = 1;
    sprintf(buf, "T0 %4u T1 %4u", toMv(r0), toMv(r1));
    lcdLine(1, buf);
}

// ======== 判斷有沒有孔（和 pic2_tape4 一樣）：剛進入一個孔時回傳 1 ========
unsigned char step(unsigned char k, unsigned int v) {
    if (!inHole[k]) {
        if (v < enterT[k]) {
            if (++run[k] >= IN_MS) {
                inHole[k] = 1; run[k] = 0; nAvg[k] = 0; sum[k] = 0;
                return 1;
            }
        } else {
            run[k] = 0;
            if (TRACK_PAPER && v >= leaveT[k]) {
                sum[k] += v;
                if (++nAvg[k] >= 32) {
                    paper[k] = (unsigned int)((3UL * paper[k] + (sum[k] >> 5)) >> 2);
                    setThresholds(k);
                    sum[k] = 0; nAvg[k] = 0;
                }
            }
        }
    } else {
        if (v > leaveT[k]) {
            if (++run[k] >= OUT_MS) { inHole[k] = 0; run[k] = 0; }
        } else {
            run[k] = 0;
        }
    }
    return 0;
}

// 開始播一段聲音（主程式呼叫時要先關中斷，因為中斷也在用這幾個變數）
void playSound(const unsigned int *p) {
    snd = p; sndIdx = 0; sndLeft = p[0];
}

// 中斷裡讀到一個 bit：放進佇列，嗶一聲
void pushBit(unsigned char v) {
    unsigned char next = (unsigned char)((qHead + 1) & 63);
    holes[v]++;
    if (next != qTail) { q[qHead] = v; qHead = next; }
    if (BEEP) playSound(v ? SND_BIT1 : SND_BIT0);
}

// ======== Timer2 中斷，每 1 ms 一次（和 pic2_tape4 一樣）========
void __interrupt() isr(void) {
    unsigned char k;
    unsigned int v;
    if (PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF = 0;
        ms++;
        for (k = 0; k < 2; k++) {
            v = readAdc(k);
            raw[k] = v;
            if (step(k, v)) pushBit(k);
        }
        LATDbits.LATD4 = inHole[0];
        LATDbits.LATD5 = inHole[1];

        // 播聲音：偶數格響、奇數格停
        if (snd && sndLeft == 0) {
            sndIdx++;
            if (snd[sndIdx] == 0) { snd = 0; }
            else sndLeft = snd[sndIdx];
        }
        if (snd && !(sndIdx & 1)) {
            sndLeft--;
            LATCbits.LATC2 = 1;             // 有源蜂鳴器：通電就響
        } else {
            if (snd) sndLeft--;
            LATCbits.LATC2 = 0;
        }
    }
}

unsigned int get16(volatile unsigned int *p) {
    unsigned int v;
    INTCONbits.GIE = 0; v = *p; INTCONbits.GIE = 1;
    return v;
}

// 開機和按按鈕時量紙的電壓（和 pic2_tape4 一樣，只拿掉 4 個 bit 的 LED 部分）
void measurePaper(void) {
    unsigned long s0 = 0, s1 = 0;
    unsigned char k;
    char buf[17];
    PIE1bits.TMR2IE = 0;
    snd = 0; LATCbits.LATC2 = 0;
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
        inHole[k] = 0; run[k] = 0; nAvg[k] = 0; sum[k] = 0; holes[k] = 0;
        setThresholds(k);
    }
    qHead = 0; qTail = 0;
    LATD &= (unsigned char)~0x0F;
    LATDbits.LATD4 = 0; LATDbits.LATD5 = 0;

    printf("\r\npaper  T0 %4u mV  T1 %4u mV\r\n", toMv(paper[0]), toMv(paper[1]));
    printf("hole if below  T0 %4u mV  T1 %4u mV  (%u%%)\r\n",
           toMv(enterT[0]), toMv(enterT[1]), ENTER_PCT);
    for (k = 0; k < 2; k++) {
        if (toMv(paper[k]) < PAPER_MIN_MV) {
            printf("!! T%u paper is only %u mV\r\n", k, toMv(paper[k]));
        }
    }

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

    lcdLine(0, "READY: 12 BITS");
    lcdLine(1, "pull the tape");
    __delay_ms(1000);

    TMR2 = 0; PIR1bits.TMR2IF = 0;
    PIE1bits.TMR2IE = 1;
}

// ======== 以下是 12 bit 指令的部分 ========

// 把讀到的 bit 排成「功能碼 參數 同位」三段放進 line0，還沒讀到的用 _，例如 "011 0011____ _"
void showBits(void) {
    unsigned char k, pos = 0;
    for (k = 0; k < NBITS; k++) {
        if (k == 3 || k == 11) {
            line0[pos] = ' ';
            pos++;
        }
        if (k < nbits) {
            line0[pos] = (char)('0' + bitsIn[k]);
        } else {
            line0[pos] = '_';
        }
        pos++;
    }
    line0[pos] = 0;
    lcdLine(0, line0);
}

// 讓伺服馬達轉到 deg（0–180，0 = 我們的 -90 度，180 = 我們的 90 度）：每 20 ms 送一個 0.5–2.5 ms 的脈衝，送 SERVO_HOLD_MS 毫秒。
// 50 Hz 太慢，CCP 的硬體 PWM 做不到，所以用 Timer1 計時（一格 0.5 微秒）。
// 送脈衝的時候先關掉 Timer2 中斷，不然中斷會讓脈衝寬度不準；這時候紙帶已經停了，不會漏掉孔。
void servoMove(unsigned char deg) {
    unsigned int width;
    unsigned int k;
    width = (unsigned int)((SERVO_MIN_US + (unsigned long)deg * (SERVO_MAX_US - SERVO_MIN_US) / 180) * 2);
    PIE1bits.TMR2IE = 0;
    LATCbits.LATC2 = 0;
    T1CON = 0x81;                   // Timer1：16 位元讀寫、Fosc/4（2 MHz）、不分頻、打開
    for (k = 0; k < SERVO_HOLD_MS / 20; k++) {
        TMR1H = 0;
        TMR1L = 0;
        LATCbits.LATC1 = 1;         // 脈衝開始
        while (TMR1 < width) { }
        LATCbits.LATC1 = 0;         // 脈衝結束
        while (TMR1 < 40000) { }    // 湊滿 20 ms
    }
    T1CON = 0;
    TMR2 = 0; PIR1bits.TMR2IF = 0;
    PIE1bits.TMR2IE = 1;
}

// 收滿 12 個 bit 之後：檢查同位、解碼、執行
void execute(void) {
    unsigned char k, n;

    // 1. 同位檢查：12 個 bit 裡 1 的個數要是偶數
    ones = 0;
    for (k = 0; k < NBITS; k++) {
        ones += bitsIn[k];
    }
    if (ones % 2 == 1) {
        printf("  -> PARITY ERROR (%u ones), not executed\r\n", ones);
        showBits();                 // 把 12 個 bit 排好放進 line0
        lcdLine(1, line0);          // 第 2 行顯示讀到的 bit
        lcdLine(0, "PARITY ERROR");
        INTCONbits.GIE = 0; playSound(SND_ERR); INTCONbits.GIE = 1;
        return;
    }

    // 2. 解碼：前 3 個 bit 是功能碼，中間 8 個是參數
    op = (unsigned char)((bitsIn[0] << 2) | (bitsIn[1] << 1) | bitsIn[2]);
    arg = 0;
    for (k = 3; k < 11; k++) {
        arg = (unsigned char)((arg << 1) | bitsIn[k]);
    }
    a = arg >> 4;                   // add / sub / mul：前 4 bit 是 A
    b = arg & 0x0F;                 //                  後 4 bit 是 B
    LATD &= (unsigned char)~0x0F;   // 先把 4 顆 LED 關掉（led 指令會再點亮）

    // 3. 執行
    if (op == 0) {
        sprintf(line0, "PRINT %u", arg);
        sprintf(line1, "%u=", arg);         // 例如 65=01000001 'A'
        n = (unsigned char)strlen(line1);
        for (k = 0; k < 8; k++) {           // 接著顯示二進位
            line1[n] = (char)('0' + ((arg >> (7 - k)) & 1));
            n++;
        }
        if (arg >= 32 && arg <= 126) {      // 看得到的 ASCII 字元就一起顯示
            line1[n] = ' ';
            line1[n + 1] = '\'';
            line1[n + 2] = (char)arg;
            line1[n + 3] = '\'';
            n = n + 4;
        }
        line1[n] = 0;
    } else if (op == 1) {
        if (arg > 180) {
            arg = 180;              // 超過 180 就當 180
        }
        // 紙帶上存的是 0–180，我們的角度是 -90 到 90：參數 0 = -90 度，90 = 0 度（正中間），180 = 90 度
        sprintf(line0, "SERVO %d DEG", (int)arg - 90);
        sprintf(line1, "turning...");
        lcdLine(0, line0);
        lcdLine(1, line1);
        servoMove(arg);
        sprintf(line1, "at %d deg", (int)arg - 90);
    } else if (op == 2) {
        LATD = (unsigned char)((LATD & 0xF0) | (arg & 0x0F));   // 最低 4 bit → RD3..RD0
        sprintf(line0, "LED %u", arg);
        sprintf(line1, "LEDs %u%u%u%u", (arg >> 3) & 1, (arg >> 2) & 1, (arg >> 1) & 1, arg & 1);
    } else if (op == 3) {
        sprintf(line0, "ADD %u %u", a, b);
        sprintf(line1, "%u+%u=%u", a, b, a + b);
    } else if (op == 4) {
        sprintf(line0, "SUB %u %u", a, b);
        sprintf(line1, "%u-%u=%d", a, b, (int)a - (int)b);
    } else if (op == 5) {
        sprintf(line0, "MUL %u %u", a, b);
        sprintf(line1, "%u*%u=%u", a, b, a * b);
    } else if (op == 6) {
        if (arg > 10) {
            arg = 10;               // 最多嗶 10 聲
        }
        sprintf(line0, "BEEP %u", arg);
        sprintf(line1, "beep x %u", arg);
    } else {
        sprintf(line0, "MSG %u", arg);
        if (arg <= 7) {
            sprintf(line1, "%s", msgs[arg]);
        } else {
            sprintf(line1, "NO MESSAGE");
        }
    }

    lcdLine(0, line0);
    lcdLine(1, line1);
    printf("  -> %s : %s\r\n", line0, line1);

    // 4. 聲音：beep 指令嗶 N 聲，其他指令放「正確」的音效
    INTCONbits.GIE = 0;
    if (op == 6 && arg > 0) {
        for (k = 0; k < arg; k++) {
            sndBeep[k * 2] = 150;
            sndBeep[k * 2 + 1] = 150;
        }
        sndBeep[arg * 2] = 0;
        playSound(sndBeep);
    } else if (op != 6) {
        playSound(SND_OK);
    }
    INTCONbits.GIE = 1;
}

void main(void) {
    unsigned int lastBit = 0, lastLcd = 0;
    unsigned char k, v;

    OSCCON = 0x70;                  // 8 MHz
    ADCON1 = 0x0D;                  // AN0、AN1 類比，其他數位
    ADCON2 = 0x91;
    LATD = 0; TRISD = 0x00;         // RD0..RD3 = 4 顆 LED，RD4/RD5 = 有孔指示燈
    LATA = 0; TRISA = 0xC3;         // RA0、RA1 = 感測器，RA2..RA5 = LCD D4..D7
    LATE = 0; TRISE = 0x00;         // RE0 = LCD RS，RE1 = LCD E
    TRISB = 0xFF; INTCON2bits.RBPU = 0;
    LATCbits.LATC1 = 0;             // 伺服馬達訊號
    LATCbits.LATC2 = 0;             // 蜂鳴器
    TRISC = 0xF9;                   // RC1、RC2 輸出；RC6/RC7 給 UART
    TXSTA = 0x24; RCSTA = 0x80;
#if BAUD == 57600
    BAUDCONbits.BRG16 = 1; SPBRG = 34;
#else
    BAUDCONbits.BRG16 = 0; SPBRG = 51;
#endif

    // Timer2：8 MHz/4 = 2 MHz，前除 4、PR2 = 124、後除 4 → 1 kHz，每 1 ms 中斷一次
    PR2 = 124;
    T2CON = 0x1D;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;

    lcdInit();
    LATCbits.LATC2 = 1; __delay_ms(100); LATCbits.LATC2 = 0;   // 開機嗶一聲
    lcdLine(0, "LCD INIT OK");
    lcdLine(1, "12-BIT TAPE CPU");
    __delay_ms(1500);

    lcdLine(0, "PUT PAPER UNDER");
    for (k = 3; k > 0; k--) {
        char buf[17];
        sprintf(buf, "SENSORS ...  %u", k);
        lcdLine(1, buf);
        LATDbits.LATD4 = 1; LATDbits.LATD5 = 1; __delay_ms(500);
        LATDbits.LATD4 = 0; LATDbits.LATD5 = 0; __delay_ms(500);
    }
    printf("\r\n--- 12-bit tape CPU ---  enter %u%%  leave %u%%  in %u ms  out %u ms\r\n",
           ENTER_PCT, LEAVE_PCT, IN_MS, OUT_MS);
    measurePaper();
    nbits = 0;
    showBits();

    while (1) {
        // 按鈕：重新量紙，清掉讀到一半的指令
        if (!PORTBbits.RB0 || !PORTBbits.RB2) {
            __delay_ms(30);
            while (!PORTBbits.RB0 || !PORTBbits.RB2) { }
            printf("\r\n(reset: re-measure paper)\r\n");
            PIE1bits.TMR2IE = 0;            // 先停中斷，嗶兩聲讓人知道按到了（和隊友 pic2_tape4 一樣）
            snd = 0;
            LATCbits.LATC2 = 1; __delay_ms(60); LATCbits.LATC2 = 0;
            __delay_ms(60);
            LATCbits.LATC2 = 1; __delay_ms(60); LATCbits.LATC2 = 0;
            measurePaper();
            nbits = 0;
            showingResult = 0;
            showBits();
            lastBit = get16(&ms);
        }

        // 中斷讀到的 bit
        while (qTail != qHead) {
            v = q[qTail];
            qTail = (unsigned char)((qTail + 1) & 63);
            if (nbits == 0) {
                printf("bits: ");
                showingResult = 0;          // 新的一條指令開始，蓋掉上一條的結果
            }
            bitsIn[nbits] = v;
            nbits++;
            putch(v ? '1' : '0');
            if (nbits == 3 || nbits == 11) {
                putch(' ');
            }
            lastBit = get16(&ms);
            showBits();
            if (nbits == NBITS) {
                execute();
                nbits = 0;
                showingResult = 1;
            }
        }

        // 讀到一半太久沒有新的孔：放棄這一條
        if (nbits > 0 && (unsigned int)(get16(&ms) - lastBit) >= BIT_TIMEOUT_MS) {
            printf("\r\n  -> INCOMPLETE: only %u of %u bits\r\n", nbits, NBITS);
            sprintf(line1, "only %u/%u bits", nbits, NBITS);
            lcdLine(0, "INCOMPLETE");
            lcdLine(1, line1);
            INTCONbits.GIE = 0; playSound(SND_ERR); INTCONbits.GIE = 1;
            nbits = 0;
            showingResult = 1;
        }

        // 第 2 行：還沒有結果要顯示的時候，每 200 ms 更新一次感測器電壓
        if (!showingResult && (unsigned int)(get16(&ms) - lastLcd) >= 200) {
            lastLcd = get16(&ms);
            lcdShowVolts();
        }
    }
}
