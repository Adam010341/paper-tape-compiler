# sim：在 MPLAB 模擬器裡測試韌體

這個資料夾的腳本會把編譯好的韌體放進 MPLAB X 內建的模擬器執行，同時餵給它預先寫好的輸入（按鈕、UART、類比電壓），並且記錄指定腳位的變化。用它可以在沒有硬體的情況下，確認韌體送出來的波形是不是對的。

它需要安裝 MPLAB X。腳本假設 MPLAB 裝在 `~/mplab_platform`，位置不同的話請修改 `sim.py` 裡 `mdb.sh` 的路徑。

## 檔案

| 檔案 | 做什麼 |
|---|---|
| `sim.py` | 執行模擬的主程式。它會產生給模擬器的指令、執行、再把模擬器的輸出整理成一份時間表 `timeline.txt`。 |
| `*.scl` | 激勵檔，也就是模擬時要餵給韌體的輸入，以及要觀察哪些腳位。每個檔案對應一個測試情境。 |
| `gen_pic2_tape.py` | 產生紙帶電腦用的激勵檔：把一支程式轉成兩路感測器應該看到的電壓變化。 |
| `check_pic1_punch_job.py` | 檢查編譯機打孔測試的時間表：孔的軌道和順序對不對、兩顆電磁鐵有沒有同時通電、脈衝寬度對不對。 |

## 怎麼跑

用法是 `sim.py <elf 檔> <模擬幾毫秒> <激勵檔> <輸出資料夾>`。先在上一層資料夾執行 `make` 編譯韌體，然後：

```bash
python3 sim/gen_pic2_tape.py
python3 sim/sim.py build/pic2/pic2_reader.elf 47000 sim/pic2_read_tape.scl sim/out_pic2
python3 sim/sim.py build/pic2/pic2_reader.elf 6000 sim/pic2_virtual_tape.scl sim/out_pic2v
python3 sim/sim.py build/pic1/pic1_compiler.elf 13500 sim/pic1_feed_test.scl sim/out_feed
python3 sim/sim.py build/pic1/pic1_compiler.elf 9500 sim/pic1_dry_run.scl sim/out_dry
```

編譯機打孔的測試很花時間，所以要先編譯一個每格走得比較快的版本：

```bash
make clean
make EXTRA="-DFEED_HALFSTEPS_PER_CELL=20 -DPUNCH_RETRACT_MS=10 -DFLUSH_CELLS=2"
python3 sim/sim.py build/pic1/pic1_compiler.elf 26000 sim/pic1_punch_job.scl sim/out_job
python3 sim/check_pic1_punch_job.py sim/out_job/timeline.txt 20
make clean
make
```

## 幾個容易踩到的地方

- 模擬的速度大約只有實際時間的三分之一，長的測試要等一陣子。
- `sim.py` 裡把振盪器頻率寫死成 8，這是正式韌體（32 MHz）的指令頻率。兩個硬體測試程式是用 8 MHz 跑的，要模擬它們時必須把這個數字改成 2，否則時間會差四倍。
- 模擬器不接受含有空白的檔案路徑。`sim.py` 遇到這種情況會自動改在暫存資料夾裡工作。
- LCD 的畫面在模擬器裡看不到。
