// 電磁鐵 + 捲收馬達的合併測試（只用一顆按鈕）
//
// 按一下：打一顆電磁鐵，兩顆輪流（第 1 次打電磁鐵 0，第 2 次打電磁鐵 1，第 3 次又回到電磁鐵 0）。
// 按兩下（像滑鼠連點兩下）：捲收馬達走 10 格，每走完一格停一下。
//
// 怎麼分辨按一下還是按兩下：按鈕放開之後，程式會再等 0.4 秒。
//   這 0.4 秒內又按下去 → 算按兩下，放開之後馬達開始走
//   這 0.4 秒內都沒有再按 → 算按一下，打電磁鐵
// 所以按一下之後，電磁鐵要等 0.4 秒才會打，這是正常的。
// 按住不放不會連續動作，要放開再按才算下一次。電磁鐵和馬達不會同時動。
//
// 接線（和正式的編譯機一樣）：
//   PIC 第 17 腳（RC2）→ 電磁鐵 0 的 ULN2003 板的四個輸入（IN1–IN4 併在一起）
//   PIC 第 16 腳（RC1）→ 電磁鐵 1 的 ULN2003 板的四個輸入（IN1–IN4 併在一起）
//   RD4、RD5、RD6、RD7 → 捲收馬達的 ULN2003 板的 IN1、IN2、IN3、IN4，這塊板子的電源接 5 V
//   按鈕：一腳接 RB2（第 35 腳）或 RB0（第 33 腳），另一腳接 GND。不用外接電阻，程式會打開 PIC 內建的上拉電阻
//   12 V 的 GND、馬達板的 GND 都要和 PIC 的 GND 接在一起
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
#define _XTAL_FREQ 8000000

// ---- 按鈕 ----
#define DOUBLE_MS 400           // 放開之後等多久看有沒有第二下。常常被當成按一下就加大，覺得電磁鐵反應太慢就減小

// ---- 電磁鐵 ----
#define PUNCH_MS 50             // 電磁鐵通電幾 ms。刺不穿就加大；正式的韌體最多只能設到 65
#define REST_MS  200            // 斷電後等多久，讓針彈回來

// ---- 捲收馬達 ----
#define HALFSTEPS_PER_CELL 223  // 一格走幾個半步（約 5.5 mm）
#define CELLS    10             // 按兩下走幾格
#define STEP_US  2000           // 每個半步等幾微秒，2000 = 每秒 500 個半步，和正式韌體一樣。數字越小越快
#define PAUSE_MS 200            // 每走完一格停多久
#define REVERSE  0              // 馬達轉反了（把紙帶放出去）就改成 1

// 半步的八個相位，高 4 位元對應 RD7–RD4（IN4–IN1）
unsigned char stepTable[8] = {0x10, 0x30, 0x20, 0x60, 0x40, 0xC0, 0x80, 0x90};

int clicks = 0;         // 這一次按了幾下（1 或 2）
int waitMs = 0;         // 放開之後已經等了幾 ms
int which = 0;          // 下一次要打哪一顆電磁鐵：0 = 電磁鐵 0（RC2），1 = 電磁鐵 1（RC1）
int phase = 0;          // 馬達現在在第幾個相位（0–7）
int cell = 0;
int step = 0;

void main(void) {
    OSCCON = 0x70;          // 內建振盪器 8 MHz
    ADCON1 = 0x0F;          // 全部的腳都當數位腳

    LATC = 0;               // 先把輸出設成 0 再改成輸出，電磁鐵才不會在開機時動一下
    TRISC = 0xF9;           // RC2 和 RC1 是輸出（電磁鐵），其他輸入
    LATD = 0;
    TRISD = 0x0F;           // RD4–RD7 輸出（馬達），其他輸入
    TRISB = 0xFF;           // PORTB 輸入
    INTCON2bits.RBPU = 0;   // 打開 PORTB 內建的上拉電阻，按鈕沒按的時候讀到 1

    while (1) {
        if (PORTBbits.RB0 == 0 || PORTBbits.RB2 == 0) {
            // ---- 第一下按下去了，先等它放開 ----
            __delay_ms(20);                 // 去彈跳
            while (PORTBbits.RB0 == 0 || PORTBbits.RB2 == 0) {
                __delay_ms(10);
            }
            __delay_ms(20);                 // 放開的時候也會彈跳，等它穩定

            // ---- 等 DOUBLE_MS，看有沒有第二下 ----
            clicks = 1;
            for (waitMs = 0; waitMs < DOUBLE_MS && clicks == 1; waitMs += 10) {
                if (PORTBbits.RB0 == 0 || PORTBbits.RB2 == 0) {
                    clicks = 2;
                }
                __delay_ms(10);
            }

            if (clicks == 1) {
                // ---- 按一下：打一顆電磁鐵 ----
                if (which == 0) {
                    LATCbits.LATC2 = 1;     // 電磁鐵 0 通電，針往下打
                    __delay_ms(PUNCH_MS);
                    LATCbits.LATC2 = 0;     // 斷電，彈簧把針拉回來
                    which = 1;              // 下一次換電磁鐵 1
                } else {
                    LATCbits.LATC1 = 1;     // 電磁鐵 1 通電
                    __delay_ms(PUNCH_MS);
                    LATCbits.LATC1 = 0;
                    which = 0;              // 下一次換回電磁鐵 0
                }
                __delay_ms(REST_MS);
            } else {
                // ---- 按兩下：先等第二下放開，再讓馬達走 ----
                while (PORTBbits.RB0 == 0 || PORTBbits.RB2 == 0) {
                    __delay_ms(10);
                }
                __delay_ms(20);

                for (cell = 0; cell < CELLS; cell++) {
                    // 走一格
                    for (step = 0; step < HALFSTEPS_PER_CELL; step++) {
                        if (REVERSE == 0) {
                            phase = (phase + 1) % 8;
                        } else {
                            phase = (phase + 7) % 8;    // 加 7 再取餘數 = 往回一個相位
                        }
                        LATD = stepTable[phase];
                        __delay_us(STEP_US);
                    }
                    __delay_ms(20);         // 等馬達停穩
                    LATD = 0;               // 線圈斷電，馬達才不會發燙
                    __delay_ms(PAUSE_MS);
                }
            }

            // 動作做完的時候如果按鈕還按著，等它放開，才不會被當成新的一次
            while (PORTBbits.RB0 == 0 || PORTBbits.RB2 == 0) {
                __delay_ms(10);
            }
            __delay_ms(20);
        }
        __delay_ms(10);
    }
}
