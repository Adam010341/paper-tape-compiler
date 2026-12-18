# 紙帶編譯機

微算機期末專題，第 36 組。

兩顆 PIC18F4520 之間沒有接線，指令只靠打孔紙帶傳遞：編譯機把終端機輸入的指令轉成 12 bit，用電磁鐵打在紙帶上；紙帶電腦用紅外線讀孔，檢查同位後執行，結果顯示在 LCD 上，或控制伺服馬達、LED 和蜂鳴器。

## Demo 用的程式

| 資料夾 | 說明 |
|---|---|
| [`uart_punch.X`](uart_punch.X/) | 編譯機（PIC #1）：接收終端機的指令，轉成 12 bit 後打孔 |
| [`pic2_tape12.X`](pic2_tape12.X/) | 紙帶電腦（PIC #2）：讀孔、檢查同位、執行指令 |
| [`tape12_format.md`](tape12_format.md) | 12 bit 指令格式 |

## 使用方式

1. 用 MPLAB X 把 `uart_punch.X` 和 `pic2_tape12.X` 分別燒進兩顆 PIC。
2. 終端機連到編譯機，設定 9600 baud、8N1，例如 `picocom -b 9600 /dev/ttyUSB0`。
3. 開機後設定洞距、一秒打幾下和每個洞打幾下，直接按 Enter 使用預設值。
4. 輸入指令，例如 `add 3 5`，紙帶電腦讀完 12 個孔後會在 LCD 上顯示 `3+5=8`。輸入 `help` 可以列出所有指令。

接線和可以調整的參數寫在各資料夾的 README 裡。開發環境為 MPLAB X v5.20 和 XC8 v4.00。

## 其他資料夾

| 資料夾 | 說明 |
|---|---|
| [`pic2_tape4`](pic2_tape4/) | 紙帶電腦的第一版，讀 4 個 bit；偵測孔的程式後來沿用到 `pic2_tape12.X` |
| [`punch_test.X`](punch_test.X/)、[`punch_freq_test.X`](punch_freq_test.X/) | 電磁鐵的測試程式 |
| [`motor_test.X`](motor_test.X/)、[`punch_motor_test.X`](punch_motor_test.X/) | 捲收馬達，以及電磁鐵加馬達的測試程式 |
| [`buzzer_demo.X`](buzzer_demo.X/) | 試聽幾種蜂鳴器節奏 |
| [`3d_print`](3d_print/) | 打孔針套筒、試孔板和捲收軸的 3D 列印檔 |
| [`pic1_compiler.X`](pic1_compiler.X/)、[`pic2_reader.X`](pic2_reader.X/)、[`common`](common/)、[`host`](host/)、[`sim`](sim/) | 舊版設計：在 PIC 上把一小段程式編譯成 bytecode 再打孔。因為一段程式需要上百個孔，demo 改用固定 12 bit 的指令 |
