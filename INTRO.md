# Cat War（貓咪大戰爭）— 作品報告

---

## 一、作品介紹

### 1.1 專案核心功能

**Cat War** 是一款以 C 語言與 raylib 開發的塔戰策略遊戲，玩家與敵方各據一座基地，花費資源派出風格各異的貓咪單位前進作戰，摧毀敵方基地即可獲勝。

#### 核心遊戲機制

| 系統 | 說明 |
|------|------|
| **戰鬥系統** | 雙基地對戰，Units 沿地面自動前進與敵人交戰；錢包隨時間累積，玩家花費「工人貓」派出單位 |
| **出擊限制** | 每場最多攜帶 5 隻貓咪，戰前從 12 種貓咪中挑選組合 |
| **資源管理** | 被動收入 + 錢包升級系統，影響出兵節奏與強度 |
| **隨機事件** | 戰鬥中觸發突襲波次、精英來襲、補血增援等事件 |

#### 12 種貓咪單位

| 貓咪 | 費用 | 特色 |
|------|------|------|
| 基本貓 | 50 | 便宜、均衡的萬能單位 |
| 遠程貓 | 75 | 遠距離攻擊，適合後排輸出 |
| 坦克貓 | 100 | 血厚速度慢，前線吸收傷害 |
| 補血貓 | 80 | 不攻擊，治療範圍內友軍 |
| 戰鬥貓 | 90 | 近戰攻擊力高 |
| 冰凍貓 | 85 | 命中 50% 機率緩速敵人 |
| 雷擊貓 | 95 | 命中 30% 機率停止敵人動作 |
| 擊飛貓 | 90 | 命中 40% 機率將敵人擊飛 |
| 巨無霸貓 | 150 | 超高血與攻擊，但極慢 |
| 砲擊貓 | 120 | 範圍攻擊，一次 Hit 多個敵人 |
| 風暴貓 | 110 | 遠距離範圍攻擊 |
| 連擊貓 | 100 | 攻擊後 0.15 秒再 Hit 一次（兩段攻擊） |

#### 敵方系統

- **五級強度分級**：嘍嘍 → 普通 → 強 → 精英 → 王（BOSS）
- **特殊行為**：敵方可能具備「補血」或「突進」行為
- **五種難度**：簡單／普通／困難／極限／噩夢，通關解鎖下一難度

#### 特殊關卡

| 關卡 | 規則 |
|------|------|
| **有錢人的遊戲** | 收入 ×5、敵人血量 ×3 |
| **裸奔關** | 只能攜帶 1 隻貓，全屬性 ×2 |
| **快節奏** | 出怪間隔減半，90 秒生存即勝利 |

#### Meta 進度系統

- **貓罐頭抽蛋**：勝利必得貓罐頭，用於解鎖新貓咪
- **貓咪等級**：共用經驗池，每隻貓獨立升級（HP/攻擊提升）
- **難度解鎖**：通關某難度後解鎖下一難度

---

### 1.2 系統架構

```
┌─────────────────────────────────────────────────────────┐
│                      main.c                             │
│         (進入點、主迴圈、輸入處理、狀態機)                │
└─────────────────────────────────────────────────────────┘
                            │
        ┌───────────────────┼───────────────────┐
        ▼                   ▼                   ▼
┌──────────────┐    ┌──────────────┐    ┌──────────────┐
│   game.c     │    │  render.c    │    │   audio.c    │
│ (遊戲邏輯)    │    │  (繪製/UI)   │    │  (音效系統)   │
│              │    │              │    │              │
│ - 出擊系統   │    │ - 狀態畫面   │    │ - 程序化音效  │
│ - 戰鬥計算   │    │ - 單位繪製   │    │ - BGM        │
│ - 經濟系統   │    │ - 字型系統   │    │              │
│ - 勝負判定   │    │ - 動畫效果   │    │              │
└──────────────┘    └──────────────┘    └──────────────┘
        │                   │                   │
        ▼                   ▼                   ▼
┌──────────────┐    ┌──────────────┐    ┌──────────────┐
│   unit.c     │    │   base.c     │    │  save.dat    │
│ (單位定義)    │    │  (基地)      │    │ (存檔系統)    │
│              │    │              │    │              │
│ - 12種貓咪   │    │ - 初始化     │    │ - Meta進度   │
│ - 數值設定   │    │ - HP管理     │    │ - 解鎖狀態   │
│ - 特殊效果   │    │              │    │              │
└──────────────┘    └──────────────┘    └──────────────┘
                            │
                            ▼
                    ┌──────────────┐
                    │   game.h     │
                    │ (核心資料結構)│
                    │              │
                    │ - Unit       │
                    │ - Base       │
                    │ - Game       │
                    │ - 列舉定義   │
                    └──────────────┘
```

#### 技術棧

| 項目 | 技術 |
|------|------|
| 語言 | C（C99） |
| 圖形／音效 | raylib 6.2 |
| 編譯器 | MinGW-w64（GCC） |
| 解析度 | 1280×720 |
| 字型 | 內建掃描機制，支援繁體中文 |

#### 設計特點

1. **資料驅動**：所有單位數值集中在 `unit.c`，易於平衡調整
2. **狀態機架構**：`GameState` 列舉管理選單、戰鬥、結算等畫面切換
3. **程式化音效**：執行期產生正弦波，無需外部素材檔
4. **中文字型支援**：執行期掃描字串收集 codepoint，動態載入字型

---

### 1.3 實際展示／成果說明

#### 遊戲畫面

- **主選單**：三顆大按鈕（開始遊戲、貓咪抽蛋、結束遊戲）
- **角色選擇**：12 種貓咪卡片，可捲動、可查看詳細數值
- **戰鬥畫面**：雙基地對戰、血條、出擊按鈕、錢包顯示
- **特殊關卡選擇**：三種特殊模式可選
- **結果畫面**：勝利／失敗結算、獎勵顯示

#### 成果數據

| 指標 | 數值 |
|------|------|
| 程式碼行數 | ~3,500 行（C） |
| 貓咪種類 | 12 種 |
| 關卡難度 | 5 種 + 3 種特殊關卡 |
| 音效數量 | 8 種（程序化產生） |
| 開發時長 | ~7 天（2026/12/11 - 2026/12/17） |

#### 測試驗證

- 編譯零警告（`-Wall -Wextra`）
- 自動測試模式（`CATWAR_TEST=1`）驗證核心邏輯
- 截圖測試驗證 UI 顯示正確性

---

## 二、AI 使用說明

### 2.1 AI Agent 工具

本專案使用 **OpenCode**（AI 編碼助手）作為開發輔助工具，主要用於：

| 用途 | 說明 |
|------|------|
| **程式碼合併** | 處理多分支合併衝突（art、sound、Upgrate 分支） |
| **問題診斷** | 分析遊戲邏輯錯誤、美術資源缺失等問題 |
| **文件撰寫** | 產生 README、INTRO、REVIEW 等專案文件 |
| **程式碼審查** | 自動檢查程式碼品質、潛在 bug |
| **資產處理** | 批次處理圖片翻轉、格式轉換 |

### 2.2 AI 輔助開發流程

#### 範例 1：多分支合併

```
任務：合併 art、sound、Upgrate 三個分支到 main

AI 協助：
1. 分析各分支的變更內容
2. 識別衝突點（UI 結構、字型系統）
3. 執行合併並解決衝突
4. 驗證合併後功能正常
5. 清理垃圾檔案（err.log、raylib.dll 等）
```

#### 範例 2：問題診斷

```
任務：「為什麼有些美術沒有顯示出來？」

AI 協助：
1. 檢查 assets/ 目錄，確認只有 4 種貓咪貼圖
2. 追蹤 render.c 的 sprite 載入邏輯
3. 分析 draw_unit() 的退回機制
4. 結論：只有 basic/tank/ranged/enemy 有貼圖，
   其他 10 種使用幾何貓臉退回
```

#### 範例 3：文件產生

```
任務：撰寫作品介紹

AI 協助：
1. 掃描專案結構與程式碼
2. 整理遊戲功能、系統架構
3. 產生 Markdown 格式文件
4. 根據老師要求調整內容結構
```

### 2.3 AI 使用的限制與原則

1. **AI 不替代思考**：所有核心設計決策（遊戲機制、數值平衡）由團隊討論決定
2. **AI 產出需驗證**：AI 產生的程式碼與文件都經過人工檢查與測試
3. **AI 處理重複性工作**：批次檔案處理、文件格式化、程式碼合併等
4. **透明公開**：本報告明確標示 AI 輔助範圍，保持開發過程透明

### 2.4 AI 工具配置

```jsonc
// opencode.jsonc
{
  "provider": "agilab",
  "model": "local-35b",
  "permissions": {
    "edit": "allow",
    "bash": "allow",
    "webfetch": "allow"
  }
}
```

---

## 三、分工與 Commit Tree 說明

### 3.1 組員分工

| 組員 | GitHub | 負責模組 | 主要貢獻 |
|------|--------|----------|----------|
| **PukiiChen** | @PukiiChen | 核心遊戲邏輯、UI/UX、系統整合 | 專案骨架、戰鬥系統、難度系統、特殊關卡、Meta 進度、分支合併 |
| **iamju** | @iamju | 美術設計、視覺呈現 | Y2K 像素美術、貓咪貼圖（真實照片去背）、背景、字型系統重寫 |
| **sleepy-im** | @sleepy-im | 音效系統 | 程序化音效、BGM、音訊 API 整合 |
| **X_27** | @X_27 | 角色設計、數值平衡 | 12 種貓咪單位、特殊效果（緩速/凍結/擊飛/AOE/連擊）、升級系統 |

### 3.2 開發時程

```
2026/12/11  專案骨架、核心資料結構、基礎邏輯
2026/12/12  難度系統、補血貓、特殊波次事件
2026/12/13  角色分支合併、UI 重設計、難度平衡
2026/12/15  特殊關卡、升級系統、UI 全按鈕化
2026/12/16  美術分支合併（像素貼圖、字型系統）
2026/12/17  音效分支合併、最終整合
```

### 3.3 Git Commit Tree

```
* 222dfe1 art: 水平翻轉所有貓咪貼圖 [Pukii Chen]
*   c506d35 merge: 合併 art 分支（像素美術＋字型系統重寫） [Pukii Chen]
|\  
| * 7439342 remove red attack frame around attacking cats [iamju]
| * c29aa8f align attack red frame center to sprite content center [iamju]
| * 25636e8 刪除貓旁朝向三角；玩家貓血條右移48px [iamju]
| * ee664d9 敵方貓統一48px；血條寬度固定48px [iamju]
| * 58564f6 統一貓咪身高：以最高貓為基準 [iamju]
| * 7f5fd51 swap display order of ranged and tank cats [iamju]
| * d42228d UI 打磨：主選單恢復第四顆「升級」按鈕＋字型系統重寫 [iamju]
| *   1bd1e27 Merge main into art: restore UI while keeping Y2K pixel art [iamju]
| |\  
| * \   5e7abf2 Merge remote-tracking branch 'origin/difficulties' into art [iamju]
| |\ \  
| * | | 82c283b chore: ignore *.d dependency files [Pukii Chen]
| * | | debbe2f feat(ui): 互換 75(遠程貓) 與 100(坦克貓) 按鈕位置 [iamju]
| * | | 6cdca7e fix(render): UI 文字多尺寸 atlas 1:1 繪製避免模糊 [iamju]
| * | | ae43808 feat(art): 四隻貓咪改用使用者照片去背像素化(rembg) [iamju]
| * | | 207901b feat(art): 基地塔改用使用者提供的兩張塔照片像素化 [iamju]
| * | | 9c7b123 chore(art): 更新預覽圖(新背景) [iamju]
| * | | caf36ad feat(art): 背景改用使用者提供的草地照片像素化 [iamju]
| * | | d760280 feat(art): Y2K 像素素材產生器與貼圖整合 [iamju]
* | | |   f33bfcb merge: 合併 sound 分支（程序化音效＋BGM） [Pukii Chen]
|\ \ \ \  
| |_|_|/  
|/| | |   
| * | | 702c7a7 sound [sleepy-im]
| * | | b10c34d sound [sleepy-im]
| * | | aa78452 sound [sleepy-im]
| |/ /  
* | |   a42f3ca Merge branch 'Upgrate' into main [Pukii Chen]
|\ \ \  
| * | | 18f4ebb Spawn units 50px behind their own base [X_27]
| * | | 46c9447 Freeze effect: frozen units can no longer move or attack [X_27]
| * | | 703f2e6 Balance unit stats: increase max HP for tank and heavy cats [X_27]
| * | | 1d36a65 Balance unit stats: adjust attack, range, cooldown [X_27]
| * | | 4d1e40b Enemy kill money: per-tier values [X_27]
| * | | d713e96 Cat level-up: per-cat fixed HP/attack bonuses [X_27]
| * | | 9ad709b Cat level-up: switch from percent to fixed per-level [X_27]
| * | | 6b1e7e2 Upgrade screen: use E instead of Esc to return [X_27]
| * | | 00451bd Add cat upgrade system with shared XP pool [X_27]
* | | | 9b9cec3 平衡調整：全難度下調 [Pukii Chen]
* | | | 37bce80 UI 重構：升級合併進角色選擇、全按鈕化 [Pukii Chen]
* | | | cbc4ad7 fix: 特殊關卡勝利不再標記普通難度通關 [Pukii Chen]
* | | | d9c1646 調整獎勵系統：普通關提高掉貓機率 [Pukii Chen]
* | | | b731be9 feat: 特殊關卡系統 + Upgrate 升級系統整合 [Pukii Chen]
* | | | 7585ef2 UI 文字放大加粗，角色選擇支援滑鼠滾輪捲動 [Pukii Chen]
* | | | dd1b442 Add cat detail panel with stats [Pukii Chen]
* | | | 8f5f943 Unify cat appearance: use cat faces everywhere [Pukii Chen]
|/ / /  
* | | 72b0774 UI fixes and pixel art integration [Pukii Chen]
* | | 1ad17cc Add wallet upgrades, cat gacha unlocks, difficulty locks [Pukii Chen]
* | | f89e396 Rebalance difficulty win rates via simulation [Pukii Chen]
* | | c43e3bc Rebalance Hard difficulty [Pukii Chen]
* | | 4a27965 Make Easy difficulty much easier [Pukii Chen]
* | | 7309de2 Remove friendly blocking check [Pukii Chen]
* | | df3be97 Reduce unit blocking distance to 5px [Pukii Chen]
* | | 6275a2f Fix combat: allow all units to advance [Pukii Chen]
* | | 100bbeb fix: reduce battlefield congestion [Pukii Chen]
* | | 04155e9 fix: stop enemy spawning in final phase [Pukii Chen]
* | | 2aa47b9 balance: make Easy winnable [Pukii Chen]
* | | 15aabaf Reduce max selectable cats from 10 to 5 [Pukii Chen]
* | | 925d79a Merge character branch: integrate new unit types [Pukii Chen]
* | |   5d0cbe5 Merge branch 'character' into main [Pukii Chen]
|\ \ \  
| * | | b8795c9 feat(unit): add double attack cat type [X_27]
| * | | 2461949 中文新增 [X_27]
| * | | b03ae85 feat(squad): implement squad selection mechanics [X_27]
| * | | bc74362 feat(unit): add new unit types with special abilities [X_27]
| * | | 419ed69 feat(game): implement level definitions [X_27]
| |/ /  
* | |   4fe17d0 Merge branch 'feature/healer-events' into main [Pukii Chen]
|\ \ \  
| * | | 69bc616 UI: difficulty carousel with arrows [Pukii Chen]
| * | | f2d7b59 feat: UI 三畫面重設計 + 補血貓後方支援 [Pukii Chen]
| * | | 66f884e feat(gameplay): 補血貓、特殊波次事件 [Pukii Chen]
| | |/  
| |/|   
| * | dc822e8 chore: .gitignore 排除編譯依賴檔 *.d [Pukii Chen]
| * | 5d0475d fix(build): Makefile 加入標頭檔依賴追蹤 [Pukii Chen]
| * | df1a08c feat(render): 單位加入朝向標記 [Pukii Chen]
| * | 7882f41 feat(game): 對調雙方可陣營位置 [Pukii Chen]
| * | 7750863 feat(difficulty): 加入五種難度系統 [Pukii Chen]
| |/  
* | 8cf3fa1 docs: update README to match project structure [Pukii Chen]
* | 73229ab fix(game): unit spacing, difficulty scaling [Pukii Chen]
* | e174a9e fix(build): cross-platform clean [Pukii Chen]
|/  
* 2903f3b feat(build): add build configuration files [Pukii Chen]
|/  
* e08aa25 feat(config): add initial configuration [Pukii Chen]
* 7487b05 feat(ui): 下方角色選擇按鈕、右上角金錢顯示 [Pukii Chen]
* ac05bca feat(art-audio): 色塊佔位繪製 + 執行期產生音效 [Pukii Chen]
* 1d7f4fa feat(logic): 遊戲主邏輯 [Pukii Chen]
* 9d6b5a6 feat(objects): 核心資料結構 [Pukii Chen]
* 75fa710 chore: 專案骨架 [Pukii Chen]
```

### 3.4 協作模式

1. **分支策略**：
   - `main`：穩定主線
   - `art`：美術分支（iamju）
   - `sound`：音效分支（sleepy-im）
   - `Upgrate`：升級系統分支（X_27）
   - `character`：角色分支（X_27）
   - `difficulties`：難度系統分支（PukiiChen）
   - `feature/*`：早期開發分支（objects、logic、art-audio、ui、healer-events）

2. **合併流程**：
   - 各分支獨立開發，完成後由 PukiiChen 執行合併
   - 合併時解決衝突，確保功能正常
   - 合併後執行測試驗證

3. **簽名軌跡**：
   - 所有 commit 都標註作者
   - merge commit 由執行合併者簽名
   - 可追溯每項功能的貢獻者

---

## 四、總結

Cat War 是一個結合**策略塔戰**、**角色養成**與**隨機事件**的完整遊戲專案。團隊透過明確的分工（核心邏輯、美術、音效、角色設計）與 AI 輔助開發，在Short 時間內完成了功能完整的遊戲。

**AI 在本專案中扮演「加速工具」的角色**，處理重複性任務（合併、文件、資產處理），但核心設計與決策均由團隊自主完成。

---

*Cat War - 用策略與可愛貓咪征服戰場！*