# ESP32-C3 + INA226 電壓讀取器

量測 0～36 V 直流電壓，每秒 10 筆，同時有兩種輸出：

- **USB：**序列埠輸出 CSV。
- **網頁：**即時數值和圖表（30 秒、2 分鐘、10 分鐘），並可校正和設定 WiFi。

兩者互不影響，USB 沒有人讀取時資料會直接丟棄，不會卡住量測。

## 接線

| INA226 | 接到 |
|---|---|
| VCC | ESP32-C3 的 3.3V（不要接 5V） |
| GND | ESP32-C3 的 GND，並與待測電路共地 |
| SCL | GPIO3 |
| SDA | GPIO4 |
| VBUS / VBS | 待測電壓正端 |
| A1、A0 | 決定 I2C 位址。目前的模組是 0x44（A1=VCC、A0=GND）；都接 GND 則是 0x40 |
| IN+、IN− | 一起接 GND |

- VBUS 不可超過 36 V，也不可接負電壓。
- 模組通常已內建 I2C 上拉電阻。裸晶片需在 SCL、SDA 各加 4.7 kΩ 到 3.3V。

## 編譯與燒錄

依板子的 USB 接法選環境（在裝置管理員中，VID 為 `303A` 的就是 `c3_usb`）：

| 環境 | 適用板子 |
|---|---|
| `c3_usb`（預設） | USB 直接接 C3：SuperMini、XIAO、C3-Zero 等 |
| `c3_uart` | 有 CP2102 / CH340 晶片：DevKitM-1、DevKitC-02 等 |

```powershell
python -m platformio run -e c3_usb -t upload -t monitor
```

如果燒錄成功但序列埠沒有任何輸出，多半是選錯環境，換另一個再燒一次。
如果無法進入燒錄，按住 BOOT 再按一下 RESET。

## 網頁與 WiFi

開機後先連儲存的 WiFi，20 秒連不上（或還沒設定過）就開 AP：

| 項目 | 預設值 |
|---|---|
| AP 名稱 | `VoltageReader-` 加 MAC 末四碼 |
| AP 密碼 | `voltage123`（在 `include/config.h` 修改） |
| AP 網址 | http://192.168.4.1 |
| 連上 WiFi 後的網址 | http://voltage-reader.local 或裝置的 IP |

- 忘記網址時，在序列埠監看視窗按 Enter，會印出目前的 WiFi 狀態和網址。
- 新的 WiFi 連上後才會儲存，密碼輸入錯誤不會蓋掉原本的設定。
- 開了 AP 之後，只要沒有人連著，每 60 秒會再試一次儲存的 WiFi。
- ESP32-C3 只支援 2.4 GHz。
- 網頁沒有登入功能，同一個網路上的人都能查看和更改設定，請不要開放到網際網路。

## USB 輸出

```
# ESP32-C3 INA226 voltage reader
time_ms,voltage_V,status
# Send Enter to show the web address
# INA226 ready at 0x44
1132,12.0475,OK
1232,12.0488,OK
```

`#` 開頭是診斷訊息。讀取失敗時電壓欄留空，不會輸出 0。

| status | 意義 |
|---|---|
| `OK` | 正常 |
| `OVER_RANGE` | 超過 36 V，請立即移除待測電壓 |
| `NOT_READY` | 這次沒有新的轉換結果 |
| `I2C_ERROR` | 感測器沒有回應，每 2 秒自動重試 |
| `WRONG_ID` | 該位址的晶片不是 INA226 |
| `DEVICE_RESET` | 感測器曾斷電，會自動重新初始化 |

## 校正

在網頁的「校正」分頁：

1. 接上穩定的電壓，用電表量模組的 VBUS 和 GND。
2. 輸入電表讀值，按「加入這一點」。
3. 想更準確，就換一個相差 1 V 以上的電壓再加一點。
4. 按「套用並儲存」。按錯可以馬上按「復原」。

電壓 = 校正前讀值 × 比例 + 偏移。只有一點時只調比例；兩點以上會一起算出比例和偏移。

校正值和 WiFi 設定存在 Flash，斷電或重新燒錄都會保留。「恢復預設值」會回到
`include/config.h` 的 `kDefaultGain` 和 `kDefaultOffsetV`。**換感測器模組後要重新校正。**

## 程式結構

| 檔案 | 內容 |
|---|---|
| `include/config.h` | 腳位、位址、取樣間隔、WiFi 和校正預設值 |
| `src/ina226.*` | INA226 驅動 |
| `src/sampler.*` | 量測工作和 USB 輸出 |
| `src/wifi_manager.*` | WiFi 連線和 AP 切換 |
| `src/web_server.*` | 網頁和 API |
| `src/settings.*` | Flash 儲存 |
| `web/index.html` | 網頁介面，編譯時內嵌到韌體 |
