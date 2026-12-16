// 用 UART 控制打孔：在電腦的終端機輸入一串 0 和 1，按 Enter，PIC 就把它們依序打在紙帶上。輸入幾個就打幾個洞
//
// 每個數字打一個洞：
//   0 → 打在電磁鐵 0 那條軌道（RC2）
//   1 → 打在電磁鐵 1 那條軌道（RC1）
// 每個洞打 4 下，確保有刺穿。打完一個洞，馬達把紙帶捲一個洞距，再打下一個洞。
// 最後一個洞打完也會捲一個洞距，下一次從新的位置開始。
// 全部打完之後，如果最後一個洞還沒有通過偵測的位置（打孔處往後 READER_MM），會再多捲一段，讓它通過偵測器。
//
// 開機的時候終端機會先問兩件事，數字打完按 Enter；什麼都不打直接按 Enter 就用括號裡的預設值：
//   1. 洞距幾毫米（1 到 999，預設 90）
//   2. 電磁鐵一秒打幾下（1 到 10，預設 5）
// 要改設定就按 PIC 的 Reset，重新回答一次。
//
// 終端機的設定：9600 baud、8 個資料位元、沒有同位元、1 個停止位元（9600 8N1），不要流量控制。
//   Linux 可以用：picocom -b 9600 /dev/ttyUSB0
// 打錯可以按 Backspace 刪掉。輸入 0 和 1 以外的字會被忽略。一次最多 BITS_MAX 個，超過的會被忽略。
// 打孔的時候輸入的字會被丟掉，要等終端機再出現提示才能輸入下一組。
//
// 只捲紙、不打孔：先打 f，再打要捲幾毫米（最多 3 位數，1 到 999），按 Enter。
//   例如 f90 + Enter → 馬達捲 90 mm（9 公分），電磁鐵完全不動。用來把紙帶拉到想要的位置。
//
// 接線（和正式的編譯機一樣）：
//   PIC 第 17 腳（RC2）→ 電磁鐵 0 的 ULN2003 板的四個輸入（IN1–IN4 併在一起）
//   PIC 第 16 腳（RC1）→ 電磁鐵 1 的 ULN2003 板的四個輸入（IN1–IN4 併在一起）
//   RD4、RD5、RD6、RD7 → 捲收馬達的 ULN2003 板的 IN1、IN2、IN3、IN4，這塊板子的電源接 5 V
//   PIC 第 25 腳（RC6，TX）→ USB 轉 TTL 的 RXD
//   PIC 第 26 腳（RC7，RX）→ USB 轉 TTL 的 TXD
//   PIC 第 15 腳（RC0）→ 無源蜂鳴器模組的 I/O（有的寫 S 或 SIG），模組的 VCC 接 5 V、GND 接 GND
//   USB 轉 TTL、12 V、馬達板的 GND 都要和 PIC 的 GND 接在一起
//
// 音效（無源蜂鳴器模組，訊號腳接 RC0）：馬達捲紙的時候，每 0.5 秒「嘟」一聲（約 500 Hz）。打孔的時候不響。
//
// 注意：電磁鐵通電的那一瞬間不要按 Debug 的暫停，程式停住電磁鐵會一直通電，幾分鐘就燒掉。
//       要暫停或改接線之前，先把 12 V 的開關關掉。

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
#include <stdio.h>              // 用 sprintf 把設定的數字變成文字
#define _XTAL_FREQ 8000000

// ---- 要調的數字 ----
#define BITS_MAX   100          // 一次最多輸入幾個數字。只是記憶體的上限，輸入幾個就打幾個洞
#define HITS       4            // 每個洞打幾下
#define PUNCH_MS   50           // 每一下電磁鐵通電幾 ms。刺不穿就加大，不要超過 100
#define DEFAULT_MM 90           // 開機設定直接按 Enter 時的洞距（毫米）
#define DEFAULT_HZ 5            // 開機設定直接按 Enter 時，一秒打幾下
#define MAX_HZ     10           // 一秒最多可以設幾下。10 下 = 每下 100 ms，通電 50 ms 之後只剩 50 ms 讓針彈回來
#define CAL_HALFSTEPS 3649      // 校正用：馬達走 CAL_HALFSTEPS 個半步 = 紙帶走 CAL_MM 毫米
#define CAL_MM     90           //   9 公分 ÷（捲收軸直徑 32 mm × 3.1416）× 4076 = 3649
                                //   設 90 mm 量出來不是 90，就把 CAL_HALFSTEPS 改成 3649 × 90 ÷ 量到的毫米數
#define READER_MM  90           // 打孔的位置到偵測的位置有幾毫米（量的，大約 9 公分）
#define PAST_MM    10           // 最後一個洞要捲到超過偵測的位置多少毫米，確定整個洞都通過了
#define STEP_US    2000         // 每個半步等幾微秒，2000 = 每秒 500 個半步。捲 9 公分約 7.3 秒
#define REVERSE    0            // 馬達轉反了（把紙帶放出去）就改成 1
#define BUZ_OFF    1            // 蜂鳴器不響的時候 RC0 停在哪個電位。模組上的電晶體是 9012 或 8550（低電位觸發）用 1；
                                //   是 9013、8050，或模組上沒有電晶體，用 0。設錯了一樣會響，但不響的時候模組會一直通電發燙
#define BEEP_EVERY 250          // 捲紙時每走幾個半步嘟一聲（250 個半步 = 0.5 秒）
#define BEEP_LEN   40           // 每一聲嘟持續幾個半步（40 個半步 = 80 ms）

#define PROMPT "Type bits (0 or 1) + Enter to punch, or f + mm (e.g. f90) + Enter to feed only: "

// 半步的八個相位，高 4 位元對應 RD7–RD4（IN4–IN1）
unsigned char stepTable[8] = {0x10, 0x30, 0x20, 0x60, 0x40, 0xC0, 0x80, 0x90};

char bits[BITS_MAX];    // 使用者輸入的數字（0 或 1）
int count = 0;          // 已經輸入了幾個
char c;                 // 剛收到的字
int i = 0;              // 現在打第幾個洞
int hit = 0;            // 這個洞打到第幾下
int phase = 0;          // 馬達現在在第幾個相位（0–7）
int feedMode = 0;       // 1 = 打了 f，接下來輸入的是要捲幾毫米
int feedMm = 0;         // 要捲幾毫米
int digits = 0;         // 毫米已經輸入了幾位數
long feedSteps = 0;     // 要捲幾個半步（999 mm 會超過 int 的範圍，所以用 long）
long n = 0;
int holeMm = 0;         // 開機設定的洞距（毫米）
int hz = 0;             // 開機設定的一秒打幾下
int value = 0;          // 開機設定時正在輸入的數字
int done = 0;           // 1 = 開機設定的這一題按了 Enter
int offMs = 0;          // 每一下斷電之後等幾 ms
int t = 0;
long holeSteps = 0;     // 一個洞距要走幾個半步
int extraMm = 0;        // 打完之後還要多捲幾毫米，最後一個洞才會通過偵測器
char buf[48];           // sprintf 用
int beepCount = 0;      // 捲紙的時候數半步，決定什麼時候嘟一聲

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

    LATC = 0;               // 先把輸出設成 0 再改成輸出，電磁鐵才不會在開機時動一下
    LATCbits.LATC0 = BUZ_OFF;   // 蜂鳴器先停在不響的電位
    TRISC = 0xF8;           // RC2、RC1 輸出（電磁鐵），RC0 輸出（蜂鳴器）；RC7、RC6 設成 1，交給 UART 控制
    LATD = 0;
    TRISD = 0x0F;           // RD4–RD7 輸出（馬達）

    // UART：9600 baud。BRG16 = 1、BRGH = 1 時 baud = 8 MHz ÷ (4 × (SPBRG + 1))，SPBRG = 207 → 9615
    TXSTAbits.SYNC = 0;     // 非同步模式
    BAUDCONbits.BRG16 = 1;
    TXSTAbits.BRGH = 1;
    SPBRGH = 0;
    SPBRG = 207;
    RCSTAbits.SPEN = 1;     // 打開 UART 的腳
    TXSTAbits.TXEN = 1;     // 打開傳送
    RCSTAbits.CREN = 1;     // 打開接收

    UART_Write_Text("\r\nPaper tape puncher ready.\r\n");

    // ---- 開機設定 1：洞距 ----
    holeMm = 0;
    while (holeMm == 0) {                       // 輸入不合理就再問一次
        UART_Write_Text("Hole spacing in mm (1-999, Enter = 90): ");
        value = 0;
        digits = 0;
        done = 0;
        while (done == 0) {
            if (RCSTAbits.OERR == 1) {
                RCSTAbits.CREN = 0;
                RCSTAbits.CREN = 1;
            }
            if (PIR1bits.RCIF == 1) {
                c = RCREG;
                if (c >= '0' && c <= '9' && digits < 3) {
                    value = value * 10 + (c - '0');
                    digits++;
                    UART_Write(c);
                } else if ((c == 8 || c == 127) && digits > 0) {
                    value = value / 10;
                    digits--;
                    UART_Write_Text("\b \b");
                } else if (c == '\r' || c == '\n') {
                    done = 1;
                }
            }
        }
        UART_Write_Text("\r\n");
        if (digits == 0) {
            holeMm = DEFAULT_MM;                // 直接按 Enter：用預設值
        } else if (value >= 1) {
            holeMm = value;
        } else {
            UART_Write_Text("Must be 1 to 999.\r\n");
        }
        __delay_ms(20);                         // 終端機的 Enter 可能是 \r\n 兩個字，把後面那個丟掉
        while (PIR1bits.RCIF == 1) {
            c = RCREG;
        }
    }

    // ---- 開機設定 2：一秒打幾下 ----
    hz = 0;
    while (hz == 0) {
        UART_Write_Text("Hits per second (1-10, Enter = 5): ");
        value = 0;
        digits = 0;
        done = 0;
        while (done == 0) {
            if (RCSTAbits.OERR == 1) {
                RCSTAbits.CREN = 0;
                RCSTAbits.CREN = 1;
            }
            if (PIR1bits.RCIF == 1) {
                c = RCREG;
                if (c >= '0' && c <= '9' && digits < 2) {
                    value = value * 10 + (c - '0');
                    digits++;
                    UART_Write(c);
                } else if ((c == 8 || c == 127) && digits > 0) {
                    value = value / 10;
                    digits--;
                    UART_Write_Text("\b \b");
                } else if (c == '\r' || c == '\n') {
                    done = 1;
                }
            }
        }
        UART_Write_Text("\r\n");
        if (digits == 0) {
            hz = DEFAULT_HZ;
        } else if (value >= 1 && value <= MAX_HZ) {
            hz = value;
        } else {
            UART_Write_Text("Must be 1 to 10.\r\n");
        }
        __delay_ms(20);
        while (PIR1bits.RCIF == 1) {
            c = RCREG;
        }
    }

    // 把設定換算成程式要用的數字
    holeSteps = (long)holeMm * CAL_HALFSTEPS / CAL_MM;
    offMs = 1000 / hz - PUNCH_MS;               // 每一下 = 通電 PUNCH_MS + 斷電 offMs
    sprintf(buf, "Spacing %d mm, %d hits per second.\r\n\r\n", holeMm, hz);
    UART_Write_Text(buf);
    UART_Write_Text(PROMPT);

    while (1) {
        if (RCSTAbits.OERR == 1) {          // 接收緩衝區滿了（字來得太快），重新打開接收才能繼續收
            RCSTAbits.CREN = 0;
            RCSTAbits.CREN = 1;
        }
        if (PIR1bits.RCIF == 1) {           // 收到一個字
            c = RCREG;

            if (feedMode == 0 && count == 0 && (c == 'f' || c == 'F')) {
                // ---- 一開始就打 f：改成輸入要捲幾毫米 ----
                feedMode = 1;
                feedMm = 0;
                digits = 0;
                UART_Write('f');
            } else if (feedMode == 1) {
                if (c >= '0' && c <= '9' && digits < 3) {
                    feedMm = feedMm * 10 + (c - '0');
                    digits++;
                    UART_Write(c);
                } else if (c == 8 || c == 127) {
                    if (digits > 0) {
                        digits--;                   // 刪掉最後一位數
                        feedMm = feedMm / 10;
                    } else {
                        feedMode = 0;               // 連 f 也刪掉，回到輸入 0 和 1
                    }
                    UART_Write_Text("\b \b");
                } else if ((c == '\r' || c == '\n') && feedMm > 0) {
                    // ---- 按了 Enter：只捲紙，電磁鐵不動 ----
                    UART_Write_Text(" mm\r\nfeeding... ");
                    feedSteps = (long)feedMm * CAL_HALFSTEPS / CAL_MM;
                    beepCount = 0;
                    for (n = 0; n < feedSteps; n++) {
                        if (REVERSE == 0) {
                            phase = (phase + 1) % 8;
                        } else {
                            phase = (phase + 7) % 8;
                        }
                        LATD = stepTable[phase];
                        if (beepCount < BEEP_LEN) {
                            LATC ^= 0x01;           // 蜂鳴器腳反相兩次 = 一個週期，約 500 Hz
                            __delay_us(STEP_US / 2);
                            LATC ^= 0x01;
                            __delay_us(STEP_US / 2);
                        } else {
                            __delay_us(STEP_US);
                        }
                        beepCount++;
                        if (beepCount >= BEEP_EVERY) {
                            beepCount = 0;
                        }
                    }
                    __delay_ms(20);                 // 等馬達停穩
                    LATD = 0;                       // 線圈斷電
                    UART_Write_Text("done\r\n\r\n");
                    feedMode = 0;
                    feedMm = 0;
                    digits = 0;

                    // 捲紙的時候使用者打的字全部丟掉
                    if (RCSTAbits.OERR == 1) {
                        RCSTAbits.CREN = 0;
                        RCSTAbits.CREN = 1;
                    }
                    while (PIR1bits.RCIF == 1) {
                        c = RCREG;
                    }
                    UART_Write_Text(PROMPT);
                }
            } else if ((c == '0' || c == '1') && count < BITS_MAX) {
                bits[count] = c - '0';
                count++;
                UART_Write(c);              // 回顯，讓使用者看到自己打了什麼
            } else if ((c == 8 || c == 127) && count > 0) {
                count--;                    // Backspace：刪掉最後一個
                UART_Write_Text("\b \b");
            } else if ((c == '\r' || c == '\n') && count > 0) {
                // ---- 按了 Enter：開始打孔 ----
                UART_Write_Text("\r\n");
                for (i = 0; i < count; i++) {
                    sprintf(buf, "Hole %d/%d = %d: punching... ", i + 1, count, bits[i]);
                    UART_Write_Text(buf);

                    // 打 4 下
                    for (hit = 0; hit < HITS; hit++) {
                        if (bits[i] == 0) {
                            LATCbits.LATC2 = 1;     // 0 → 電磁鐵 0 通電
                        } else {
                            LATCbits.LATC1 = 1;     // 1 → 電磁鐵 1 通電
                        }
                        __delay_ms(PUNCH_MS);
                        LATCbits.LATC2 = 0;         // 斷電，彈簧把針拉回來
                        LATCbits.LATC1 = 0;
                        for (t = 0; t < offMs; t++) {
                            __delay_ms(1);          // __delay_ms 只能放固定的數字，所以用迴圈一次等 1 ms
                        }
                    }

                    // 捲一個洞距
                    UART_Write_Text("feeding... ");
                    beepCount = 0;
                    for (n = 0; n < holeSteps; n++) {
                        if (REVERSE == 0) {
                            phase = (phase + 1) % 8;
                        } else {
                            phase = (phase + 7) % 8;    // 加 7 再取餘數 = 往回一個相位
                        }
                        LATD = stepTable[phase];
                        if (beepCount < BEEP_LEN) {
                            LATC ^= 0x01;           // 蜂鳴器腳反相兩次 = 一個週期，約 500 Hz
                            __delay_us(STEP_US / 2);
                            LATC ^= 0x01;
                            __delay_us(STEP_US / 2);
                        } else {
                            __delay_us(STEP_US);
                        }
                        beepCount++;
                        if (beepCount >= BEEP_EVERY) {
                            beepCount = 0;
                        }
                    }
                    __delay_ms(20);                 // 等馬達停穩
                    LATD = 0;                       // 線圈斷電，馬達才不會發燙
                    UART_Write_Text("done\r\n");
                }

                // 最後一個洞現在離打孔處 holeMm 毫米，還沒超過偵測的位置就再多捲一段
                extraMm = READER_MM + PAST_MM - holeMm;
                if (extraMm > 0) {
                    UART_Write_Text("Feeding the last hole past the reader... ");
                    feedSteps = (long)extraMm * CAL_HALFSTEPS / CAL_MM;
                    beepCount = 0;
                    for (n = 0; n < feedSteps; n++) {
                        if (REVERSE == 0) {
                            phase = (phase + 1) % 8;
                        } else {
                            phase = (phase + 7) % 8;
                        }
                        LATD = stepTable[phase];
                        if (beepCount < BEEP_LEN) {
                            LATC ^= 0x01;           // 蜂鳴器腳反相兩次 = 一個週期，約 500 Hz
                            __delay_us(STEP_US / 2);
                            LATC ^= 0x01;
                            __delay_us(STEP_US / 2);
                        } else {
                            __delay_us(STEP_US);
                        }
                        beepCount++;
                        if (beepCount >= BEEP_EVERY) {
                            beepCount = 0;
                        }
                    }
                    __delay_ms(20);
                    LATD = 0;
                    UART_Write_Text("done\r\n");
                }
                UART_Write_Text("All done.\r\n\r\n");
                count = 0;

                // 打孔的時候使用者打的字全部丟掉
                if (RCSTAbits.OERR == 1) {
                    RCSTAbits.CREN = 0;
                    RCSTAbits.CREN = 1;
                }
                while (PIR1bits.RCIF == 1) {
                    c = RCREG;
                }
                UART_Write_Text(PROMPT);
            }
        }
    }
}
