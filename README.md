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
│   ├── main.c      進入點與主迴圈
│   ├── game.h      核心資料結構（物件設計）
│   ├── game.c      遊戲邏輯
│   ├── render.c    繪製（美術）
│   └── audio.c     音效
├── assets/         素材（圖片、音效）
├── lib/            外部函式庫（raylib，不進版控）
└── Makefile        編譯腳本
```

## Git 分支策略
| 分支 | 用途 |
|---|---|
| `main` | 主線，可運行的穩定版本 |
| `feature/objects` | 物件設計：資料結構、單位、基地 |
| `feature/logic` | 遊戲邏輯：主迴圈、出怪、戰鬥、經濟 |
| `feature/art-audio` | 美術音效：繪製、動畫、音效 |

## 建置
```sh
# 先取得 raylib（見 lib/ 說明），然后：
mingw32-make
./catwar.exe
```