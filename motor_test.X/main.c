// 捲收馬達測試（接馬達和一顆按鈕，不用 LED）
//
// 按一下按鈕：捲收馬達走 10 格，每走完一格停一下（正式的編譯機是在這個空檔打洞）。
// 按住不放不會一直走，要放開再按才會走下一輪。
// 用來確認三件事：
//   1. 馬達會不會轉、有沒有力把紙帶拉過來
//   2. 轉的方向對不對（要把紙帶收到紙管上，不是放出去）
//   3. 一格走多遠：在紙帶上畫一條線，按一下，量線移動了幾 mm，應該是 55 mm（10 格 × 5.5 mm）
//
// 接線（和正式的編譯機一樣）：
//   RD4、RD5、RD6、RD7 → 馬達的 ULN2003 板的 IN1、IN2、IN3、IN4
//   ULN2003 板的電源接 5 V 和 GND，GND 要和 PIC 的 GND 接在一起
//   按鈕：一腳接 RB2（或 RB0，兩支腳都可以），另一腳接 GND。不用外接電阻，程式會打開 PIC 內建的上拉電阻
//
// ULN2003 板上有四顆 LED，馬達在走的時候會輪流亮；停下來的時候全部熄掉（線圈斷電，馬達才不會發燙）。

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
#define HALFSTEPS_PER_CELL 223  // 一格走幾個半步。量出來不是 55 mm 就改這個，改好的數字抄到正式韌體 board.h 的 FEED_HALFSTEPS_PER_CELL
#define CELLS    10             // 按一下走幾格
#define STEP_US  1200           // 每個半步等幾微秒，數字越小捲得越快。1200 大約是每秒 800 個半步
                                //   馬達只抖不轉、或是有時候少走，代表太快了，加大（1500、2000）
                                //   想再快可以試 1000，這顆馬達在 5 V 下差不多就是極限
                                //   正式韌體目前是 2000（每秒 500 個半步）
#define PAUSE_MS 200            // 每走完一格停多久
#define REVERSE  0              // 馬達轉反了（把紙帶放出去）就改成 1，正式韌體的 FEED_REVERSE 也要跟著改成 1

// 半步的八個相位，高 4 位元對應 RD7–RD4（IN4–IN1）
unsigned char stepTable[8] = {0x10, 0x30, 0x20, 0x60, 0x40, 0xC0, 0x80, 0x90};

int buttonPressed = 0;  // 1 = 這一次按下去已經走過了，要放開才能再走
int phase = 0;          // 現在在第幾個相位（0–7）
int cell = 0;
int step = 0;

void main(void) {
    OSCCON = 0x70;          // 內建振盪器 8 MHz
    ADCON1 = 0x0F;          // 全部的腳都當數位腳

    LATD = 0;               // 先把輸出設成 0 再改成輸出
    TRISD = 0x0F;           // RD4–RD7 輸出（馬達），其他輸入
    TRISB = 0xFF;           // PORTB 輸入
    INTCON2bits.RBPU = 0;   // 打開 PORTB 內建的上拉電阻，按鈕沒按的時候讀到 1

    while (1) {
        if (PORTBbits.RB0 == 1 && PORTBbits.RB2 == 1) {
            buttonPressed = 0;              // 按鈕放開了
        } else if (buttonPressed == 0) {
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
                __delay_ms(20);             // 等馬達停穩
                LATD = 0;                   // 線圈斷電，減速齒輪會把紙帶卡住不會倒退
                __delay_ms(PAUSE_MS);
            }
            buttonPressed = 1;
        }
        __delay_ms(10);                     // 按鈕去彈跳
    }
}
