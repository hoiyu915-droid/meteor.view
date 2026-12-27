# Meteor View 1.4

用 Mac 瀏覽大型 SVG、PDF、PSD 和常見圖片，也可離線閱讀電子書與漫畫。App 以 Objective-C++ 和 AppKit 編寫，支援 Apple 晶片及 Intel。最低系統版本為 macOS 12，開發與實測環境是 Apple 晶片的 macOS 15.1。操作方式和顯示限制見 [使用說明](Resources/使用說明.txt)。

[建置方式](#建置)　·　[閱讀電子書](#閱讀電子書)　·　[檔案權限與更新](#更新與檔案取用權限)　·　[授權](#授權)

![Meteor View 資料夾樹與內附 SVG 縮圖牆](docs/browser.png)

## 閱讀電子書

在「檔案」選單選「開啟電子書範例」，即可試讀內附的七章短篇《海岸來信》。用 ⌘O 開啟自己的書，也可拖進視窗，或從資料夾縮圖牆按兩下開啟。

![內附 EPUB 的章節目錄、字級、搜尋和翻頁](docs/reader.png)

| 檔案 | 閱讀方式 |
| --- | --- |
| EPUB 2／3、FB2 | 依章節排版，插圖另頁顯示。支援 EPUB 閱讀順序、導覽與 NCX 章名 |
| TXT | 依「第一章」「第二回」或 Chapter 等標題分章。建議 UTF-8，也可讀取含 BOM 的 UTF-16，並嘗試 Big5 及 GB18030 |
| MOBI、AZW、AZW3 | 使用 libmobi 讀取無 DRM 的早期 Mobipocket 與 Kindle KF8 內容 |
| CBZ、CBR | 從 ZIP 或 RAR 按自然檔名順序看漫畫，右欄可查找頁面。可解碼的壓縮方法依 macOS 的 libarchive 而定 |

- **翻頁**　按 ←、→ 或輸入頁碼。整頁檢視時雙指左右滑動可翻頁。捏合放大後滑動會平移，按 ⌘0 回到整頁。
- **目錄**　右欄可按章名跳頁，超過五個項目時可搜尋。⌥⌘L 收合或展開。左欄仍可切換資料夾。
- **字級**　右欄 A− 和 A＋ 會重新分頁，並保留原頁開頭的文字位置。按中間的字級回到 28 pt。縮放工具只改變顯示大小。文字書的字級偏好儲存在本機。
- **輸出**　列印、複製和匯出 PNG 均針對目前這一頁。原書不會被改寫。

閱讀器以系統字型重排文字，不執行網頁腳本，也不下載外部圖片。保留基本標題、段落和常見點陣插圖。複雜 CSS、固定版面、直排、數學公式或互動內容未必能還原。需要密碼、DRM 或 KFX 的檔案請用原來的閱讀器。文字檔及 FB2 上限 32 MiB，Kindle 檔案 256 MiB，EPUB、CBZ、CBR 壓縮檔 2 GiB。另外設有解壓內容、頁數和圖片大小上限。

## 瀏覽模式

直接打開 App 可試用內附的分層 SVG 圖庫。按 ⇧⌘O 揀資料夾，或將資料夾拖到視窗。點一下選取，按兩下看大圖，Esc 回到原來的縮圖位置。⌘B 在兩種模式間切換，⌘F 搜尋檔名。支援方向鍵、分段多選、Return 開啟所選分頁、類型篩選、排序和觸控板縮放。

## 大圖與 PDF

從 Finder 打開圖片或 PDF，左邊預設顯示與瀏覽模式共用的資料夾樹，中間直接看大圖。按資料夾名稱進入縮圖牆，點箭嘴只展開子資料夾。拖動邊界調整寬度，按兩下還原。工具列左邊的側邊欄按鈕或 ⌃⌘S 可收合左欄，⌥⌘L 可獨立切換右邊的圖層。切圖和切換分頁會維持收合狀態，下次從 Finder 開檔會重新展開。顯示所在資料夾時不會自動列出同層檔案或產生縮圖。

大圖按 ←、→ 可逐張切換。從縮圖牆開圖時沿用篩選和排序，從 Finder 開圖則在第一次切換時讀取同一層資料夾，按自然檔名順序切圖。按 Esc 可在原本的縮圖牆定位目前圖片。一般圖片用 ⇧←、⇧→ 平移。PDF 用 ←、→ 翻頁，整頁顯示時也可用觸控板雙指向左滑到下一頁、向右滑到上一頁。放大時改為平移。

macOS 顯示視窗分享提示時，瀏覽及檢視兩個工具列會在提示旁增加紅黃綠按鈕。紅鍵關閉、黃鍵最小化、綠鍵最大化或還原。一般使用保留系統原生按鈕。

## 建置

需要 Mac、Xcode 或 Command Line Tools、Python 3。依下列步驟建置。

```sh
git clone https://github.com/hoiyu915-droid/meteor.view.git
cd meteor.view
./build.sh "$HOME/Downloads/MeteorView-build"
```

在輸出資料夾中開啟 `Meteor View.app`，也可以把它拖到「應用程式」。再建置時請指定一個新資料夾，或不加參數讓腳本分配暫存資料夾。

建置程序會列出新建的 App 路徑，保留舊版本。可以在後面加上新的輸出資料夾。程式使用 macOS 的 AppKit、Core Graphics、Core Text、PDFKit、ImageIO、libarchive、libxml2 和 zlib。預設建置會套用本機臨時簽署，沒有 Apple 公證。正式版不含視窗測試入口。

首次建置會從 [libmobi 0.12 官方發行頁](https://github.com/bfabiszewski/libmobi/releases/tag/v0.12) 下載原始碼，核對 SHA-256，再編譯成 App 內的動態函式庫。下載檔會留在 `~/Library/Caches/MeteorView/Build/`。如要離線建置，先備妥相同的壓縮檔，再執行 `METEOR_LIBMOBI_ARCHIVE="/路徑/libmobi-0.12.tar.gz" ./build.sh`。閱讀時毋須連線。App 不會自動取代慣用電子書程式，「全部設為預設」只涵蓋圖片和 PDF。

## 更新與檔案取用權限

macOS 會核對程式碼簽署身分。臨時簽署的版本即使用相同名稱、識別碼及路徑，重新建置後仍可能需要再授權。系統設定顯示的開關可能只適用於舊版。參閱 [Apple 的說明](https://developer.apple.com/forums/thread/678819)。

### 自己的 Mac

沒有設定憑證時，直接執行 `./build.sh` 即可在本機測試。若要多次使用同一身分，先以 `security find-identity -p codesigning` 確認鑰匙圈內已有自己的程式碼簽署憑證和私鑰。可在單次建置指定 40 位十六進位憑證指紋。

```sh
METEOR_VIEW_SIGN_IDENTITY="換成自己的憑證指紋" ./build.sh
```

亦可在 `~/Library/Application Support/Meteor/CodeSigning/identity.sha1` 只寫入一行指紋，讓之後的本機建置沿用這個身分。此檔案位於 repo 以外，請勿在專案放入私鑰或憑證備份。明確指定的環境變數優先。若設定不完整、憑證失效或找不到私鑰，腳本會停止。測試程式一律用臨時簽署。

自簽憑證只適合本機開發。首次改用另一張憑證，macOS 可能再要求授權。使用同一憑證有助系統識別更新，但無法保證日後不再顯示提示。只需授權所用資料夾，日常閱讀毋須開啟完整磁碟取用。若要向其他人發佈已編譯的 App，請先取得所需授權，再參閱 [Apple 的 Developer ID 與公證說明](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution)。

### 更新前檢查

一般建置會自動與使用者的應用程式資料夾中的 Meteor View 比較簽署要求，只建立候選版本，不會安裝。更新前可執行 `./check-update.sh "/新版所在位置/Meteor View.app"`。第二個參數可另指定已安裝的版本。回傳 0 表示符合舊版的簽署要求，3 表示不相符，其他非零值表示檢查未完成。這項檢查不代表已取得任何檔案權限。驗證授權時，請用已安裝的版本試讀同一資料夾中的測試檔案，並在重新開啟後確認結果。

## 運作方式

- BookArchive.hpp 透過系統 libarchive 讀取封裝，僅按需要取用書內資料。BookContent.hpp 整理書籍內容，BookLayout.hpp 以 Core Text 分頁，BookSidebar.inc 提供章節和字級操作。
- Main.mm、App.mm 和附帶的 inc 檔實作選單、分頁、圖層和工具列。Canvas.mm 管理縮放中心、手勢和可見範圍。
- Browser.mm 和 Browser.inc 使用 NSOutlineView 與 NSCollectionView。選取或展開時才讀取該層資料夾，使用每層各自的識別號忽略過期結果。縮圖由獨立的離線程序在背景按需繪製。只排入畫面內的項目，同時最多兩個縮圖工作。20 MiB 以上的檔案逐個處理。切換資料夾會取消舊工作。記憶體快取以路徑、大小及修改時間識別圖片，設定 96 MiB 的成本上限。
- Navigation.inc 保留每個分頁的圖片清單，切換時釋放舊的繪圖程序，遇到已開啟的圖片則切換分頁。Canvas.mm 處理精細捲動與獨立滑動事件，辨識方向、取消及慣性。WindowControls.inc 的分享期間按鈕沿用 NSWindow 的視窗動作，保留系統分享提示。
- 每份文件使用獨立的背景程序。Page.mm 經匿名管道傳送繪圖請求，Worker.mm 回傳尺寸、圖層、進度和 sRGB 像素。重複操作時只處理最新的待繪範圍。當前視窗最多保留四個程序。
- Document.hpp 以唯讀映射和 SAX 讀取 SVG。Geometry.hpp 和 Paint.hpp 建立路徑、色彩及範圍索引。Renderer.hpp 在放大時剔除可見範圍以外的圖形。遇到少量漸層、文字或圖片時，大型檔案可以保留向量索引，按原有繪製順序嵌入系統繪製的片段。共用樣式和複雜效果會使用系統 SVG 相容模式，分段重組圖層開頭、定義和物件。
- Media.hpp 讀取 PDF、TIFF 及其他點陣圖。Photoshop.hpp 依據 [Adobe Photoshop File Formats Specification](https://www.adobe.com/devnet-apps/photoshop/fileformatashtml/) 讀取一般 8 位元 RGB PSD 的圖層與色版，支援 Raw、PackBits RLE、ZIP 和 ZIP 預測。原始檢視優先使用合成圖。
- Printing.mm 使用 PDFKit 和 NSPrintOperation，圖片輸出以目前的可見圖層為準。Defaults.mm 只更改所選的具體文件類型，保留原來的程式路徑供日後還原。一般開啟 App 不會更改預設程式。

## 測試

```sh
./Tests/run.sh
LARGE=1 ./Tests/run.sh
```

首個指令建置測試版，執行路徑和相容性檢查，並在不顯示視窗的情況下測試 AppKit 操作。電子書測試會核對縮圖、章序、跳章、字級重排、圖文頁、漫畫次序及加密檔案提示。測試包括 Finder 開圖時的資料夾定位、左右欄獨立開關、分頁切換與寬度調整、360 個檔案的資料夾、側欄展開、延遲載入、返回位置、快速切換、檔名篩選和縮圖尺寸。另有同資料夾切圖、分頁重用、兩種工具列的視窗按鈕，以及五頁 PDF 的手勢模擬，涵蓋方向設定、慣性、取消和放大平移。第二個指令另產生四個各近 300 MiB 的向量檔，各有逾一百萬條實際繪製的路徑，並驗證大型縮圖、多選開啟、切換圖層、放大至 10,000 倍及測試輸出。請預留至少 2 GB 可用空間。測試結束後可移走輸出資料夾。

如要同時測試 PDF、PSD 和點陣圖，請在獨立的測試環境安裝 Pillow 11.3.0 和 psd-tools 1.11.0，執行 `MEDIA=1 LARGE=1 ./Tests/run.sh`。列印測試只會存成暫存 PDF。測試程式不傳送系統按鍵，也不會改動預設程式。

## 授權

本專案公開原始碼供檢視，目前未採用開源授權。作者保留自製程式碼與範例的著作權。除適用法律和 GitHub 服務條款允許的範圍外，其他使用、修改或再散布請先取得作者同意。

[libmobi](https://github.com/bfabiszewski/libmobi) 由 Bartek Fabiszewski 等人開發，按 LGPL 3.0 或更新版本提供。腳本從上游取得其原始碼，獨立建置動態函式庫，並在 App 的 Resources 放入該庫的授權。上述自製程式碼的權利聲明不改變第三方元件的授權。
