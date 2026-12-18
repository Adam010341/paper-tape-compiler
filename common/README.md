# common：兩顆 PIC 共用的程式

被 `pic1_compiler.X/`、`pic2_reader.X/` 和 `host/` 的電腦測試引用，本身不能單獨燒錄。改完先在上一層執行 `make test`。

| 檔案 | 做什麼 |
|---|---|
| `compiler.c` | 把一行程式（例如 `x=3*(4+5);print x`）編譯成 bytecode，錯誤時回報第幾個字 |
| `vm.c` | 執行 bytecode 的堆疊機，26 個變數，堆疊最多 8 層 |
| `tape.c` | 紙帶格式：加上起始碼、長度、CRC-8 和結尾碼，把每個 byte 拆成 8 格 |
| `reader.c` | 讀取端的格式檢查，一次餵一個 bit |
| `cells.c` | 解碼器，把兩路感測器電壓變成 0 或 1 |
| `lcd.c` | 1602 LCD 的 4 位元驅動 |
| `serial.c` | UART 收發 |
| `fmt.c` | 數字轉文字 |
| `config_bits.h` | 兩顆 PIC 共用的組態位元，只能被 `main.c` 引用一次 |

前五個檔案不碰硬體，所以也能在電腦上用 `gcc` 編譯測試。
