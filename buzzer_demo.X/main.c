// 蜂鳴器聲音試聽：10 種「嗶」的節奏，挑一種當捲紙時的音效
//
// 用法（終端機 9600 8N1，和 uart_punch 一樣）：
//   打 1 到 9 或 0：播放那一種聲音 3 秒，終端機會印出它的名字
//   按按鈕（RB2 或 RB0）：播放下一種，第 10 種之後回到第 1 種
//   打 m：切換「播放時馬達要不要一起轉」，聽聽看蓋在馬達聲裡面的效果（預設不轉，免得浪費紙帶）
//
// 有源蜂鳴器只有一個音高，所以這 10 種差在節奏：響多久、停多久、響幾下。
// 挑好之後告訴寫 uart_punch 的人號碼，就會把捲紙時的音效改成那一種。
//
// 接線（和 uart_punch 一樣）：
//   PIC 第 15 腳（RC0）→ 電阻（100 到 270 Ω）→ 蜂鳴器長腳（＋），蜂鳴器短腳（−）接 GND
//   PIC 第 25 腳（RC6，TX）→ USB 轉 TTL 的 RXD；第 26 腳（RC7，RX）→ USB 轉 TTL 的 TXD
//   按鈕：一腳接 RB2（第 35 腳）或 RB0（第 33 腳），另一腳接 GND（用內建上拉電阻）
//   捲收馬達（只有打 m 之後才會轉）：RD4–RD7 → 馬達 ULN2003 板的 IN1–IN4

#pragma config OSC = INTIO67    // 內建振盪器，不用石英
#pragma config FCMEN = OFF
#pragma config IESO = ON
#pragma config PWRT = OFF
#pragma config BOREN = SBORDIS
#pragma config BORV = 3         // 這幾個設定和課堂 lab 的一樣（lab 的設定在這塊板子上可以 Debug）
#pragma config WDT = OFF
#pragma config CCP2MX = PORTC
#pragma config PBADEN = OFF     // PORTB 一開機就是數位腳
#pragma config LPT1OSC = OFF
#pragma config MCLRE = ON
#pragma config STVREN = ON
#pragma config LVP = OFF
#pragma config XINST = OFF

#include <xc.h>
#define _XTAL_FREQ 8000000

// ---- 要調的數字 ----
#define PLAY_MS    3000         // 每種聲音播多久
#define BUZ_ACTIVE 1            // 1 = 有源蜂鳴器（通電就響，我們用的是這種）；0 = 無源蜂鳴器（程式發 2 kHz）
#define REVERSE    0            // 馬達方向，和 uart_punch 一樣

// 10 種聲音。每一行是「響幾 ms、停幾 ms、響幾 ms、停幾 ms…」，0 代表結束，然後從頭重複
const int pattern[10][12] = {
    {80, 420, 0},                               // 1 單嗶：每 0.5 秒嗶一聲（uart_punch 現在用的）
    {60, 60, 60, 320, 0},                       // 2 雙嗶：嗶嗶、停
    {150, 150, 0},                              // 3 倒車雷達：嗶、嗶、嗶，平均的節奏
    {60, 60, 0},                                // 4 急促警報：很快的嗶嗶嗶
    {250, 100, 60, 390, 0},                     // 5 長短：嗶——嗶、停
    {15, 235, 0},                               // 6 滴答：很短的「滴」，像時鐘
    {50, 100, 50, 800, 0},                      // 7 心跳：咚咚、停
    {40, 40, 40, 40, 40, 340, 0},               // 8 三連發：嗶嗶嗶、停
    {80, 600, 80, 400, 80, 250, 80, 150, 80, 80, 0},    // 9 加速：越嗶越快，再重來
    {1000, 0}                                   // 0 一直響：整段都在響
};

const char *names[10] = {
    "1 single beep every 0.5 s (now)",
    "2 double beep",
    "3 reversing truck",
    "4 fast alarm",
    "5 long + short",
    "6 clock tick",
    "7 heartbeat",
    "8 triple beep",
    "9 speeding up",
    "0 continuous"
};

// 半步的八個相位，高 4 位元對應 RD7–RD4（IN4–IN1）
unsigned char stepTable[8] = {0x10, 0x30, 0x20, 0x60, 0x40, 0xC0, 0x80, 0x90};

char c;
int sel = 0;            // 要播第幾種（0–9，對應名字裡的 1–9、0）
int play = 0;           // 1 = 要播放
int motorOn = 0;        // 1 = 播放時馬達一起轉
int buttonPressed = 0;  // 1 = 這一次按下去已經播過了，要放開才算下一次
int idx = 0;            // 現在在 pattern 的第幾格
int left = 0;           // 這一格還剩幾 ms
int t = 0;
int k = 0;
int phase = 0;

void UART_Write(char data) {
    while (TXSTAbits.TRMT == 0);    // 等上一個字送完
    TXREG = data;
}

void UART_Write_Text(const char *text) {
    while (*text != 0) {
        UART_Write(*text);
        text++;
    }
}

void main(void) {
    OSCCON = 0x70;          // 內建振盪器 8 MHz
    ADCON1 = 0x0F;          // 全部的腳都當數位腳

    LATC = 0;               // 電磁鐵（RC1、RC2）和蜂鳴器（RC0）都先關
    TRISC = 0xF8;           // RC0–RC2 輸出；RC7、RC6 交給 UART
    LATD = 0;
    TRISD = 0x0F;           // RD4–RD7 輸出（馬達）
    TRISB = 0xFF;
    INTCON2bits.RBPU = 0;   // 打開 PORTB 內建的上拉電阻，按鈕沒按的時候讀到 1

    // UART：9600 baud（BRG16 = 1、BRGH = 1，SPBRG = 207）
    TXSTAbits.SYNC = 0;
    BAUDCONbits.BRG16 = 1;
    TXSTAbits.BRGH = 1;
    SPBRGH = 0;
    SPBRG = 207;
    RCSTAbits.SPEN = 1;
    TXSTAbits.TXEN = 1;
    RCSTAbits.CREN = 1;

    UART_Write_Text("\r\nBuzzer demo. Type 1-9 or 0 to play a sound, press the button for the next one,\r\n");
    UART_Write_Text("m = motor on/off while playing (now: off).\r\n");

    while (1) {
        // ---- 終端機 ----
        if (RCSTAbits.OERR == 1) {
            RCSTAbits.CREN = 0;
            RCSTAbits.CREN = 1;
        }
        if (PIR1bits.RCIF == 1) {
            c = RCREG;
            if (c >= '1' && c <= '9') {
                sel = c - '1';
                play = 1;
            } else if (c == '0') {
                sel = 9;
                play = 1;
            } else if (c == 'm' || c == 'M') {
                if (motorOn == 0) {
                    motorOn = 1;
                    UART_Write_Text("Motor: on while playing\r\n");
                } else {
                    motorOn = 0;
                    UART_Write_Text("Motor: off\r\n");
                }
            }
        }

        // ---- 按鈕：播放下一種 ----
        if (PORTBbits.RB0 == 1 && PORTBbits.RB2 == 1) {
            buttonPressed = 0;
        } else if (buttonPressed == 0) {
            buttonPressed = 1;
            sel++;
            if (sel >= 10) {
                sel = 0;
            }
            play = 1;
            __delay_ms(20);         // 去彈跳
        }

        // ---- 播放 ----
        if (play == 1) {
            play = 0;
            UART_Write_Text("Playing ");
            UART_Write_Text(names[sel]);
            UART_Write_Text("\r\n");

            idx = 0;
            left = pattern[sel][0];
            for (t = 0; t < PLAY_MS; t += 2) {      // 每圈 2 ms，剛好是馬達的一個半步
                if (motorOn == 1) {
                    if (REVERSE == 0) {
                        phase = (phase + 1) % 8;
                    } else {
                        phase = (phase + 7) % 8;
                    }
                    LATD = stepTable[phase];
                }
                if (idx % 2 == 0 && BUZ_ACTIVE == 1) {
                    LATCbits.LATC0 = 1;             // 偶數格是「響」：有源蜂鳴器通電就響
                    __delay_us(2000);
                } else if (idx % 2 == 0) {
                    for (k = 0; k < 8; k++) {       // 無源蜂鳴器：2 ms 裡反相 8 次 = 2 kHz
                        LATC ^= 0x01;
                        __delay_us(250);
                    }
                } else {
                    LATCbits.LATC0 = 0;             // 奇數格是「停」
                    __delay_us(2000);
                }
                left -= 2;
                if (left <= 0) {                    // 這一格用完，換下一格
                    idx++;
                    if (pattern[sel][idx] == 0) {   // 到結尾就從頭重複
                        idx = 0;
                    }
                    left = pattern[sel][idx];
                }
            }
            LATCbits.LATC0 = 0;     // 播完，蜂鳴器斷電
            LATD = 0;               // 馬達線圈斷電

            // 播放的時候打的字丟掉
            while (PIR1bits.RCIF == 1) {
                c = RCREG;
            }
        }
        __delay_ms(10);
    }
}
