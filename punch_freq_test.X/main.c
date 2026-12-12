// 電磁鐵打孔頻率測試
//
// 用來找出「電磁鐵最快可以多久打一次」。
// 每按一下按鈕，電磁鐵連打 20 下；每按一次，打的間隔就縮短一級：
//
//   第幾次按      1    2    3    4    5    6    7    8    9   10   11
//   間隔（ms）  500  400  300  250  200  160  130  110   90   80   70
//   每秒幾下      2  2.5  3.3    4    5  6.3  7.7  9.1   11 12.5 14.3
//
// 「間隔」是從這一下開始通電，到下一下開始通電的時間。每一下通電 50 ms，剩下的時間斷電讓針彈回來。
// 按到第 11 次之後，再按都是最快的那一級。要從頭來，按 Reset 或重新燒錄。
//
// 怎麼判斷：連打的時候用手把紙帶等速往前拉，打完數孔。
//   20 個孔都分開、都打穿 → 這個間隔可以用。
//   孔少於 20 個、有的沒打穿、或聽起來變成連續的嗡嗡聲 → 針來不及彈回去，這個間隔太短。
//
// 接線和 punch_test 一樣：
//   PIC 第 17 腳（RC2）→ 電磁鐵 0 的驅動板的 IN1–IN4（併在一起）
//   PIC 第 16 腳（RC1）→ 電磁鐵 1 的驅動板的 IN1–IN4（併在一起）
//   按鈕：一腳接 RB2（第 35 腳）或 RB0（第 33 腳），另一腳接 GND
//   12 V 的 GND 要和 PIC 的 GND 接在一起
//
// 注意：
//   1. 連打的時候不要按 Debug 的暫停。程式停在通電的那一刻，電磁鐵會一直通電，幾分鐘就燒掉。
//   2. 越快的級數電磁鐵越燙（最快那一級有七成的時間在通電）。每按一次之後摸一下電磁鐵，
//      燙手就停下來等它涼。3D 列印的套筒大約 60 度就會變軟。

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
#define SOLENOID 0      // 要測哪一顆：0 = 電磁鐵 0（RC2，第 17 腳），1 = 電磁鐵 1（RC1，第 16 腳）
#define PUNCH_MS 50     // 每一下通電幾 ms，和 punch_test 用同一個數字
#define PUNCHES  20     // 按一次連打幾下
#define LEVELS   11     // 下面這張表有幾級

// 每一級的間隔（ms）。每一個都要比 PUNCH_MS 大
int periodTable[LEVELS] = {500, 400, 300, 250, 200, 160, 130, 110, 90, 80, 70};

int buttonPressed = 0;  // 1 = 這一次按下去已經打過了，要放開才能再打
int level = 0;          // 現在是第幾級（從 0 算起）
int offMs = 0;          // 這一級每一下斷電幾 ms
int count = 0;
int t = 0;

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
            offMs = periodTable[level] - PUNCH_MS;

            for (count = 0; count < PUNCHES; count++) {
                if (SOLENOID == 0) {
                    LATCbits.LATC2 = 1;     // 通電，針往下打
                } else {
                    LATCbits.LATC1 = 1;
                }
                __delay_ms(PUNCH_MS);
                LATC = 0;                   // 斷電，彈簧把針拉回來

                for (t = 0; t < offMs; t++) {
                    __delay_ms(1);          // __delay_ms 只能放固定的數字，所以用迴圈一次等 1 ms
                }
            }

            if (level < LEVELS - 1) {
                level++;                    // 下一次按，間隔縮短一級；到最後一級就不再縮短
            }
            buttonPressed = 1;
        }
        __delay_ms(10);                     // 按鈕去彈跳
    }
}
