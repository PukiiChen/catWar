# Cat War 程式碼審查（2026-12-13）

## 總評
主線（main）程式可以編譯、可以執行、無編譯警告，核心玩法（出擊→前進→戰鬥→拆基地→勝負）完整。
以下問題依嚴重度排列。

---

## 嚴重（影響開發流程）

### 1. `make clean` 在 Windows 上失敗
Makefile 第 19 行用 `rm -f`，但 mingw32-make 預設透過 cmd.exe 執行，找不到 `rm`。
實測：`make (e=2): 系統找不到指定的檔案`（Error 2，因 `-` 前綴被忽略）。
**建議**：改用 `$(RM)` 或 `-del`，或在 Makefile 開頭設定 `SHELL`，或改寫 clean 為跨平台寫法。

### 2. Makefile 沒有標頭檔依賴追蹤
`src/` 裡有 `.d` 檔，但 Makefile 沒有 `-MMD -MP`、也沒有 `-include $(OBJ:.o=.d)`。
後果：改了 `game.h` 卻不會重新編譯，會用到舊的 `.o`，產生幽靈 bug。
**建議**：
```make
CFLAGS += -MMD -MP
-include $(OBJ:.o=.d)
```

### 3. 編譯產物 `.d` 檔被 commit 進 git
`git ls-files` 顯示 `src/*.d` 全部被追蹤，但 `.gitignore` 只忽略 `*.o`/`*.exe`。
其中 `difficulty.d` 更是孤兒檔——main 分支上並不存在 `difficulty.c`（難度系統在 `difficulties` 分支，尚未合併）。
**建議**：`.gitignore` 加入 `*.d`，並 `git rm --cached src/*.d`。
（其他分支如 `feature/healer-events` 已有 `chore: ignore *.d` 的 commit，可參考。）

---

## 中等（遊戲邏輯／設計缺口）

### 4. 單位會互相穿越、同陣營完全重疊
`update_unit` 只有「敵人在射程內就停」的邏輯，沒有碰撞／佔位。
後果：
- 同陣營所有單位疊在同一 x 座標，畫面糊成一團。
- 敵人路過隊友後，該單位會「轉身往後攻擊」追打的敵人（因為只看 `fabsf(e->x - u->x)` 最近距離）。
**建議**：加入同向單位間距（例如前後相鄰至少 25px 就停），或改用 lane／排隊機制。

### 5. 敵方難度完全固定
每 3 秒出一隻 `UNIT_ENEMY`（hp 120 / atk 12），永不變化，沒有波次、沒有隨時間增強。
玩家被動收入 10/秒 + 拆基地回饋，後期對敵方是碾壓。
`difficulties` 分支已有難度系統但未合併進 main。

### 6. `STATE_TITLE` 定義了但完全沒用到
`game.h` 有 `STATE_TITLE`，但 `game_init` 直接進 `STATE_PLAYING`，沒有標題畫面。
要嘛補title畫面，要嘛刪掉這個列舉值。

### 7. 金錢不足時完全沒有回饋
點按鈕但錢不夠：按鈕變灰（有視覺），但沒有聲音、沒有提示閃爍；
`game_spawnUnit` 也是先把單位 `unit_init`（alive=true）再立刻改回 `alive=false`，浪費且易掩蓋錯誤。
**建議**：先檢查 `g->money >= unit_cost(type)` 再建立單位；可加一個「買不起」音效或按鈕抖動。

### 8. 「存活單位」計數包含敵方
`unitCount` 統計所有 alive 單位（玩家＋敵人），但 UI 標示「存活單位」語意不清。
建議只算玩家單位，或明確標示「場上單位」。

### 9. 單位上限 64 是玩家／敵方共用
敵方每 3 秒出怪，若玩家長期不出擊，敵方會佔滿全部槽位，玩家之後連想花錢都生不出來。
建議敵我各半上限，或敵方出怪前檢查槽位。

---

## 輕微（程式碼品質）

### 10. `audio.c` 的 `make_beep` 未檢查 `MemAlloc` 回傳值
配置失敗會直接 NULL 解引用崩潰。雖然 0.08 秒的wav幾乎不會失敗，仍建議補檢查。

### 11. `audio_init` 重複呼叫會漏掉 `hitSound`
目前 main.c 只呼叫一次所以沒事，但函式本身不具冪等性（應先 `UnloadSound` 舊的）。

### 12. 同幀雙Destroyed時判負優先
`game_update` 先判 `playerBase.hp <= 0`，若同一幀兩座基地都爆，玩家會被判定失敗。可改成同幀同爆判和局或玩家勝。

### 13. README 與實際內容不符
- README 專案結構列了 `assets/`，但該目錄不存在（字型有 Windows 系統字型備援，功能上沒壞，但文件會誤導）。
- README 說「先取得 raylib（見 lib/ 說明）」，但 `lib/` 裡沒有任何說明檔。
- 在主機上如果沒有 `NotoSansTC-VF.ttf` 且沒有 `assets/font.ttf`，中文會全部顯示 `?`（render.c 已有退回邏輯，但建議提示玩家）。

### 14. 缺少退出／暫停
只有全關或 Win/Lose 按 R。遊戲中沒有 ESC 退出提示、沒有 Pause。

---

## 做得好的地方
- 編譯零警告（`-Wall -Wextra`）。
- 資料結構集中、unit/base/game 分層清楚，`unit_cost()` 給 UI 用避免重複建單位的設計不錯。
- 執行期掃描字串收集 codepoint 載入中文字型，避開 LoadFontEx 手動列舉碼位的坑，這招很好。
- 音效用執行期產生正弦波，免素材檔，過渡期方案務實。
- 滑鼠按鈕＋快捷鍵雙輸入、按鈕有「買得起／懸停」狀態回饋。