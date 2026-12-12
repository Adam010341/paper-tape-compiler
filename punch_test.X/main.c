// 電磁鐵測試（兩顆）
//
// 每按一下按鈕打一顆，兩顆輪流：第 1 次按打電磁鐵 0，第 2 次按打電磁鐵 1，第 3 次又回到電磁鐵 0。
// 每次通電 50 ms。按住不放不會連打，要放開再按才會打下一次。兩顆不會同時通電。
// 重新燒錄或按 Reset 之後，一定從電磁鐵 0 開始。
//
// 接線：
//   PIC 第 17 腳（RC2）→ 電磁鐵 0 的 ULN2003 板的四個輸入（IN1–IN4 併在一起）
//   PIC 第 16 腳（RC1）→ 電磁鐵 1 的 ULN2003 板的四個輸入（IN1–IN4 併在一起）
//   按鈕：一腳接 RB2（第 35 腳）或 RB0（第 33 腳），另一腳接 GND。不用外接電阻，程式會打開 PIC 內建的上拉電阻
//   12 V 的 GND 要和 PIC 的 GND 接在一起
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

// ---- 要調的數字 ----
#define PUNCH_MS 50     // 電磁鐵通電幾 ms。刺不穿就加大；正式的韌體最多只能設到 65
#define REST_MS  200    // 斷電後等多久，讓針彈回來

int buttonPressed = 0;  // 1 = 這一次按下去已經打過了，要放開才能再打
int which = 0;          // 下一次要打哪一顆：0 = 電磁鐵 0（RC2），1 = 電磁鐵 1（RC1）

void main(void) {
    OSCCON = 0x70;          // 內建振盪器 8 MHz
    ADCON1 = 0x0F;          // 全部的腳都當數位腳

    LATC = 0;               // 先把輸出設成 0 再改成輸出，電磁鐵才不會在開機時動一下
    TRISC = 0xF9;           // RC2 和 RC1 是輸出，其他輸入
    TRISB = 0xFF;           // PORTB 輸入
    INTCON2bits.RBPU = 0;   // 打開 PORTB 內建的上拉電阻，按鈕沒按的時候讀到 1

    while (1) {
        if (PORTBbits.RB0 == 1 && PORTBbits.RB2 == 1) {
            buttonPressed = 0;              // 按鈕放開了
        } else if (buttonPressed == 0) {
            if (which == 0) {
                LATCbits.LATC2 = 1;         // 電磁鐵 0 通電，針往下打
                __delay_ms(PUNCH_MS);
                LATCbits.LATC2 = 0;         // 斷電，彈簧把針拉回來
                which = 1;                  // 下一次換電磁鐵 1
            } else {
                LATCbits.LATC1 = 1;         // 電磁鐵 1 通電
                __delay_ms(PUNCH_MS);
                LATCbits.LATC1 = 0;
                which = 0;                  // 下一次換回電磁鐵 0
            }
            __delay_ms(REST_MS);
            buttonPressed = 1;
        }
        __delay_ms(10);                     // 按鈕去彈跳
    }
}
