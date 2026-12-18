# sim：在 MPLAB 模擬器裡測試韌體

把編譯好的韌體放進 MPLAB X 的模擬器，餵入按鈕、UART、類比電壓，並記錄腳位變化。需要 MPLAB X，預設裝在 `~/mplab_platform`，不同的話改 `sim.py` 裡 `mdb.sh` 的路徑。

| 檔案 | 做什麼 |
|---|---|
| `sim.py` | 執行模擬，輸出時間表 `timeline.txt` |
| `*.scl` | 激勵檔，一個檔案一個測試情境 |
| `gen_pic2_tape.py` | 把一支程式轉成兩路感測器的電壓變化 |
| `check_pic1_punch_job.py` | 檢查打孔的軌道、順序和脈衝寬度 |

## 用法

`sim.py <elf 檔> <模擬幾毫秒> <激勵檔> <輸出資料夾>`。先在上一層執行 `make`：

```bash
python3 sim/gen_pic2_tape.py
python3 sim/sim.py build/pic2/pic2_reader.elf 47000 sim/pic2_read_tape.scl sim/out_pic2
python3 sim/sim.py build/pic2/pic2_reader.elf 6000 sim/pic2_virtual_tape.scl sim/out_pic2v
python3 sim/sim.py build/pic1/pic1_compiler.elf 13500 sim/pic1_feed_test.scl sim/out_feed
python3 sim/sim.py build/pic1/pic1_compiler.elf 9500 sim/pic1_dry_run.scl sim/out_dry
```

打孔測試要先編一個每格走得比較快的版本：

```bash
make clean
make EXTRA="-DFEED_HALFSTEPS_PER_CELL=20 -DPUNCH_RETRACT_MS=10 -DFLUSH_CELLS=2"
python3 sim/sim.py build/pic1/pic1_compiler.elf 26000 sim/pic1_punch_job.scl sim/out_job
python3 sim/check_pic1_punch_job.py sim/out_job/timeline.txt 20
make clean
make
```

`sim.py` 的振盪器頻率寫死成 8，對應正式韌體的 32 MHz。模擬 8 MHz 的測試程式時要改成 2。模擬速度約為實際的三分之一。
