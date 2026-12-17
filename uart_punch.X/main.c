// 用 UART 控制打孔：在電腦的終端機輸入一串 0 和 1，按 Enter，PIC 就把它們依序打在紙帶上。輸入幾個就打幾個洞
//
// 每個數字打一個洞：
//   0 → 打在電磁鐵 0 那條軌道（RC2）
//   1 → 打在電磁鐵 1 那條軌道（RC1）
// 每個洞打幾下（開機時設定，預設 4 下），確保有刺穿。打完一個洞，馬達把紙帶捲一個洞距，再打下一個洞。
// 最後一個洞打完也會捲一個洞距，下一次從新的位置開始。
// 全部打完之後，如果最後一個洞還沒有通過偵測的位置（打孔處往後 READER_MM），會再多捲一段，讓它通過偵測器。
//
// 開機的時候終端機會先問三件事，數字打完按 Enter；什麼都不打直接按 Enter 就用括號裡的預設值：
//   1. 洞距幾毫米（1 到 999，預設 90）
//   2. 電磁鐵一秒打幾下（1 到 10，預設 5）
//   3. 每個洞打幾下（1 到 10，預設 4）
// 要改設定就按 PIC 的 Reset，重新回答一次。
//
// 終端機的設定：9600 baud、8 個資料位元、沒有同位元、1 個停止位元（9600 8N1），不要流量控制。
//   Linux 可以用：picocom -b 9600 /dev/ttyUSB0
// 打錯可以按 Backspace 刪掉。輸入 0 和 1 以外的字會被忽略。一次最多 BITS_MAX 個，超過的會被忽略。
// 打孔的時候輸入的字會被丟掉，要等終端機再出現提示才能輸入下一組。
//
// 文字指令（12 bit 指令格式，規格見 repo 最上層的 tape12_format.md）：
//   打 print 65、servo 90、led 5、add 3 5、sub 9 4、mul 7 6、beep 3、msg 0 再按 Enter，
//   編譯機會把它轉成 12 個 bit（3 bit 功能 + 8 bit 參數 + 1 bit 同位檢查）再打孔。打 help 會列出所有指令。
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
//   PIC 第 15 腳（RC0）→ 電阻 → 蜂鳴器長腳（＋），蜂鳴器短腳（−）接 GND
//     電阻用 100 到 270 Ω：100 Ω 和紙帶電腦一樣，比較大聲；不要再小，PIC 一支腳最多只能給 25 mA
//     還想更大聲可以加 NPN 電晶體：RC0 → 1 kΩ → B，E 接 GND，C 接蜂鳴器短腳，蜂鳴器長腳接 5 V
//   PIC 第 18 腳（RC3，SCL）→ LCD 的 I2C 轉接板的 SCL；第 23 腳（RC4，SDA）→ 轉接板的 SDA；轉接板 VCC 接 5 V、GND 接 GND
//   按鈕：一腳接 RB2（第 35 腳）或 RB0（第 33 腳），另一腳接 GND。按一下 = 程式從頭開始，重新問洞距、一秒打幾下、每個洞打幾下
//   USB 轉 TTL、12 V、馬達板的 GND 都要和 PIC 的 GND 接在一起
//
// 音效（兩腳有源蜂鳴器，接 RC0，和紙帶電腦用的同一種）：馬達捲紙的時候，每 0.5 秒「嗶」一聲。打孔的時候不響。
//
// LCD（1602 加 I2C 轉接板）：顯示開機設定、輸入的 bit、現在打到第幾個洞、在打孔還是捲紙、完成。
//   LCD 沒接或位址不對，終端機會印出提示，打孔和捲紙照常運作。
//   LCD 只在動作和動作之間更新，捲紙的時候不送資料，所以不會影響馬達的速度。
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
#pragma config MCLRE = OFF     // 和隊友 pic2_tape4 一樣：MCLR 腳不當重置腳，燒錄後不用 Debug 也會自己開始跑
#pragma config STVREN = ON
#pragma config LVP = OFF
#pragma config XINST = OFF

#include <xc.h>
#include <stdio.h>              // 用 sprintf 把設定的數字變成文字
#include <string.h>             // 用 strcmp 比對指令名稱
#define _XTAL_FREQ 8000000

// ---- 要調的數字 ----
#define BITS_MAX   100          // 一次最多輸入幾個數字。只是記憶體的上限，輸入幾個就打幾個洞
#define DEFAULT_HITS 4          // 開機設定直接按 Enter 時，每個洞打幾下
#define MAX_HITS   10           // 每個洞最多可以設打幾下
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
#define BUZ_ACTIVE 1            // 1 = 有源蜂鳴器（通電就自己響，程式只要把腳拉高，我們用的是這種）；0 = 無源蜂鳴器（程式發 2 kHz）
                                //   分辨方法：接 5 V 一直通電，會一直「嗶——」的是有源，只「喀」一聲的是無源
#define BUZ_OFF    0            // 蜂鳴器不響的時候 RC0 停在低電位，蜂鳴器才不會一直通電（兩腳蜂鳴器串電阻的接法用 0）
#define BEEP_EVERY 250          // 捲紙時每走幾個半步嘟一聲（250 個半步 = 0.5 秒）
#define BEEP_LEN   40           // 每一聲嘟持續幾個半步（40 個半步 = 80 ms）
#define BEEP_HALF_US 250        // 嘟聲的半個週期幾微秒：250 = 2 kHz，200 = 2.5 kHz。蜂鳴器在 2–2.7 kHz 最大聲
                                //   STEP_US ÷ BEEP_HALF_US 要是偶數（2000 ÷ 250 = 8），嘟完腳才會回到低電位
// LCD 轉接板的 I2C 位址：晶片印 PCF8574T 是 0x27，印 PCF8574AT 是 0x3F。開機時兩個都試，用回應的那一個

#define PROMPT "Type a command (e.g. add 3 5, help), raw bits (0/1), or f + mm, then Enter: "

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
int hits = 0;           // 開機設定的每個洞打幾下
int value = 0;          // 開機設定時正在輸入的數字
int done = 0;           // 1 = 開機設定的這一題按了 Enter
int offMs = 0;          // 每一下斷電之後等幾 ms
int t = 0;
long holeSteps = 0;     // 一個洞距要走幾個半步
int extraMm = 0;        // 打完之後還要多捲幾毫米，最後一個洞才會通過偵測器
char buf[48];           // sprintf 用
int beepCount = 0;      // 捲紙的時候數半步，決定什麼時候嘟一聲
unsigned char lcdAddr = 0x27;  // 開機時找到的 LCD 位址
int lcdOk = 1;          // 0 = I2C 一直沒有完成（SDA、SCL 沒接好），之後就不再送資料給 LCD
unsigned int waitCount = 0;
char lcdBuf[24];        // LCD 一行 16 個字（留長一點，sprintf 超過 16 個字也不會寫出界，LCD_Line 只顯示前 16 個）
int k = 0;
int cmdMode = 0;        // 1 = 正在輸入文字指令（第一個字是英文字母）
char lineBuf[24];       // 輸入中的文字指令
int lineLen = 0;
int doPunch = 0;        // 1 = bits[] 準備好了，開始打孔
char word[8];           // 指令名稱
int num[2];             // 指令後面的數字
int nNum = 0;           // 指令後面有幾個數字
int negative = 0;       // 1 = 有負數（所有指令都不接受負數）
int op = 0;             // 3 bit 功能碼
int arg = 0;            // 8 bit 參數
int parity = 0;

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

// ---- I2C（PIC 的 MSSP 模組，RC3 = SCL、RC4 = SDA）----
void I2C_Wait(void) {
    waitCount = 0;
    while ((SSPCON2 & 0x1F) != 0 || SSPSTATbits.R_W == 1) {    // 上一個動作還沒做完
        waitCount++;
        if (waitCount > 5000) {             // 等太久：線沒接好，放棄 LCD，打孔照常
            lcdOk = 0;
            return;
        }
    }
}

void I2C_Start(void) {
    I2C_Wait();
    SSPCON2bits.SEN = 1;
}

void I2C_Stop(void) {
    I2C_Wait();
    SSPCON2bits.PEN = 1;
}

void I2C_Write(unsigned char data) {
    I2C_Wait();
    SSPBUF = data;
}

// ---- LCD（透過 PCF8574 轉接板）----
// PCF8574 的 8 支腳：P7–P4 = LCD 的 D7–D4，P3 = 背光，P2 = E，P1 = RW，P0 = RS
// nib 的高 4 位元是要送的資料；rs = 0 送指令，1 送字
void LCD_Nibble(unsigned char nib, unsigned char rs) {
    unsigned char out;
    if (lcdOk == 0) {
        return;
    }
    out = (nib & 0xF0) | 0x08 | rs;     // 0x08 = 背光開
    I2C_Start();
    I2C_Write(lcdAddr << 1);            // 位址加上「寫」
    I2C_Write(out);                     // 先放好 RS 和資料，E = 0
    I2C_Write(out | 0x04);              // E = 1
    I2C_Write(out);                     // E = 0，LCD 在這一刻把資料讀進去
    I2C_Stop();
}

void LCD_Byte(unsigned char data, unsigned char rs) {
    LCD_Nibble(data & 0xF0, rs);        // 先送高 4 位元
    LCD_Nibble(data << 4, rs);          // 再送低 4 位元
    __delay_us(50);
}

// 在第 row 行（0 是上面，1 是下面）寫一整行，不滿 16 個字補空白，不用清畫面，不會閃
void LCD_Line(unsigned char row, const char *text) {
    if (row == 0) {
        LCD_Byte(0x80, 0);
    } else {
        LCD_Byte(0xC0, 0);
    }
    k = 0;
    while (k < 16 && text[k] != 0) {
        LCD_Byte(text[k], 1);
        k++;
    }
    while (k < 16) {
        LCD_Byte(' ', 1);
        k++;
    }
}

// 下面一行顯示已經輸入的 bit，例如「Bits:10011」，超過 11 個只顯示最後 11 個
void LCD_ShowBits(void) {
    int from = 0;
    int j = 0;
    lcdBuf[0] = 'B'; lcdBuf[1] = 'i'; lcdBuf[2] = 't'; lcdBuf[3] = 's'; lcdBuf[4] = ':';
    if (count > 11) {
        from = count - 11;
    }
    for (j = 0; from + j < count; j++) {
        lcdBuf[5 + j] = '0' + bits[from + j];
    }
    lcdBuf[5 + j] = 0;
    LCD_Line(1, lcdBuf);
}

// 印出所有文字指令
void Show_Help(void) {
    UART_Write_Text("\r\nCommands (12 bits = 3-bit function + 8-bit argument + 1 parity bit):\r\n");
    UART_Write_Text("  print N   000  show number N (0-255)\r\n");
    UART_Write_Text("  servo N   001  turn the servo to N degrees (0-180)\r\n");
    UART_Write_Text("  led N     010  4 LEDs show N in binary (0-15)\r\n");
    UART_Write_Text("  add A B   011  A+B (A, B = 0-15)\r\n");
    UART_Write_Text("  sub A B   100  A-B (A, B = 0-15)\r\n");
    UART_Write_Text("  mul A B   101  A*B (A, B = 0-15)\r\n");
    UART_Write_Text("  beep N    110  beep N times (1-10)\r\n");
    UART_Write_Text("  msg N     111  show message N (0-7)\r\n");
}

// 把 lineBuf 裡的文字指令翻成 12 個 bit 放進 bits[]，count 設成 12。
// 成功回傳 1；看不懂或數字超出範圍就印出原因，回傳 0。
int Assemble(void) {
    int p = 0;
    int w = 0;
    int v = 0;
    char ch;

    // 1. 指令名稱：開頭的英文字母，轉成小寫
    while (p < lineLen && lineBuf[p] == ' ') {
        p++;
    }
    while (p < lineLen && ((lineBuf[p] >= 'a' && lineBuf[p] <= 'z') || (lineBuf[p] >= 'A' && lineBuf[p] <= 'Z') || lineBuf[p] == '?')) {
        ch = lineBuf[p];
        if (ch >= 'A' && ch <= 'Z') {
            ch = ch + 32;
        }
        if (w < 7) {
            word[w] = ch;
            w++;
        }
        p++;
    }
    word[w] = 0;

    // 2. 後面的數字，用空白或逗號隔開
    nNum = 0;
    negative = 0;
    while (p < lineLen) {
        ch = lineBuf[p];
        if (ch == ' ' || ch == ',') {
            p++;
        } else if ((ch >= '0' && ch <= '9') || (ch == '-' && p + 1 < lineLen && lineBuf[p + 1] >= '0' && lineBuf[p + 1] <= '9')) {
            w = 0;                          // 這裡借 w 當「這個數字是負的」
            if (ch == '-') {
                w = 1;
                negative = 1;
                p++;
            }
            v = 0;
            while (p < lineLen && lineBuf[p] >= '0' && lineBuf[p] <= '9') {
                if (v < 1000) {
                    v = v * 10 + (lineBuf[p] - '0');
                }
                p++;
            }
            if (w == 1) {
                v = -v;
            }
            if (nNum < 2) {
                num[nNum] = v;
            }
            nNum++;
        } else {
            UART_Write_Text("Only numbers can follow the command.\r\n");
            return 0;
        }
    }

    // 3. 查指令，決定功能碼和參數
    if (strcmp(word, "help") == 0 || strcmp(word, "?") == 0) {
        Show_Help();
        return 0;
    } else if (strcmp(word, "print") == 0 || strcmp(word, "servo") == 0 || strcmp(word, "led") == 0
               || strcmp(word, "beep") == 0 || strcmp(word, "msg") == 0) {
        if (nNum != 1) {
            UART_Write_Text("This command needs one number, e.g. print 65\r\n");
            return 0;
        }
        arg = num[0];
        if (negative == 1) {
            UART_Write_Text("Numbers must not be negative.\r\n");
            return 0;
        }
        if (strcmp(word, "print") == 0) {
            op = 0;
            if (arg > 255) { UART_Write_Text("print: N must be 0-255\r\n"); return 0; }
        } else if (strcmp(word, "servo") == 0) {
            op = 1;
            if (arg > 180) { UART_Write_Text("servo: N must be 0-180\r\n"); return 0; }
        } else if (strcmp(word, "led") == 0) {
            op = 2;
            if (arg > 15) { UART_Write_Text("led: N must be 0-15 (4 LEDs = 4 bits)\r\n"); return 0; }
        } else if (strcmp(word, "beep") == 0) {
            op = 6;
            if (arg < 1 || arg > 10) { UART_Write_Text("beep: N must be 1-10\r\n"); return 0; }
        } else {
            op = 7;
            if (arg > 7) { UART_Write_Text("msg: N must be 0-7\r\n"); return 0; }
        }
    } else if (strcmp(word, "add") == 0 || strcmp(word, "sub") == 0 || strcmp(word, "mul") == 0) {
        if (nNum != 2) {
            UART_Write_Text("This command needs two numbers, e.g. add 3 5\r\n");
            return 0;
        }
        if (negative == 1) {
            UART_Write_Text("A and B must be 0-15 (4 bits each)\r\n");
            return 0;
        }
        if (num[0] > 15 || num[1] > 15) {
            UART_Write_Text("A and B must be 0-15 (4 bits each)\r\n");
            return 0;
        }
        if (strcmp(word, "add") == 0) {
            op = 3;
        } else if (strcmp(word, "sub") == 0) {
            op = 4;
        } else {
            op = 5;
        }
        arg = num[0] * 16 + num[1];             // A 放在前 4 bit，B 放在後 4 bit
    } else {
        UART_Write_Text("Unknown command. Type help for the list.\r\n");
        return 0;
    }

    // 4. 排成 12 個 bit：功能碼 3 bit、參數 8 bit，都是高位元在前
    bits[0] = (op >> 2) & 1;
    bits[1] = (op >> 1) & 1;
    bits[2] = op & 1;
    for (w = 0; w < 8; w++) {
        bits[3 + w] = (arg >> (7 - w)) & 1;
    }
    // 第 12 個 bit 是同位檢查：讓 12 個 bit 裡 1 的個數是偶數
    parity = 0;
    for (w = 0; w < 11; w++) {
        parity = parity ^ bits[w];
    }
    bits[11] = parity;
    count = 12;
    return 1;
}

// 按按鈕（RB0 或 RB2 接 GND）：整個程式從頭開始，重新問洞距、一秒打幾下、每個洞打幾下
void Check_Restart(void) {
    if (PORTBbits.RB0 == 0 || PORTBbits.RB2 == 0) {
        __delay_ms(20);                         // 去彈跳
        while (PORTBbits.RB0 == 0 || PORTBbits.RB2 == 0);   // 等放開
        UART_Write_Text("\r\nRestarting...\r\n");
        __delay_ms(5);                          // 等最後一個字送完
        asm("RESET");                           // PIC 的重置指令，等於按了 Reset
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
    TRISB = 0xFF;           // PORTB 輸入（按鈕）
    INTCON2bits.RBPU = 0;   // 打開 PORTB 內建的上拉電阻，按鈕沒按的時候讀到 1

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

    // I2C：100 kHz。8 MHz ÷ (4 × (SSPADD + 1)) = 100 kHz → SSPADD = 19
    SSPADD = 19;
    SSPSTAT = 0x80;         // 100 kHz 用標準速度，不用斜率控制
    SSPCON1 = 0x28;         // 打開 MSSP，I2C 主控模式（RC3、RC4 的 TRIS 已經是 1）
    SSPCON2 = 0;

    // 先找 LCD：送位址，看它有沒有回 ACK。先試 0x27（PCF8574T），沒回應再試 0x3F（PCF8574AT）
    lcdAddr = 0x27;
    I2C_Start();
    I2C_Write(lcdAddr << 1);
    I2C_Wait();
    if (lcdOk == 1 && SSPCON2bits.ACKSTAT == 1) {
        I2C_Stop();
        lcdAddr = 0x3F;
        I2C_Start();
        I2C_Write(lcdAddr << 1);
        I2C_Wait();
        if (lcdOk == 1 && SSPCON2bits.ACKSTAT == 1) {
            lcdOk = 0;                          // 兩個位址都沒有回應
        }
    }
    I2C_Stop();
    if (lcdOk == 0) {
        UART_Write_Text("LCD not found at 0x27 or 0x3F (check SDA/SCL and 5 V). Punching still works.\r\n");
    } else if (lcdAddr == 0x27) {
        UART_Write_Text("LCD found at 0x27.\r\n");
    } else {
        UART_Write_Text("LCD found at 0x3F.\r\n");
    }

    // LCD 開機：先連送三次 0x3 再送 0x2，切成四位元模式
    __delay_ms(50);
    LCD_Nibble(0x30, 0);
    __delay_ms(5);
    LCD_Nibble(0x30, 0);
    __delay_ms(1);
    LCD_Nibble(0x30, 0);
    LCD_Nibble(0x20, 0);
    LCD_Byte(0x28, 0);      // 兩行、5×8 字型
    LCD_Byte(0x0C, 0);      // 顯示開、不要游標
    LCD_Byte(0x06, 0);      // 每寫一個字游標往右
    LCD_Byte(0x01, 0);      // 清畫面
    __delay_ms(2);
    LCD_Line(0, "Tape Puncher");
    LCD_Line(1, "Set up on PC...");

    // ---- 開機設定 1：洞距 ----
    holeMm = 0;
    while (holeMm == 0) {                       // 輸入不合理就再問一次
        UART_Write_Text("Hole spacing in mm (1-999, Enter = 90): ");
        LCD_Line(0, "Hole spacing mm");
        LCD_Line(1, "Enter = 90");
        value = 0;
        digits = 0;
        done = 0;
        while (done == 0) {
            Check_Restart();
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
                    sprintf(lcdBuf, "%d mm", value);
                    LCD_Line(1, lcdBuf);
                } else if ((c == 8 || c == 127) && digits > 0) {
                    value = value / 10;
                    digits--;
                    UART_Write_Text("\b \b");
                    sprintf(lcdBuf, "%d mm", value);
                    LCD_Line(1, lcdBuf);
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
        LCD_Line(0, "Hits per second");
        LCD_Line(1, "Enter = 5");
        value = 0;
        digits = 0;
        done = 0;
        while (done == 0) {
            Check_Restart();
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
                    sprintf(lcdBuf, "%d /s", value);
                    LCD_Line(1, lcdBuf);
                } else if ((c == 8 || c == 127) && digits > 0) {
                    value = value / 10;
                    digits--;
                    UART_Write_Text("\b \b");
                    sprintf(lcdBuf, "%d /s", value);
                    LCD_Line(1, lcdBuf);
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

    // ---- 開機設定 3：每個洞打幾下 ----
    hits = 0;
    while (hits == 0) {
        UART_Write_Text("Hits per hole (1-10, Enter = 4): ");
        LCD_Line(0, "Hits per hole");
        LCD_Line(1, "Enter = 4");
        value = 0;
        digits = 0;
        done = 0;
        while (done == 0) {
            Check_Restart();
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
                    sprintf(lcdBuf, "%d hits", value);
                    LCD_Line(1, lcdBuf);
                } else if ((c == 8 || c == 127) && digits > 0) {
                    value = value / 10;
                    digits--;
                    UART_Write_Text("\b \b");
                    sprintf(lcdBuf, "%d hits", value);
                    LCD_Line(1, lcdBuf);
                } else if (c == '\r' || c == '\n') {
                    done = 1;
                }
            }
        }
        UART_Write_Text("\r\n");
        if (digits == 0) {
            hits = DEFAULT_HITS;
        } else if (value >= 1 && value <= MAX_HITS) {
            hits = value;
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
    sprintf(buf, "Spacing %d mm, %d hits per second, %d hits per hole.\r\n\r\n", holeMm, hz, hits);
    UART_Write_Text(buf);
    UART_Write_Text(PROMPT);
    sprintf(lcdBuf, "Ready %dmm %d/s", holeMm, hz);
    LCD_Line(0, lcdBuf);
    LCD_Line(1, "Type on PC");

    while (1) {
        Check_Restart();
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
                LCD_Line(1, "Feed only: mm?");
            } else if (feedMode == 1) {
                if (c >= '0' && c <= '9' && digits < 3) {
                    feedMm = feedMm * 10 + (c - '0');
                    digits++;
                    UART_Write(c);
                    sprintf(lcdBuf, "Feed only: %dmm", feedMm);
                    LCD_Line(1, lcdBuf);
                } else if (c == 8 || c == 127) {
                    if (digits > 0) {
                        digits--;                   // 刪掉最後一位數
                        feedMm = feedMm / 10;
                        sprintf(lcdBuf, "Feed only: %dmm", feedMm);
                        LCD_Line(1, lcdBuf);
                    } else {
                        feedMode = 0;               // 連 f 也刪掉，回到輸入 0 和 1
                        LCD_Line(1, "Type on PC");
                    }
                    UART_Write_Text("\b \b");
                } else if ((c == '\r' || c == '\n') && feedMm > 0) {
                    // ---- 按了 Enter：只捲紙，電磁鐵不動 ----
                    UART_Write_Text(" mm\r\nfeeding... ");
                    sprintf(lcdBuf, "Feed %d mm", feedMm);
                    LCD_Line(0, lcdBuf);
                    LCD_Line(1, "Feeding...");
                    feedSteps = (long)feedMm * CAL_HALFSTEPS / CAL_MM;
                    beepCount = 0;
                    for (n = 0; n < feedSteps; n++) {
                        if (REVERSE == 0) {
                            phase = (phase + 1) % 8;
                        } else {
                            phase = (phase + 7) % 8;
                        }
                        LATD = stepTable[phase];
                        if (beepCount < BEEP_LEN && BUZ_ACTIVE == 1) {
                            LATCbits.LATC0 = 1;     // 有源蜂鳴器：通電就自己響
                            __delay_us(STEP_US);
                        } else if (beepCount < BEEP_LEN) {
                            for (t = 0; t < STEP_US / BEEP_HALF_US; t++) {  // 無源：一個半步的時間裡反相 8 次 = 4 個週期，約 2 kHz
                                LATC ^= 0x01;
                                __delay_us(BEEP_HALF_US);
                            }
                        } else {
                            LATCbits.LATC0 = BUZ_OFF;   // 這一聲結束，蜂鳴器斷電
                            __delay_us(STEP_US);
                        }
                        beepCount++;
                        if (beepCount >= BEEP_EVERY) {
                            beepCount = 0;
                        }
                    }
                    __delay_ms(20);                 // 等馬達停穩
                    LATD = 0;                       // 線圈斷電
                    LATCbits.LATC0 = BUZ_OFF;       // 蜂鳴器也停
                    UART_Write_Text("done\r\n\r\n");
                    sprintf(lcdBuf, "Ready %dmm %d/s", holeMm, hz);
                    LCD_Line(0, lcdBuf);
                    LCD_Line(1, "Type on PC");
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
            } else if (cmdMode == 0 && count == 0 && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '?')) {
                // ---- 第一個字是英文字母：改成輸入文字指令 ----
                cmdMode = 1;
                lineBuf[0] = c;
                lineLen = 1;
                UART_Write(c);
                sprintf(lcdBuf, "Ready %dmm %d/s", holeMm, hz);
                LCD_Line(0, lcdBuf);
                lineBuf[lineLen] = 0;
                LCD_Line(1, lineBuf);
            } else if (cmdMode == 1) {
                if (c >= ' ' && c <= '~' && lineLen < 22) {
                    lineBuf[lineLen] = c;
                    lineLen++;
                    UART_Write(c);
                    lineBuf[lineLen] = 0;
                    LCD_Line(1, lineBuf);
                } else if (c == 8 || c == 127) {
                    lineLen--;
                    UART_Write_Text("\b \b");
                    lineBuf[lineLen] = 0;
                    if (lineLen == 0) {
                        cmdMode = 0;                // 整行刪光，回到一般輸入
                        LCD_Line(1, "Type on PC");
                    } else {
                        LCD_Line(1, lineBuf);
                    }
                } else if (c == '\r' || c == '\n') {
                    // ---- 按了 Enter：把文字指令翻成 12 個 bit ----
                    UART_Write_Text("\r\n");
                    cmdMode = 0;
                    lineBuf[lineLen] = 0;
                    if (Assemble() == 1) {
                        sprintf(buf, "%s -> function ", lineBuf);
                        UART_Write_Text(buf);
                        UART_Write('0' + bits[0]);
                        UART_Write('0' + bits[1]);
                        UART_Write('0' + bits[2]);
                        UART_Write_Text(", argument ");
                        for (k = 3; k < 11; k++) {
                            UART_Write('0' + bits[k]);
                        }
                        UART_Write_Text(", parity ");
                        UART_Write('0' + bits[11]);
                        UART_Write_Text("\r\n");
                        LCD_Line(0, lineBuf);       // LCD 上面顯示指令，下面顯示 12 個 bit
                        for (k = 0; k < 12; k++) {
                            lcdBuf[k] = '0' + bits[k];
                        }
                        lcdBuf[12] = 0;
                        LCD_Line(1, lcdBuf);
                        __delay_ms(1500);           // 讓大家看一下翻出來的 bit
                        doPunch = 1;
                    } else {
                        count = 0;
                        lineLen = 0;
                        UART_Write_Text("\r\n");
                        UART_Write_Text(PROMPT);
                        LCD_Line(1, "Type on PC");
                    }
                    lineLen = 0;
                }
            } else if ((c == '0' || c == '1') && count < BITS_MAX) {
                bits[count] = c - '0';
                count++;
                UART_Write(c);              // 回顯，讓使用者看到自己打了什麼
                if (count == 1) {           // 打第一個 bit 的時候，上一次的「Done」換回 Ready
                    sprintf(lcdBuf, "Ready %dmm %d/s", holeMm, hz);
                    LCD_Line(0, lcdBuf);
                }
                LCD_ShowBits();
            } else if ((c == 8 || c == 127) && count > 0) {
                count--;                    // Backspace：刪掉最後一個
                UART_Write_Text("\b \b");
                if (count == 0) {
                    LCD_Line(1, "Type on PC");
                } else {
                    LCD_ShowBits();
                }
            } else if ((c == '\r' || c == '\n') && count > 0) {
                UART_Write_Text("\r\n");
                doPunch = 1;                        // 按了 Enter：開始打孔
            }
        }

        if (doPunch == 1) {
            // ---- 打孔：bits[] 裡的 count 個 bit，一個洞一個洞打 ----
            doPunch = 0;
            for (i = 0; i < count; i++) {
                sprintf(buf, "Hole %d/%d = %d: punching... ", i + 1, count, bits[i]);
                UART_Write_Text(buf);
                sprintf(lcdBuf, "Hole %d/%d bit %d", i + 1, count, bits[i]);
                LCD_Line(0, lcdBuf);
                LCD_Line(1, "Punching...");

                // 打 hits 下（開機時設定）
                for (hit = 0; hit < hits; hit++) {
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
                LCD_Line(1, "Feeding...");
                beepCount = 0;
                for (n = 0; n < holeSteps; n++) {
                    if (REVERSE == 0) {
                        phase = (phase + 1) % 8;
                    } else {
                        phase = (phase + 7) % 8;    // 加 7 再取餘數 = 往回一個相位
                    }
                    LATD = stepTable[phase];
                    if (beepCount < BEEP_LEN && BUZ_ACTIVE == 1) {
                        LATCbits.LATC0 = 1;     // 有源蜂鳴器：通電就自己響
                        __delay_us(STEP_US);
                    } else if (beepCount < BEEP_LEN) {
                        for (t = 0; t < STEP_US / BEEP_HALF_US; t++) {  // 無源：一個半步的時間裡反相 8 次 = 4 個週期，約 2 kHz
                            LATC ^= 0x01;
                            __delay_us(BEEP_HALF_US);
                        }
                    } else {
                        LATCbits.LATC0 = BUZ_OFF;   // 這一聲結束，蜂鳴器斷電
                        __delay_us(STEP_US);
                    }
                    beepCount++;
                    if (beepCount >= BEEP_EVERY) {
                        beepCount = 0;
                    }
                }
                __delay_ms(20);                 // 等馬達停穩
                LATD = 0;                       // 線圈斷電，馬達才不會發燙
                LATCbits.LATC0 = BUZ_OFF;       // 蜂鳴器也停
                UART_Write_Text("done\r\n");
            }

            // 最後一個洞現在離打孔處 holeMm 毫米，還沒超過偵測的位置就再多捲一段
            extraMm = READER_MM + PAST_MM - holeMm;
            if (extraMm > 0) {
                UART_Write_Text("Feeding the last hole past the reader... ");
                LCD_Line(0, "Last hole");
                LCD_Line(1, "To the reader...");
                feedSteps = (long)extraMm * CAL_HALFSTEPS / CAL_MM;
                beepCount = 0;
                for (n = 0; n < feedSteps; n++) {
                    if (REVERSE == 0) {
                        phase = (phase + 1) % 8;
                    } else {
                        phase = (phase + 7) % 8;
                    }
                    LATD = stepTable[phase];
                    if (beepCount < BEEP_LEN && BUZ_ACTIVE == 1) {
                        LATCbits.LATC0 = 1;     // 有源蜂鳴器：通電就自己響
                        __delay_us(STEP_US);
                    } else if (beepCount < BEEP_LEN) {
                        for (t = 0; t < STEP_US / BEEP_HALF_US; t++) {  // 無源：一個半步的時間裡反相 8 次 = 4 個週期，約 2 kHz
                            LATC ^= 0x01;
                            __delay_us(BEEP_HALF_US);
                        }
                    } else {
                        LATCbits.LATC0 = BUZ_OFF;   // 這一聲結束，蜂鳴器斷電
                        __delay_us(STEP_US);
                    }
                    beepCount++;
                    if (beepCount >= BEEP_EVERY) {
                        beepCount = 0;
                    }
                }
                __delay_ms(20);
                LATD = 0;
                LATCbits.LATC0 = BUZ_OFF;
                UART_Write_Text("done\r\n");
            }
            UART_Write_Text("All done.\r\n\r\n");
            sprintf(lcdBuf, "Done! %d holes", count);
            LCD_Line(0, lcdBuf);
            for (k = 0; k < 16 && k < count; k++) {     // 下面一行列出剛打的 bit（最多前 16 個）
                lcdBuf[k] = '0' + bits[k];
            }
            lcdBuf[k] = 0;
            LCD_Line(1, lcdBuf);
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
