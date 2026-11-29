# ESP32 Servo Web Controller & Near-Range Radar
**MH-ET LIVE (ESP32 MiniKit)** を使った、ブラウザで操作・表示できる2つのスケッチ集です。

| スケッチ | 内容 |
| --- | --- |
| [`servo_web`](./servo_web) | ESP32 上の Web サーバーに接続したブラウザから、サーボの角度(0〜180°)を操作する |
| [`radar_web`](./radar_web) | サーボ先端に取り付けた超音波距離センサー(HC-SR04)で走査し、近距離レーダーとしてブラウザに表示する |

外部ライブラリは `ESP32Servo` のみで、HTML/JavaScript はすべてスケッチ内に埋め込まれているため、ESP32 単体で動作します。

<img width="603" height="667" alt="IMG_2644" src="https://github.com/user-attachments/assets/0b25d459-a267-4f74-83c4-7b7b7cde908f" />

<img width="603" height="729" alt="IMG_2643" src="https://github.com/user-attachments/assets/deb91ed7-4789-4357-a700-99ddc348645b" />


### servo_web
- スライダーと 0° / 90° / 180° ボタンでサーボを操作
- スマートフォンにも対応したレスポンシブ画面
- 連続操作時も通信が詰まらないよう、最新の値のみ送信

### radar_web
- **開始 / 終了ボタン**でレーダー走査をブラウザから制御
- 半円のレーダー画面に距離リング(50cm刻み)と角度線を表示
- 検出点を距離に応じて色分け
  - 🟦 **水色**: 100cm 以上
  - 🟨 **黄色**: 50cm 以上 100cm 未満
  - 🟥 **赤**: 50cm 未満
- 検出点は時間とともに薄くなり、最新の走査結果が見やすい
- 各角度で3回測定し、中央値を採用してノイズを低減
- 現在角度・走査状態・最短距離を数値でも表示

## 必要なもの

### ハードウェア
- MH-ET LIVE ESP32 MiniKit (ESP32 Dev Module 互換ボードでも可)
- サーボモーター (SG90 など)
- HC-SR04 超音波距離センサー (radar_web のみ)
- 抵抗 1kΩ と 2kΩ 各1本 (HC-SR04 の ECHO 分圧用)
- ブレッドボード、ジャンパーワイヤー
- 5V 電源 (サーボの負荷が大きい場合は外部電源を推奨)

### ソフトウェア
- [Arduino IDE](https://www.arduino.cc/en/software) 2.x
- ESP32 ボードパッケージ (Espressif Systems)
- ライブラリ: [ESP32Servo](https://github.com/madhephaestus/ESP32Servo) (ライブラリマネージャーからインストール)

## 配線

### servo_web

| サーボ | MH-ET LIVE |
| --- | --- |
| GND (茶/黒) | GND |
| VCC (赤) | 5V |
| 信号 (橙/黄) | GPIO18 |

### radar_web

サーボの配線は上記と同じです。HC-SR04 を追加します。

| HC-SR04 | MH-ET LIVE |
| --- | --- |
| VCC | 5V |
| GND | GND |
| TRIG | GPIO5 |
| ECHO | GPIO19 (**分圧回路を経由**) |

> ⚠️ **注意:** HC-SR04 の ECHO ピンは 5V を出力します。ESP32 の GPIO は 3.3V 入力のため、必ず分圧してください。
>
> ```
> ECHO --[1kΩ]--+--[2kΩ]-- GND
>               |
>             GPIO19
> ```

センサーはサーボの先端(ホーン)に固定し、サーボと一緒に首振りさせます。サーボの GND は ESP32 と必ず共通にしてください。外部電源を使う場合も GND を共通にします。

## セットアップ

1. このリポジトリをクローンします。
   ```bash
   git clone https://github.com/<your-name>/<repository>.git
   ```
2. Arduino IDE で使用するスケッチフォルダ内の `.ino` を開きます。
   - `servo_web/servo_web.ino`
   - `radar_web/radar_web.ino`
3. ボードに **ESP32 Dev Module** を選択します。
4. スケッチ冒頭の Wi-Fi 設定を書き換えます。
   ```cpp
   const char* WIFI_SSID = "YOUR_SSID";
   const char* WIFI_PASS = "YOUR_PASSWORD";
   ```
5. ボードに書き込みます。

> 🔒 Wi-Fi のパスワードを書き込んだスケッチを、そのままコミット・公開しないでください。

## 使い方

1. 書き込み後、シリアルモニタ (115200 bps) にIPアドレスが表示されます。
2. 同じ Wi-Fi に接続した PC やスマートフォンのブラウザで次のどちらかを開きます。

| スケッチ | URL |
| --- | --- |
| servo_web | `http://servo.local/` または `http://<表示されたIP>/` |
| radar_web | `http://radar.local/` または `http://<表示されたIP>/` |

> `.local` 名(mDNS)は、OS やネットワーク環境によって使えない場合があります。その場合は IP アドレスで接続してください。

3. **servo_web**: スライダーやボタンで角度を指定します。
4. **radar_web**: 「開始」でサーボが 0〜180° を往復しながら測定し、「終了」で停止します。

## HTTP API

### servo_web

| エンドポイント | 説明 |
| --- | --- |
| `GET /` | 操作画面 |
| `GET /set?angle=<0-180>` | サーボ角度を設定 |
| `GET /get` | 現在の角度を取得 |

### radar_web

| エンドポイント | 説明 |
| --- | --- |
| `GET /` | レーダー画面 |
| `GET /start` | 走査を開始 |
| `GET /stop` | 走査を停止 |
| `GET /data` | 走査データを JSON で取得 |

`/data` のレスポンス例:

```json
{"run":1,"angle":45,"max":200,"step":3,"d":[-1,-1,120,118,95,-1]}
```

`d` は角度ごとの距離(cm)の配列で、角度は `index × step` です。`-1` は反射なし(範囲外)を表します。

## 設定の変更

### radar_web (スケッチ冒頭)

| 定数 | 初期値 | 説明 |
| --- | --- | --- |
| `STEP_DEG` | 3 | 角度の刻み。小さいほど精細だが走査は遅くなる |
| `SETTLE_MS` | 90 | サーボが安定するまでの待ち時間 (ms) |
| `MAX_CM` | 200 | 表示する最大距離 (cm) |
| `SERVO_MIN_US` / `SERVO_MAX_US` | 500 / 2400 | サーボのパルス幅 (SG90 向け) |

検出点の色や距離のしきい値は、HTML内の JavaScript 関数 `distColor` で変更できます。

## トラブルシューティング

- **Wi-Fi に接続できない**: SSID とパスワードを確認してください。ESP32 は 2.4GHz 帯のみ対応です。
- **サーボが震える・ボードが再起動する**: 電源容量が不足している可能性があります。サーボに外部5V電源を使い、GND を共通にしてください。
- **サーボの可動範囲がずれる**: `SERVO_MIN_US` / `SERVO_MAX_US` を調整してください。
- **距離が常に検出されない / 不安定**: ECHO の分圧回路、TRIG/ECHO のピン番号、センサーの 5V 電源を確認してください。
- **細い物体や斜めの壁が検出されない**: 超音波は指向性が約15〜30°あり、反射角度によっては戻ってきません。センサーの特性です。

## セキュリティに関する注意

このアプリには認証機能がありません。同じネットワーク内の誰でも操作できます。インターネットに直接公開(ポート開放など)することは推奨しません。外部から使う場合は VPN などを利用してください。

## ライセンス

[MIT License](./LICENSE) のもとで公開しています。
