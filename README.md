# Cat War（貓咪大戰爭）

以 **C 語言** 製作的「貓咪大戰爭」風格塔戰小遊戲。
玩家與敵方各有一座基地，花費資源派出貓咪單位前進作戰，
摧毀敵方基地獲勝、己方基地被摧毀則失敗。

## 技術
- 語言：C（C99）
- 圖形／音效函式庫：[raylib](https://www.raylib.com/)
- 編譯器：MinGW-w64（GCC）

## 專案結構
```
catWar/
├── src/            原始碼
│   ├── main.c      進入點與主迴圈、輸入處理
│   ├── game.h      核心資料結構（物件設計）
│   ├── game.c      遊戲邏輯（出擊、戰鬥、經濟、勝負）
│   ├── unit.c      單位定義與初始化（各角色數值）
│   ├── base.c      基地初始化
│   ├── render.c    繪製（標題畫面、UI、中文字型處理）
│   └── audio.c     音效（執行期產生佔位嗶聲）
├── lib/            外部函式庫（raylib，不進版控）
└── Makefile        編譯腳本
```

## 取得 raylib
`lib/` 目錄不進版控，首次建置前需自行放置 raylib：

1. 至 [raylib 官方網站](https://www.raylib.com/)（或 GitHub Releases）
   下載 Windows 版（MinGW）zip。
2. 解壓後確認以下結構存在：
   ```
   lib/raylib/include/raylib.h
   lib/raylib/lib/libraylib.a
   ```
   若解壓路徑不同，可修改 `Makefile` 的 `-I` / `-L` 參數。

## 中文字型
UI 為繁中文字，raylib 預設字型不支援中文。程式會依序尋找：
1. `assets/font.ttf`（自帶字型，需自行放置）
2. `C:/Windows/Fonts/NotoSansTC-VF.ttf`（Windows 系統字型）

兩者皆不存在時，中文會全部顯示 `?`（功能不受影響，但文字不可讀）。
建議確認系統已安裝 Noto Sans TC，或放置 `assets/font.ttf`。

## 建置與執行
```sh
mingw32-make        # 編譯（產出 catwar.exe）
./catwar.exe        # 執行
mingw32-make clean  # 清除編譯產物
```

## 操作
| 輸入 | 動作 |
|---|---|
| 滑鼠左鍵 / `1` `2` `3` | 派出對應貓咪單位 |
| `R` | 勝利／失敗後重新開始 |
| `ESC` | 結束遊戲 |

## Git 分支策略
| 分支 | 用途 |
|---|---|
| `main` | 主線，可運行的穩定版本 |
| `feature/objects` | 物件設計：資料結構、單位、基地 |
| `feature/logic` | 遊戲邏輯：主迴圈、出怪、戰鬥、經濟 |
| `feature/art-audio` | 美術音效：繪製、動畫、音效 |
| `difficulties` | 難度系統（未合併） |