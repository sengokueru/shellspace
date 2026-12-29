# ShellSpace — BODY / CAB / SPACE コンボリューション

胴鳴りまたは楽器キャビネット（BODY）とホール（SPACE）を**並列**に走らせるコンボリューション。
[../IR](../IR) で作ったIRをプラグインに埋め込むので、単体で完結する。

- 形式: **VST3 / Windows x64・macOS universal、Audio Unit / macOS universal**
- 配布版: **v0.4.2**
- フレームワーク: JUCE（`juce::dsp::Convolution` = 分割FFT畳み込み）

## 信号の流れ

```
IN ─┬─────────────────────────── DRY ──────────────┐
    │                                              │
    ├─→ [BODY conv] ──→ ×Level ─┐                  ├─→ ×Output → OUT
    │                           ├─→ Σ → [Wet HPF] ─┘
    └─→ [Predelay] → [SPACE conv] → ×Level ─┘
```

BODYとSPACEが**直列ではなく並列**なのが要点。胴鳴りがホールに突っ込まれて濁らない。
HPFは**WETだけ**に掛かるので、原音の低域を削らずに残響の溜まりだけ切れる。

## パラメータ

| セクション | パラメータ | 範囲 | 既定 | 備考 |
|---|---|---|---|---|
| BODY | Type | Kick / Snare / Tom / Guitar 4x12 / Bass 8x10 | Kick | 埋め込みIRを切替 |
| BODY | Shell Material | Maple / Birch / Mahogany / Oak | Birch | ドラム選択時のみ有効 |
| BODY | Shell Character | Studio / Projection / Tight / Open | Studio | 胴の構造による鳴り方。ドラム選択時のみ有効 |
| BODY | Tune | -12〜+12 半音 | 0 | **IRを時間軸ごと伸縮**。ピッチと減衰時間が連動する。実機のチューニングを物理再現するものではない |
| BODY | Level | -60〜+12 dB | -60（切） | |
| SPACE | Type | Hall Full / Hall Drum | Hall Drum | Drumは低域を締めた版 |
| SPACE | Predelay | 0〜120 ms | 20 | IR自体も最初の反射が約10msにある |
| SPACE | Level | -60〜+12 dB | -60（切） | |
| 共通 | Wet HPF | 20〜400 Hz | 20 | WET側のみ |
| 共通 | Dry | -60〜+6 dB | 0 | |
| 共通 | Output | -24〜+24 dB | 0 | |

Level系は既定が **-60dB（＝無音）**。挿しただけでは音が変わらないので、
使う側から上げていく。

フェーダー下の数値は**ダブルクリックで直接入力**できる。`off` または「切」で最小値になる。

## インストールとフィードバック

- Windows: `ShellSpace-0.4.2-Setup.exe`、またはポータブルZIP内の
  `ShellSpace.vst3` をVST3フォルダへ配置。
- macOS: `ShellSpace-0.4.2-macOS.pkg`、またはVST3/AU別のZIPを展開して
  `/Library/Audio/Plug-Ins/VST3` / `/Library/Audio/Plug-Ins/Components` へ配置。
- 未署名ビルドのため、OSのセキュリティ確認が表示される場合がある。

不具合は [Bug report](https://github.com/sengokueru/shellspace/issues/new?template=bug_report.yml)、
音・操作感は [Sound and UX feedback](https://github.com/sengokueru/shellspace/issues/new?template=sound_feedback.yml)
から、OS・DAW・フォーマット・選択中のBODY/胴材/キットと共に送ってほしい。

## ギター・ベースの使い分け

機材の種類ではなく、**入ってくる音がもうキャビを通っているか**で選ぶ。

| 録り方 | プリセット | 動作 |
|---|---|---|
| インターフェイス直 → アンプシム（**キャビ OFF**） | `DI: Guitar Cab` / `DI: Bass Cab` | キャビを掛ける。原音は切 |
| マルチでキャビまで通した音、マイク録り | `Cab'd: Guitar + Hall` / `Cab'd: Bass + Hall` | キャビは切。ホールだけ足す |

- アンプシム側のキャビが ON なら、直録りでもキャビ済み（`Cab'd`）を使う。両方掛けると二重になってこもる。
- マルチでもキャビを OFF にして録ったなら `DI` を使う。
- BODY と SPACE は並列なので、`DI` のまま SPACE を上げると**キャビ前の音**がホールに入る。
  ホールも欲しいときは `DI` の後ろにもう1つ ShellSpace を挿し、そちらで `Cab'd` を選ぶ。

## ドラムキット・キャビネットモデル

いずれも**特定製品の実測IRではない**。胴の構造（プライ数・厚み・フープ・エッジ）や
スピーカー構成が音に与える一般的な傾向を、モード減衰と最小位相周波数応答へ翻訳した合成モデル。

| Shell Character | 想定する構造 | 音の傾向 |
|---|---|---|
| **Studio** | 薄めのプライ、高テンションのラグ、鋭いエッジ | 芯の低域、明瞭な発音、不要共振が少ない |
| **Projection** | 厚いプライ、太いフープ、胴を締め付けない支持 | 強い投射とアタック、大きな低域、自由なサステイン |
| **Tight** | 厚めの胴、細いフープ | 短い減衰、速いアタック、タイトな分離 |
| **Open** | 薄い胴、逆巻きフープ | 暖かく明るい、開いた共鳴 |

胴材（Maple / Birch / Mahogany / Oak）とは独立に選べるので、
実在しない組合せも音作りとして使える。

| Cab | 想定する構成 | 合成IR |
|---|---|---|
| **Guitar 4x12** | 斜め front-loaded、12インチ4発、Fs 85Hz前後 | 85Hz付近から立ち上がる締まった低域、押し出す中域、5kHz以降を急減衰 |
| **Bass 8x10** | 密閉2発×4室の Infinite Baffle、10インチ8発 | 40Hzから使える丸い低域、110Hz付近のパンチ、速い過渡応答 |

## ビルド

必要なもの:
- Visual Studio 2022 **Build Tools**（C++ワークロード + Windows SDK）
- CMake 3.22 以上
- JUCE（既定では `C:/Users/user/JUCE`。別の場所なら `-DJUCE_PATH=...`）
- Python + numpy（IR生成用）

```powershell
.\build.ps1
```

`build.ps1` はIRが無ければ `make_ir.py` を先に走らせる。
ビルドが通ると `COPY_PLUGIN_AFTER_BUILD` で
`%LOCALAPPDATA%\Programs\Common\VST3\ShellSpace.vst3` に自動配置される。
Cubaseはプラグインマネージャーで再スキャンが必要。

手で叩く場合:

```powershell
cmake -B build -S . -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## 検証

`Tests/host_test.cpp` が検証ホスト。ビルドしたVST3を**実際にロードして音を通し、出力を測る**。
「ビルドが通った」「VST3として読める」と「音が出る」は別物なので、ここまでやって確認とする。

```powershell
.\build\ShellSpaceTest_artefacts\Release\ShellSpaceTest.exe `
  "$env:LOCALAPPDATA\Programs\Common\VST3\ShellSpace.vst3"
```

### 実測結果（2026-08-02 / ALL PASSED）

| 項目 | 実測 | 判定 |
|---|---|---|
| VST3として認識・インスタンス生成 | in=2 out=2 | ✅ |
| 主要パラメータ11個の登録 | 胴材・キットを含め既定値も期待どおり | ✅ |
| 胴材／キット切替 | Mahogany/Tour は Birch/Recording より低い基音・長い減衰 | ✅ |
| キャビ切替 | Guitar/Bassとも出音し、主成分帯と特性差を確認 | ✅ |
| BODY (Kick) の基音 | **49.8 Hz** | ✅ 設計値49Hzのモードと一致 |
| BODY の減衰 (-20dB) | 155.1 ms | ✅ |
| **Tune +12半音での基音** | **99.6 Hz（比 2.000）** | ✅ 理論値2.0 |
| Tune +12半音での減衰比 | **0.591** | ✅ IR全体が短くなる |
| SPACE Predelay 40ms の立ち上がり | **43.4 ms** | ✅ |
| SPACE の残響 (-20dB) | 410.9 ms | ✅ |
| 全Level -60dB で無音 | peak 0.000000 | ✅ |

**測定時の注意**: キャプチャ前に `reset()` と数秒の無音送出で内部状態を吐き出すこと。
ホールIRは2.9秒あるので、これを怠ると前のテストの残響が次のテストの頭から出てきて
「プリディレイが効いていない」という**偽のバグ**に見える。実際にこれで一度騙された。

## UI

448 × 550 px。BODY / SPACE / DRY / MASTER の4本のチャンネルストリップ。

```
ShellSpace              convolution / body + hall
┌────────────────────────────────────────────┐
│ BODY          SPACE          DRY    MASTER │
│ [Kick ▾]      [Hall Drum ▾]                │
│ [Birch ▾]                                 │
│ [Studio ▾]                                │
│  TUNE         PREDELAY             WET HPF│
│   ◯              ◯                    ◯   │
│  0.00           20.0                  20  │
│  MUTE           MUTE          MUTE  BYPASS│
│   │              │              │      │  │
│ -60dB          -60dB           0dB    0dB │
└────────────────────────────────────────────┘
```

### 実ホストで触るには（Cubaseが手元に無いとき）

JUCE同梱の **AudioPluginHost** を使う。VST3 SDK の Plug-in Test Host と違い、
ダウンロードもライセンス同意も不要（JUCEに入っている）。

```powershell
# 初回だけビルド（extras は JUCE ルートから JUCE_BUILD_EXTRAS=ON で構成する。
# extras/AudioPluginHost を単体で configure すると juce_add_gui_app が無くて失敗する）
cmake -B C:\ws\aph-build -S C:\Users\user\JUCE -G "Visual Studio 17 2022" -A x64 -DJUCE_BUILD_EXTRAS=ON
cmake --build C:\ws\aph-build --config Release --target AudioPluginHost

# 起動
C:\ws\aph-build\extras\AudioPluginHost\AudioPluginHost_artefacts\Release\AudioPluginHost.exe
```

起動後: `Options > Edit the List of Available Plug-ins` → `Options > Scan for new or updated VST3 plug-ins`
→ グラフ上で右クリックして ShellSpace を追加 → ダブルクリックでエディタが開く。

VST3規格の適合テスト（conformity tests）が要る場合だけ、Steinbergの VST3 SDK に同梱の
VST3PluginTestHost を検討する。AudioPluginHost にその機能は無い。

### UIを見るには

**座標を手で組んだレイアウトを、見ずに「こうなっているはず」と言わないこと。**
実際に描画してPNGに出すツールがある。

```powershell
.\build\ShellSpaceUI_artefacts\Release\ShellSpaceUI.exe shellspace_ui.png
```

エディタのサイズ・子要素の外接矩形・はみ出し量・要素の重なりも同時に出力する。
VST3経由ではなくプラグインのソースを直接リンクしている
（VST3のエディタはネイティブ子ウィンドウなので、ホスト経由ではスナップショットが取れない）。

初回はこれで2つバグが見つかった:
- 下段のノブがウィンドウ外にはみ出していた（paint と resized で別々に座標を書いていたのが原因。
  いまは `sectionBounds()` を両方が共有する）
- **コンボボックスが空だった。** `ComboBoxAttachment` は項目を作ってくれない。
  `addItemList()` で入れてからアタッチする必要がある。
  そのためアタッチメントは `unique_ptr` にして、コンストラクタ本体で生成している。

## 設計上の割り切り

- **True Stereo（4ch LL/LR/RL/RR）に対応。** ステレオ畳み込み2系統で左右入力を処理する。
  モノラルバスでは通常の畳み込み経路に切り替わる。
- BODYのIRはデュアルモノなので、モノ互換で位相が崩れない。
- Tune等のIR切替は約120ms間隔にまとめて最新値を取り込む。
  連続操作中も更新するが、**滑らかなピッチベンドやサンプル精度の掃引用ではない**。
  非同期読み込みの時間も必要で、120msは反映時間の上限ではない。
- ミュート／バイパスが完全にかかった時点で残響履歴を破棄する。
  解除時に古い残響を再生しないための意図的な挙動。

## IRを差し替えたいとき

低バッファ時の負荷対策として、256サンプル未満では非均一分割、
それ以上では従来の均一分割で畳み込む。どちらも追加レイテンシは0。
分割方式は再生準備時に選択する。浮動小数点の演算順により微小な出力差はある。

自分のWAVを使う場合は、エディタのBODY/SPACEの読み込み操作から選択できる。
再ビルドは不要で、ファイルのパスがDAWプロジェクトに保存される。
外部IRは30秒以内・1/2/4ch・8〜384kHz。モノラルIRは両チャンネルへ適用する。
読み取り失敗・NaN/Infなどは警告し、内蔵IRにフォールバックする。
以下は内蔵IR自体を変更する開発者向けの手順。

1. `../IR/make_ir.py` を編集して wav を作り直す
2. `.\build.ps1` で再ビルド（wavはバイナリ埋め込みなので再ビルドが要る）

埋め込むファイルは `CMakeLists.txt` の `IR_FILES` と3重ループで決まる。
増やす場合は `Source/PluginProcessor.cpp` の命名規則 / `kSpaceFiles` と
`createLayout()` の選択肢も揃えること。
