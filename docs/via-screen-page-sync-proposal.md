# VIA「Current page」與實體 OLED 換頁同步設計（Issue 5）

狀態：**已定案採方案 A（VIA 低頻輪詢）**。方案 A 不需要修改韌體或 USB protocol，
只需 VIA 端（fork-owned Dynamic 檔）改動。本文件是交給 VIA session owner 的實作規格；
韌體 session 不直接修改 `hw75-via`。

行號基準：`hw75-via` main `99972e8`；`hw75-zmk-config` `d2af1e1` + 本次未 commit 修正
（`config/drivers/display/ssd16xx.c` 的 `gate_line_width`）。

## 問題

實體長按按鈕會在 Dynamic 端直接換頁：

- `screen_app_handle_long_press()`
  （`config/boards/arm/hw75_dynamic/app/screen/screen_app.c:212`）
- → `screen_app_set_page()`（`screen_app.c:149`）
- → `screen_config_page_set()`（`app/screen/screen_config.c:198`）

OLED 立即切換，且頁碼同步寫入 NVS（`app/screen/page`，`screen_config.c:217`）。

VIA 端只在建立 session 時讀一次 `SCREEN_GET_CONFIG`（Action 13）：

- `src/utils/dynamic-resource-host.ts` 的 `bindResource` 以 `started` 旗標保證
  `ensureLoaded()` 整個 session 只呼叫一次。
- 之後只有 VIA 自己送出 `SCREEN_SET_CONFIG`（Action 14）時，回覆中的 `ScreenConfig`
  才會順便更新頁碼。
- 因此使用實體按鈕換頁後，VIA 的「Current page」選單與頁面卡片的「Current」標記
  會停在舊值，直到重新連線。

## 決策

採 **方案 A：VIA 在 Screen 分頁可見時低頻輪詢 `driver.screen.getConfig()`**，
透過既有的 `updates` WriteQueue 協調。

理由：
- 不改 `usb_comm.proto`、不改韌體、不影響舊版 VIA/其他 host 工具。
- 不需改 VIA upstream 核心或 `zmkx-channel.ts` 的請求/回覆狀態機（方案 B 需要）。
- 實體換頁是低頻事件，2–3 秒延遲可接受；輪詢只在 Screen 分頁開啟且視窗可見時發生。

## 方案 A 實作規格（VIA-only）

### 韌體前提（已成立，不需改）

- `handle_screen_get_config()`
  （`config/app/usb_comm/handler/handler_screen.c:48`）只呼叫 `fill_screen_config()`
  （同檔 `:15`）讀取目前值後回覆；**沒有 NVS 寫入、沒有 OLED 更新、沒有喚醒螢幕，
  也沒有動到 E-Ink**，可安全輪詢。
- 回覆中的 `page` 來自 `screen_config_page_get()`，實體換頁後即為新值；
  `page_order`、`page_disabled`、`language`、`vu_style_id` 等欄位同樣是最新值。
- 請求/回覆由 usb_comm thread 序列化處理（`config/app/usb_comm/usb_comm_proto.c`），
  輪詢不會與其他 request 交錯；E-Ink 更新只在 E-Ink 分頁發生
  （Screen 分頁此時 unmount），不重疊。
- 目前 release 韌體 `.artifact/hw75_dynamic_B_screen.uf2`
  （SHA-256 `7B548185F4B0F2EC9F6C702C11FC53052C07934786CF533B47DBFBD495BDB2F7`）
  即可支援，**不需要為 Issue 5 重新編韌體**。

### VIA 修改：只改 `src/components/panes/dynamic-screen.tsx`

現況（`99972e8`）：
- `dynamic-screen.tsx:126`：`const {resource, updates} = useScreenConfig(host);`
- `dynamic-screen.tsx:127`：`styleOperation = useDynamicOperation(resource, {...})`
- `dynamic-screen.tsx:130`：
  `layoutOperation = useDynamicOperation(resource, {queue: updates, ...})`
- `dynamic-screen.tsx:177`：`resolveCurrentPage(config?.page, enabledPages)`
- `dynamic.tsx:141`：
  `{activeTab === 'screen' && (<DynamicScreenTab driver={dynamic} host={host} />)}`
  （分頁離開即 unmount）

建議改動（新增一個 operation + 一個 effect，其他邏輯不動）：

```tsx
const SCREEN_SYNC_INTERVAL_MS = 2500;

// 與 layoutOperation 相同，把輪詢讀取排進 updates queue 的 runExclusive：
// 先 flush 待送寫入；若等待回覆期間使用者又編輯（送出新寫入），
// 這次輪詢結果會被當成 stale 丟棄，不會蓋回舊的 optimistic 值。
const syncOperation = useDynamicOperation(resource, {
  queue: updates,
  errorMessage: 'Cannot refresh screen settings.',
  errorSink: 'operation',
});

useEffect(() => {
  const sync = () => {
    if (document.visibilityState !== 'visible' || resource.loading) return;
    if (layoutOperation.busy || styleOperation.busy) return;
    void syncOperation.run(() => driver.screen.getConfig());
  };

  sync();
  const timer = setInterval(sync, SCREEN_SYNC_INTERVAL_MS);
  const onVisibility = () => {
    if (document.visibilityState === 'visible') sync();
  };
  document.addEventListener('visibilitychange', onVisibility);

  return () => {
    clearInterval(timer);
    document.removeEventListener('visibilitychange', onVisibility);
  };
}, [driver, resource, syncOperation, layoutOperation, styleOperation]);
```

搭配的既有機制（不需要新增 API）：
- `useDynamicOperation`（`src/utils/dynamic-resource.ts:490`）預設 `singleFlight`，
  前一輪 poll 未完成時新 tick 直接略過。
- `runTask`（`dynamic-resource.ts:257`）會透過 `runExclusive`
  （`src/utils/write-queue.ts:88`）送出讀取，結果再經 `runVersion` / `lifecycle`
  檢查才 `setValue`。
- `errorSink: 'operation'` 讓輪詢失敗（例如逾時）只留在 `syncOperation.error` 快照，
  不會把錯誤橫幅蓋到整個 Screen 分頁；上一次成功的 config 保留。
  若 owner 想提示，可另外渲染 `syncOperation.error`。
- 分頁 unmount 會清掉 interval；再次進入 Screen 分頁時 effect 立即 `sync()`，
  補回離開期間的換頁（修掉目前「同 session 只 load 一次」的 stale）。
- `visibilitychange` 只負責在視窗重新可見時立刻補一次；隱藏期間 interval 空轉
  會直接 return，不送 HID。

邊界情況：
- **使用者正在拖拉頁面順序**：`layoutOperation.busy` 為 true 時不觸發輪詢；
  若剛好已在飛行中，`updates` 版本已因 `queue()` 變動，stale 回覆被丟棄。
- **拖拉滑桿（heat half-life / WPM window）**：`updates.queue()` 會 bump version，
  輪詢結果若在編輯期間回來會被丟棄；輪詢 tick 若剛好 flush 了 debounce 中的
  pending 寫入，只是讓該次寫入提早 ≤100 ms 送出，數值與順序不變
  （exchange channel 序列化）。
- **頁面被實體按鈕切到停用頁**：`resolveCurrentPage` 已有 fallback，不需改。
- **`SCREEN_GET_CONFIG` 回覆欄位較多**：約 40–55 bytes（1 個 request +
  1–2 個 63-byte HID report），2.5 秒一次可忽略；只有 Screen 分頁可見時才送。
- **斷線 / session abort**：operation 與 queue 都檢查 signal，元件卸載或 abort 後
  不再送 request；既有 session 錯誤處理不變。
- **Demo 模式**：driver 相同介面，無特別處理。

### 驗證

1. `bunx tsc --noEmit`、`bun test`、`bun run build`。
2. 實機（HW-75 Dynamic + 現有 release 韌體）：
   - 連線後開 Screen 分頁，記下 Current page。
   - 按實體長按鍵換頁 → 3 秒內 Current page 選單與「Current」卡片標記更新，
     console 無錯誤。
   - 開著 Screen 分頁連續操作頁面順序/滑桿 → 不出現數值彈回或閃爍；
     device 實際設定有生效。
   - 切到其他分頁 → HID 不再有 `GET_CONFIG` 流量；切回 Screen → 立即刷新。
   - 視窗最小化/背景 → 停止輪詢；回到前景 → 立即刷新。
   - 輪詢途中拔掉裝置 → 維持既有斷線錯誤處理，無 unhandled rejection。
3. 不需動 protocol 或韌體；E-Ink 上傳流程不受影響（不同分頁、不同 unmount 生命週期）。

### 風險與取捨

- 最壞情況換頁後 2.5 秒畫面才同步（可把 interval 調到 2000–3000 ms）。
- 輪詢會在 pending 寫入的 debounce 期間提早 flush 該寫入（行為仍正確）。
- 若未來同時要同步其他「非 VIA 寫入造成」的裝置狀態，輪詢會變成每個狀態一組；
  那時再考慮方案 B 的通用事件通道。

## 方案 B（備選：韌體主動推送；目前不採用）

只有在需要即時、零輪詢且願意承擔 protocol 擴充與通道改寫時才做。
以下為決策所需的完整規格。

### 新增 additive protocol（`config/proto/usb_comm.proto`）

```proto
enum Action {
    // ...現有 0..15 不變
    SCREEN_SUBSCRIBE_PAGE = 16; // H2D：host 明確表示支援且要求頁面事件
    SCREEN_PAGE_EVENT = 17;     // D2H：非請求事件（unsolicited）
}

message MessageH2D {
    // ...現有 payload tags 2..11 不變
    ScreenSubscribe screen_subscribe = 12;
}

message MessageD2H {
    // ...現有 payload tags 2..12 不變
    ScreenPageEvent screen_page_event = 13;
}

message ScreenSubscribe {
    required bool enable = 1;
}

message ScreenPageEvent {
    required uint32 page = 1;
}

message Version {
    message Features {
        // ...現有 fields 1..16 不變
        optional bool screen_page_events = 17;
    }
}
```

- 舊版 VIA 永遠不會送 `SCREEN_SUBSCRIBE_PAGE`，因此 firmware 預設絕不主動推播，
  舊 host 零影響（這是方案 B 可行的前提；不要無條件推播，`zmkx-channel.ts` 的
  `performExchange` 會在等待回覆時把非預期 report 當成回覆資料，造成 `invalidReply`）。

### 韌體修改位置

1. `config/proto/usb_comm.proto`：如上的 additive 欄位。
2. `config/app/usb_comm/handler/handler_screen.c`：新增 `SCREEN_SUBSCRIBE_PAGE`
   handler，設定 in-memory `screen_page_events_enabled`（不可寫 NVS）；
   回覆 `screen_config_result`。並在 `handler_version.c` 設定
   `features.screen_page_events = true`。
3. 清除時機：在 USB disconnect / 重新枚舉時（或每個 `VERSION` request 時）把 flag
   清為 false，避免同一次開機內前一個新 VIA 訂閱過、之後換舊 VIA 連上仍收到事件。
4. 事件來源：`screen_config_page_set()`（`screen_config.c:198`）在
   `unchanged == false` 時 raise 新事件（例如 `app_screen_page_changed`，
   宣告於 `app/include/app/events/`，實作 `ZMK_EVENT_IMPL`）。
5. 推播：listener 檢查 flag 後把事件排給 usb_comm thread（不能用 LVGL/display
   thread 直接呼叫 `usb_comm_hid_send()`）；在 `usb_comm_proto.c` 用
   mutex/serialized queue 包住整個「encode + 多個 HID report」流程，確保主動事件
   不會插進某個 request 回覆的 report 中間。
6. `usb_comm_hid_send()` 的 `hid_sem` 與 `tx_buf` 是 static
   （`config/app/usb_comm/usb_comm_hid.c`），並發存取必須序列化。

### VIA 端需要的能力（若採方案 B）

- `src/utils/zmkx-channel.ts`：`performExchange` 目前只認「第一個完整 delimited
  message 就是回覆」；需改為持續解析 delimited messages 並依 action 分流：
  符合目前 request 的才是回覆，`SCREEN_PAGE_EVENT` 分派給事件 listener
  （在等待回覆期間亦然）。
- `src/utils/zmkx-webhid.ts` / channel port：事件分派需要整個 session 持續存在的
  subscription，而不是每次 exchange 才訂閱。
- `src/utils/zmkx-protocol.ts`：`screenSubscribePage(enable)` request、
  `checkScreenPageEventReply`、以及解析事件 body 的函式。
- `src/utils/zmkx-driver.ts`：feature-gated 的 `screen.subscribePageEvents(listener)`。
- `src/utils/dynamic-resource-host.ts`：收到頁面事件時
  `host.screen.resource.setValue(v => v ? {...v, page} : v)`；若當下 `updates`
  有 pending 寫入則略過或留給下一次回覆修正。

### 為何仍建議方案 A

- 方案 A 只需一個檔案、一個 operation、一個 effect，無 protocol 相容性風險。
- 方案 B 需要同時改 proto（firmware 重編）、usb_comm 併發序列化、以及 VIA 通道層
  的 delimiter parsing 狀態機；換來的只是 2.5 秒 → 即時的差距，而換頁是低頻操作。

## 方案 C（不建議，可視為方案 A 的降級版）

只在分頁開啟、window `focus`、`visibilitychange` 時補讀一次，不用計時器。
實作更少，但使用者停在 Screen 分頁按實體按鈕時仍會 stale，不能算完成 Issue 5。
