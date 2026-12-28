#pragma once

#include <array>
#include <cstddef>

namespace I18n
{
enum class Language { English, SimplifiedChinese, TraditionalChinese, Japanese, Korean };

struct LanguageOption
{
    const wchar_t* tag;
    const wchar_t* name;
};

inline constexpr std::array languages{
    LanguageOption{ L"en", L"English" },
    LanguageOption{ L"zh-Hans", L"简体中文" },
    LanguageOption{ L"zh-Hant", L"繁體中文" },
    LanguageOption{ L"ja", L"日本語" },
    LanguageOption{ L"ko", L"한국어" }
};

struct Text
{
    const wchar_t* en;
    const wchar_t* zhHans = nullptr;
    const wchar_t* zhHant = nullptr;
    const wchar_t* ja = nullptr;
    const wchar_t* ko = nullptr;

    constexpr const wchar_t* operator[](Language language) const
    {
        const std::array variants{ en, zhHans, zhHant, ja, ko };
        const auto translation = variants[static_cast<std::size_t>(language)];
        return translation && *translation ? translation : en;
    }
};

inline constexpr Text settings{ L"ShiroLauncher Settings", L"ShiroLauncher 设置", L"ShiroLauncher 設定", L"ShiroLauncher 設定", L"ShiroLauncher 설정" };
inline constexpr Text appearance{ L"Appearance", L"外观", L"外觀", L"外観", L"모양" };
inline constexpr Text interaction{ L"Interaction", L"交互", L"互動", L"操作", L"동작" };
inline constexpr Text settingsNavLabel{ L"Settings", L"设置", L"設定", L"設定", L"설정" };
inline constexpr Text appearanceIntro{ L"Choose the colors and language used in ShiroLauncher.", L"调整 ShiroLauncher 的配色、窗口材质和显示语言。", L"調整 ShiroLauncher 的配色、視窗材質和顯示語言。" };
inline constexpr Text interactionIntro{ L"Choose how the launcher opens and behaves.", L"设置启动器的唤出方式和日常行为。", L"設定啟動器的喚出方式和日常行為。" };
inline constexpr Text visualStyle{ L"Display and preferences", L"显示与偏好", L"顯示與偏好" };
inline constexpr Text launcherBehavior{ L"Launcher behavior", L"启动器行为", L"啟動器行為" };
inline constexpr Text themeDetail{ L"Choose a built-in preset or a custom palette.", L"选择内置预设或自定义配色。", L"選擇內建預設或自訂配色。" };
inline constexpr Text backdropDetail{ L"Choose the background material of the search window.", L"选择搜索窗口的背景材质。", L"選擇搜尋視窗的背景材質。" };
inline constexpr Text themesDetail{ L"Manage your INI theme files.", L"管理自定义主题的 INI 文件。", L"管理自訂佈景主題的 INI 檔案。" };
inline constexpr Text languageDetail{ L"Set the language of menus and labels.", L"更改菜单和界面文案的语言。", L"更改選單和介面文字的語言。" };
inline constexpr Text deepSeekDetail{ L"Stored with Windows encryption on this device. Used only with DeepSeek.", L"使用 Windows 加密保存在本机，仅用于 DeepSeek。", L"使用 Windows 加密儲存在本機，僅用於 DeepSeek。" };
inline constexpr Text hotkeyDetail{ L"Show or hide the launcher from any app.", L"在其他应用中也能唤出或收起搜索框。", L"在其他應用程式中也能喚出或收起搜尋框。" };
inline constexpr Text blurDetail{ L"Keep the search bar out of the way when switching apps.", L"切换到其他窗口时自动收起搜索框。", L"切換到其他視窗時自動收起搜尋框。" };
inline constexpr Text clearDetail{ L"Start with an empty search box each time.", L"下次唤出时从空白搜索框开始。", L"下次喚出時從空白搜尋框開始。" };
inline constexpr Text iconsDetail{ L"Show app and website icons next to results.", L"在结果中显示应用和网页图标。", L"在結果中顯示應用程式和網頁圖示。" };
inline constexpr Text startupDetail{ L"Start this version automatically when you sign in. Its path is updated automatically.", L"登录 Windows 时自动启动当前版本，并自动更新启动路径。", L"登入 Windows 時自動啟動目前版本，並自動更新啟動路徑。" };
inline constexpr Text languageLabel{ L"Language", L"语言", L"語言", L"言語", L"언어" };
inline constexpr Text deepSeekKey{ L"DeepSeek API key", L"DeepSeek API 密钥", L"DeepSeek API 金鑰" };
inline constexpr Text fileHint{ L"Type a file or folder name", L"输入文件或文件夹名称", L"輸入檔案或資料夾名稱" };
inline constexpr Text findingFiles{ L"Searching for files…", L"正在搜索文件…", L"正在搜尋檔案…" };
inline constexpr Text noFiles{ L"No matching files or folders found", L"未找到匹配的文件或文件夹", L"找不到符合的檔案或資料夾" };
inline constexpr Text translateHint{ L"Type to translate automatically", L"输入文字，停顿后自动翻译", L"輸入文字，停頓後自動翻譯" };
inline constexpr Text translatingMyMemory{ L"Translating with MyMemory…", L"正在使用 MyMemory 翻译…", L"正在使用 MyMemory 翻譯…" };
inline constexpr Text myMemoryFailed{ L"MyMemory could not translate this text. Try a shorter query or try again later.", L"MyMemory 翻译失败，请缩短文字或稍后重试。", L"MyMemory 翻譯失敗，請縮短文字或稍後再試。" };
inline constexpr Text translating{ L"Translating with DeepSeek…", L"正在使用 DeepSeek 翻译…", L"正在使用 DeepSeek 翻譯…" };
inline constexpr Text translateFailed{ L"Translation failed. Check your connection or API key.", L"翻译失败，请检查网络或 API 密钥。", L"翻譯失敗，請檢查網路或 API 金鑰。" };
inline constexpr Text copyTranslation{ L"Press Enter to copy", L"按回车复制译文", L"按 Enter 複製譯文" };
inline constexpr Text copyFailed{ L"Could not copy the result.", L"无法复制结果。", L"無法複製結果。", L"結果をコピーできませんでした。", L"결과를 복사할 수 없습니다." };
inline constexpr Text calculatorHint{ L"Enter an expression, for example 1+2 or pow(2,3)", L"输入算式，例如 1+2 或 pow(2,3)", L"輸入算式，例如 1+2 或 pow(2,3)" };
inline constexpr Text calculatorSyntax{ L"Check the expression, for example 2^3 or sqrt(16)", L"请检查算式，例如 2^3 或 sqrt(16)", L"請檢查算式，例如 2^3 或 sqrt(16)" };
inline constexpr Text calculatorUndefined{ L"The result is undefined or out of range.", L"结果无定义或超出范围。", L"結果無定義或超出範圍。" };
inline constexpr Text copyNumber{ L"Press Enter to copy the result", L"按回车复制结果", L"按 Enter 複製結果", L"Enter で結果をコピー", L"Enter를 눌러 결과 복사" };
inline constexpr Text copyNumberFailed{ L"Could not copy the result.", L"无法复制计算结果。", L"無法複製計算結果。" };
inline constexpr Text theme{ L"Theme", L"主题", L"佈景主題", L"テーマ", L"테마" };
inline constexpr Text light{ L"Light", L"浅色", L"淺色", L"ライト", L"밝게" };
inline constexpr Text dark{ L"Dark", L"深色", L"深色", L"ダーク", L"어둡게" };
inline constexpr Text material{ L"Material", L"背景材质", L"背景材質", L"背景の素材", L"배경 효과" };
inline constexpr Text solid{ L"Solid", L"纯色", L"純色", L"単色", L"단색" };
inline constexpr Text mica{ L"Mica", L"云母", L"雲母", L"マイカ", L"운모" };
inline constexpr Text acrylic{ L"Acrylic", L"亚克力", L"壓克力", L"アクリル", L"아크릴" };
inline constexpr Text customThemes{ L"Custom themes", L"自定义主题", L"自訂佈景主題", L"カスタムテーマ", L"사용자 지정 테마" };
inline constexpr Text openFolder{ L"Open folder", L"打开文件夹", L"開啟資料夾", L"フォルダーを開く", L"폴더 열기" };
inline constexpr Text hotkey{ L"Hotkey", L"快捷键", L"快速鍵", L"ショートカットキー", L"단축키" };
inline constexpr Text hideOnBlur{ L"Hide when focus leaves the launcher", L"失去焦点时隐藏", L"失去焦點時隱藏", L"フォーカスが外れたら隠す", L"포커스를 잃으면 숨기기" };
inline constexpr Text clearOnHide{ L"Clear search when the launcher hides", L"隐藏时清空搜索", L"隱藏時清除搜尋內容", L"隠すときに検索欄をクリア", L"숨길 때 검색어 지우기" };
inline constexpr Text showIcons{ L"Show app icons", L"显示应用图标", L"顯示應用程式圖示", L"アプリのアイコンを表示", L"앱 아이콘 표시" };
inline constexpr Text startup{ L"Start ShiroLauncher when I sign in", L"登录 Windows 时启动 ShiroLauncher", L"登入 Windows 時啟動 ShiroLauncher", L"Windows サインイン時に起動", L"Windows 로그인 시 실행" };
inline constexpr Text cancel{ L"Cancel", L"取消", L"取消", L"キャンセル", L"취소" };
inline constexpr Text save{ L"Save changes", L"保存更改", L"儲存變更", L"変更を保存", L"변경 사항 저장" };
inline constexpr Text pressHotkey{ L"Press a shortcut", L"按下组合键", L"按下組合鍵", L"キーの組み合わせを入力", L"키 조합을 누르세요" };
inline constexpr Text resetHotkey{ L"Restore default", L"恢复默认", L"恢復預設", L"既定に戻す", L"기본값 복원" };
inline constexpr Text searchSettings{ L"Search settings", L"搜索设置", L"搜尋設定", L"設定を検索", L"설정 검색" };
inline constexpr Text noSettingsFound{ L"No settings match your search.", L"没有匹配的设置。", L"沒有符合的設定。", L"一致する設定がありません。", L"일치하는 설정이 없습니다." };
inline constexpr Text space{ L"Space", L"空格", L"空白鍵", L"スペース", L"스페이스" };
inline constexpr Text invalidHotkey{
    L"Choose a key with Alt, Ctrl or Shift. Windows reserves F12.",
    L"请选择含 Alt、Ctrl 或 Shift 的组合键。F12 由 Windows 保留。",
    L"請選擇包含 Alt、Ctrl 或 Shift 的組合鍵。F12 由 Windows 保留。",
    L"Alt、Ctrl、Shift のいずれかと組み合わせてください。F12 は Windows の予約キーです。",
    L"Alt, Ctrl 또는 Shift와 함께 사용할 키를 선택하세요. F12는 Windows 예약 키입니다." };
inline constexpr Text hotkeyUnavailable{
    L"That shortcut could not be registered. Choose a different combination.",
    L"无法注册该快捷键。请选择其他组合键。", L"無法註冊此快速鍵。請選擇其他組合鍵。",
    L"ショートカットを登録できませんでした。別の組み合わせを選んでください。",
    L"단축키를 등록할 수 없습니다. 다른 키 조합을 선택하세요." };
inline constexpr Text saveFailed{ L"Could not save settings in Local AppData.", L"无法将设置保存到 Local AppData。", L"無法將設定儲存至 Local AppData。", L"Local AppData に設定を保存できませんでした。", L"Local AppData에 설정을 저장할 수 없습니다." };
inline constexpr Text startupFailed{
    L"Other settings were saved. Windows startup could not be updated.",
    L"其他设置已保存，但无法更新登录自启。", L"其他設定已儲存，但無法更新登入時啟動。",
    L"ほかの設定は保存されました。サインイン時の起動設定を更新できませんでした。",
    L"다른 설정은 저장되었지만 로그인 시 실행 설정을 업데이트할 수 없습니다." };
inline constexpr Text themesFolderFailed{ L"Could not open the themes folder.", L"无法打开主题文件夹。", L"無法開啟佈景主題資料夾。", L"テーマフォルダーを開けませんでした。", L"테마 폴더를 열 수 없습니다." };
inline constexpr Text hideLauncher{ L"Hide search window", L"隐藏搜索窗口", L"隱藏搜尋視窗", L"検索ウィンドウを隠す", L"검색 창 숨기기" };
inline constexpr Text openSettings{ L"Settings (Ctrl+,)", L"设置 (Ctrl+,)", L"設定 (Ctrl+,)", L"設定 (Ctrl+,)", L"설정 (Ctrl+,)" };
inline constexpr Text traySearch{ L"Open search", L"打开搜索", L"開啟搜尋", L"検索を開く", L"검색 열기" };
inline constexpr Text traySettings{ L"Settings", L"设置", L"設定", L"設定", L"설정" };
inline constexpr Text trayQuit{ L"Quit", L"退出", L"結束", L"終了", L"종료" };
inline constexpr Text windowPosition{ L"Window position", L"窗口位置", L"視窗位置", L"ウィンドウの位置", L"창 위치" };
inline constexpr Text defaultPosition{ L"Restore default position", L"恢复默认位置", L"恢復預設位置", L"既定の位置に戻す", L"기본 위치 복원" };
inline constexpr Text topLeft{ L"Top left", L"左上", L"左上", L"左上", L"왼쪽 위" };
inline constexpr Text topCenter{ L"Top center", L"正上", L"正上", L"上中央", L"위 가운데" };
inline constexpr Text topRight{ L"Top right", L"右上", L"右上", L"右上", L"오른쪽 위" };
inline constexpr Text middleLeft{ L"Middle left", L"正左", L"正左", L"左中央", L"왼쪽 가운데" };
inline constexpr Text centerPosition{ L"Center", L"正中", L"正中", L"中央", L"가운데" };
inline constexpr Text middleRight{ L"Middle right", L"正右", L"正右", L"右中央", L"오른쪽 가운데" };
inline constexpr Text bottomLeft{ L"Bottom left", L"左下", L"左下", L"左下", L"왼쪽 아래" };
inline constexpr Text bottomCenter{ L"Bottom center", L"正下", L"正下", L"下中央", L"아래 가운데" };
inline constexpr Text bottomRight{ L"Bottom right", L"右下", L"右下", L"右下", L"오른쪽 아래" };
inline constexpr Text search{ L"Search apps…", L"搜索应用…", L"搜尋應用程式…", L"アプリを検索…", L"앱 검색…" };
inline constexpr Text finding{ L"Finding apps…", L"正在查找应用…", L"正在尋找應用程式…", L"アプリを検出しています…", L"앱을 찾는 중…" };
inline constexpr Text noApps{ L"No apps found", L"未找到应用", L"找不到應用程式", L"アプリが見つかりません", L"앱을 찾을 수 없음" };
inline constexpr Text application{ L"Application", L"应用", L"應用程式", L"アプリ", L"앱" };
inline constexpr Text packagedApp{ L"Packaged app", L"打包应用", L"封裝應用程式", L"パッケージ化されたアプリ", L"패키지 앱" };
inline constexpr Text packagedAppFailed{ L"Windows could not open this packaged app.", L"Windows 无法打开此打包应用。", L"Windows 無法開啟此封裝應用程式。" };
inline constexpr Text website{ L"Web app", L"网页应用", L"網頁應用程式", L"ウェブアプリ", L"웹 앱" };
inline constexpr Text webBack{ L"Back", L"返回", L"返回", L"戻る", L"뒤로" };
inline constexpr Text webRefresh{ L"Refresh", L"刷新", L"重新整理", L"更新", L"새로 고침" };
inline constexpr Text webExternal{ L"Open in browser", L"在浏览器打开", L"在瀏覽器開啟", L"ブラウザーで開く", L"브라우저에서 열기" };
inline constexpr Text copyUrl{ L"Copy web address", L"复制网页地址", L"複製網頁網址", L"ウェブアドレスをコピー", L"웹 주소 복사" };
inline constexpr Text launchWebFailed{ L"Could not start the web window.", L"无法启动网页窗口。", L"無法啟動網頁視窗。" };
inline constexpr Text webViewFailed{ L"WebView2 could not start. Open this page in your default browser?", L"WebView2 无法启动。要改用默认浏览器打开吗？", L"WebView2 無法啟動。要改用預設瀏覽器開啟嗎？" };
inline constexpr Text settingsViewFailed{ L"The settings view could not start. Restart ShiroLauncher and try again.", L"设置界面无法启动。请重新启动 ShiroLauncher 后再试。", L"設定介面無法啟動。請重新啟動 ShiroLauncher 後再試。" };
inline constexpr Text resultOpen{ L"Open", L"打开", L"開啟", L"開く", L"열기" };
inline constexpr Text resultRunAs{ L"Run as administrator", L"以管理员身份运行", L"以系統管理員身分執行", L"管理者として実行", L"관리자 권한으로 실행" };
inline constexpr Text resultReveal{ L"Open file location", L"打开文件所在位置", L"開啟檔案位置", L"ファイルの場所を開く", L"파일 위치 열기" };
inline constexpr Text resultCopyPath{ L"Copy path", L"复制路径", L"複製路徑", L"パスをコピー", L"경로 복사" };
inline constexpr Text resultRevealFailed{ L"Could not open the file location.", L"无法打开文件所在位置。", L"無法開啟檔案位置。" };
inline constexpr Text resultCopyFailed{ L"Could not copy the path.", L"无法复制路径。", L"無法複製路徑。" };
inline constexpr Text launchFailed{ L"Windows could not open this shortcut.", L"Windows 无法打开此快捷方式。", L"Windows 無法開啟此捷徑。", L"Windows がこのショートカットを開けませんでした。", L"Windows에서 이 바로 가기를 열 수 없습니다." };
inline constexpr Text launchStarting{ L"Starting", L"正在启动", L"正在啟動", L"起動中", L"시작 중" };
inline constexpr Text windowFailed{ L"Unable to create the launcher window.", L"无法创建启动器窗口。", L"無法建立啟動器視窗。", L"ランチャーのウィンドウを作成できませんでした。", L"런처 창을 만들 수 없습니다." };
inline constexpr Text indexFailed{ L"Unable to start the application index.", L"无法开始建立应用索引。", L"無法開始建立應用程式索引。", L"アプリのインデックス作成を開始できませんでした。", L"앱 인덱싱을 시작할 수 없습니다." };
inline constexpr Text plugins{ L"Plugins", L"插件", L"外掛程式", L"プラグイン", L"플러그인" };
inline constexpr Text pluginIntro{ L"Choose which plugins are available in search.", L"选择哪些插件参与搜索。", L"選擇哪些外掛程式參與搜尋。", L"検索に使うプラグインを選択します。", L"검색에 사용할 플러그인을 선택합니다." };
inline constexpr Text pluginAppsDescription{ L"Search apps from the Start menu and desktop.", L"从开始菜单和桌面搜索应用。", L"從開始功能表和桌面搜尋應用程式。" };
inline constexpr Text pluginPackagedDescription{ L"Search apps installed from Microsoft Store and package sources.", L"搜索从 Microsoft Store 和打包源安装的应用。", L"搜尋從 Microsoft Store 和套件來源安裝的應用程式。" };
inline constexpr Text pluginFilesDescription{ L"Find files and folders with the f keyword.", L"用 f 唤醒词查找文件和文件夹。", L"用 f 喚醒詞尋找檔案和資料夾。" };
inline constexpr Text pluginWebDescription{ L"Open built-in websites and AI tools in web windows.", L"在网页窗口中打开内置网站和 AI 工具。", L"在網頁視窗中開啟內建網站和 AI 工具。" };
inline constexpr Text pluginTranslationDescription{ L"Translate text with the w keyword and copy the result.", L"用 w 唤醒词翻译文字并复制结果。", L"用 w 喚醒詞翻譯文字並複製結果。" };
inline constexpr Text pluginCalculatorDescription{ L"Calculate expressions with the = keyword and copy the result.", L"用 = 唤醒词计算算式并复制结果。", L"用 = 喚醒詞計算算式並複製結果。" };
inline constexpr Text pluginSteamDescription{ L"Search and launch games installed in your Steam library.", L"搜索并启动 Steam 库中已安装的游戏。", L"搜尋並啟動 Steam 媒體庫中已安裝的遊戲。", L"Steam ライブラリにインストールされているゲームを検索して起動します。", L"Steam 라이브러리에 설치된 게임을 검색하고 실행합니다." };
inline constexpr Text pluginWeGameDescription{ L"Search and launch games installed in your WeGame library.", L"搜索并启动 WeGame 库中已安装的游戏。", L"搜尋並啟動 WeGame 媒體庫中已安裝的遊戲。", L"WeGame ライブラリにインストールされているゲームを検索して起動します。", L"WeGame 라이브러리에 설치된 게임을 검색하고 실행합니다." };
inline constexpr Text credentialDetail{ L"Optional. Stored on this device.", L"可选，保存在本机。", L"選填，儲存在此裝置。" };
inline constexpr Text noPlugins{ L"No plugins installed", L"尚未安装插件", L"尚未安裝外掛程式", L"プラグインがありません", L"설치된 플러그인이 없습니다" };
inline constexpr Text queryFailed{ L"Unable to start search", L"无法开始搜索", L"無法開始搜尋" };
inline constexpr Text noResults{ L"No results", L"没有结果", L"沒有結果", L"結果なし", L"결과 없음" };
inline constexpr Text copyResult{ L"Copy result", L"复制结果", L"複製結果", L"結果をコピー", L"결과 복사" };
inline constexpr Text pluginOn{ L"On", L"开启", L"開啟", L"オン", L"켜짐" };
inline constexpr Text pluginKeyword{ L"Keyword (blank uses the default)", L"唤醒词（留空使用默认值）", L"喚醒詞（留空使用預設值）" };
inline constexpr Text translationProvider{ L"Translation provider", L"翻译服务", L"翻譯服務" };
inline constexpr Text enterTranslationKey{ L"Enter a DeepSeek API key or choose MyMemory.", L"请填写 DeepSeek API 密钥，或选择 MyMemory。", L"請填寫 DeepSeek API 金鑰，或選擇 MyMemory。" };
inline constexpr Text invalidKeyword{ L"Use up to 16 letters, digits or hyphens, or the single character =.", L"请使用最多 16 个英文字母、数字或连字符，也可单独用 =。", L"請使用最多 16 個英文字母、數字或連字號，也可單獨使用 =。" };
inline constexpr Text keywordInUse{ L"Two plugins use this keyword", L"两个插件使用了相同的唤醒词", L"兩個外掛程式使用了相同的喚醒詞" };
inline constexpr Text commandSettings{ L"Settings", L"打开设置", L"開啟設定" };
inline constexpr Text commandTheme{ L"Settings · Theme", L"设置 · 主题", L"設定 · 佈景主題" };
inline constexpr Text commandPlugins{ L"Settings · Plugins", L"设置 · 插件", L"設定 · 外掛程式" };
inline constexpr Text commandThemeChange{ L"Switch theme", L"切换主题", L"切換佈景主題" };
inline constexpr Text commandShutdown{ L"System · Shut down", L"系统 · 关机", L"系統 · 關機" };
inline constexpr Text commandRestart{ L"System · Restart", L"系统 · 重启", L"系統 · 重新啟動" };
inline constexpr Text confirmShutdown{ L"Shut down Windows now?", L"现在关闭 Windows？", L"現在關閉 Windows？" };
inline constexpr Text confirmRestart{ L"Restart Windows now?", L"现在重启 Windows？", L"現在重新啟動 Windows？" };
inline constexpr Text pluginOff{ L"Off", L"关闭", L"關閉", L"オフ", L"꺼짐" };

inline constexpr Text common{ L"Commonly Used", L"常用设置", L"常用設定" };
inline constexpr Text commonIntro{ L"Frequently used ShiroLauncher settings.", L"ShiroLauncher 中常用的设置。", L"ShiroLauncher 中常用的設定。" };
inline constexpr Text launcher{ L"Launcher", L"启动器", L"啟動器" };
inline constexpr Text fonts{ L"Fonts", L"字体", L"字型" };
inline constexpr Text fontsIntro{ L"Choose the font used by Settings and the search window.", L"选择设置窗口和搜索窗口使用的字体。", L"選擇設定視窗和搜尋視窗使用的字型。" };
inline constexpr Text animations{ L"Enable animations", L"启用动效", L"啟用動畫" };
inline constexpr Text animationsDetail{ L"Animate theme changes and page transitions. Turn off to reduce motion.", L"为主题切换和页面切换添加过渡动画。关闭可减少动态效果。", L"為佈景主題切換和頁面切換加入過渡動畫。關閉可減少動態效果。" };
inline constexpr Text uiFont{ L"Interface font", L"界面字体", L"介面字型" };
inline constexpr Text uiFontDetail{ L"Used by Settings and the search window. Leave blank to use the Windows UI font.", L"用于设置窗口和搜索窗口。留空则使用 Windows 界面字体。", L"用於設定視窗和搜尋視窗。留空則使用 Windows 介面字型。" };
inline constexpr Text uiFontSize{ L"Interface font size", L"界面字号", L"介面字型大小" };
inline constexpr Text uiFontSizeDetail{ L"Adjusts text size in Settings and the search window (9–18).", L"调整设置窗口和搜索窗口的文字大小（9–18）。", L"調整設定視窗和搜尋視窗的文字大小（9–18）。" };
inline constexpr Text fontPreview{ L"Preview", L"预览", L"預覽" };
inline constexpr Text fontPreviewText{ L"Search apps, files and the web from one place.", L"在一个地方搜索应用、文件和网页。", L"在同一個地方搜尋應用程式、檔案和網頁。" };
inline constexpr Text systemDefault{ L"System default", L"系统默认", L"系統預設" };
inline constexpr Text pluginKeywordTitle{ L"Keyword", L"唤醒词", L"喚醒詞" };
inline constexpr Text pluginKeywordHelpDefault{ L"Leave blank to use the default keyword:", L"留空使用默认唤醒词：", L"留空使用預設喚醒詞：" };
inline constexpr Text pluginKeywordHelpNoDefault{ L"No keyword. This plugin matches names directly.", L"此插件没有唤醒词，会按名称直接匹配。", L"此外掛程式沒有喚醒詞，會依名稱直接比對。" };
inline constexpr Text defaultKeywordPrefix{ L"Default:", L"默认：", L"預設：" };
inline constexpr Text noKeyword{ L"No keyword (matches names directly)", L"无唤醒词（按名称直接匹配）", L"無喚醒詞（依名稱直接比對）" };
inline constexpr Text pluginEnabled{ L"Enabled", L"启用", L"啟用" };
inline constexpr Text pluginEnabledDetail{ L"Include this plugin in search.", L"让此插件参与搜索。", L"讓此外掛程式參與搜尋。" };
inline constexpr Text pluginLaunchFeedback{ L"Show launch feedback", L"显示启动提示", L"顯示啟動提示", L"起動フィードバックを表示", L"실행 피드백 표시" };
inline constexpr Text pluginLaunchFeedbackDetail{ L"Show a small animated loading indicator while an app starts; it disappears when the app window appears. Applies only to this plugin.", L"应用启动时显示轻量动画提示，应用窗口出现后自动消失。仅作用于当前插件。", L"應用程式啟動時顯示輕量動畫提示，應用程式視窗出現後自動消失。僅作用於目前外掛程式。", L"アプリの起動中に小さなアニメーション表示を出し、アプリのウィンドウが表示されたら自動的に消えます。このプラグインにのみ適用されます。", L"앱을 시작하는 동안 작은 애니메이션 표시를 보여 주며, 앱 창이 나타나면 자동으로 사라집니다. 이 플러그인에만 적용됩니다." };
inline constexpr Text translationProviderDetail{ L"Choose the translation service used by this plugin.", L"选择此插件使用的翻译服务。", L"選擇此外掛程式使用的翻譯服務。" };
inline constexpr Text apiKeyPlaceholder{ L"Enter a DeepSeek API key", L"输入 DeepSeek API 密钥", L"輸入 DeepSeek API 金鑰" };
inline constexpr Text pluginConfiguration{ L"Configuration", L"配置", L"設定" };
inline constexpr Text pluginInstalled{ L"Installed", L"已安装", L"已安裝" };
inline constexpr Text pluginNoSelection{ L"Select a plugin to view its settings.", L"选择一个插件以查看它的设置。", L"選擇一個外掛程式以檢視其設定。" };
inline constexpr Text autoSaved{ L"Changes are saved automatically", L"更改会自动保存", L"變更會自動儲存" };
inline constexpr Text settingsCount{ L"{0} settings", L"{0} 项设置", L"{0} 項設定" };
inline constexpr Text clearSearch{ L"Clear search", L"清除搜索", L"清除搜尋" };
inline constexpr Text statusDisplay{ L"Right side of search bar", L"搜索栏右侧显示", L"搜尋列右側顯示", L"検索バー右側の表示", L"검색창 오른쪽 표시" };
inline constexpr Text headerStatusMode{ L"Display mode", L"显示模式", L"顯示模式", L"表示モード", L"표시 모드" };
inline constexpr Text pluginCategoryLaunch{ L"Application launch", L"应用启动", L"應用程式啟動" };
inline constexpr Text pluginCategoryTools{ L"Search and tools", L"搜索与工具", L"搜尋與工具" };
inline constexpr Text pluginCategoryWeb{ L"Web and services", L"网页与服务", L"網頁與服務" };
inline constexpr Text pluginCategoryInterface{ L"Interface extensions", L"界面扩展", L"介面擴充" };
inline constexpr Text pluginCategoryOther{ L"Other plugins", L"其他插件", L"其他外掛程式" };
inline constexpr Text primaryMetric{ L"First metric", L"第一行指标", L"第一列指標" };
inline constexpr Text secondaryMetric{ L"Second metric", L"第二行指标", L"第二列指標" };
inline constexpr Text metricNone{ L"Hide row", L"隐藏这一行", L"隱藏這一列" };
inline constexpr Text metricCpu{ L"CPU usage", L"CPU 占用", L"CPU 使用率" };
inline constexpr Text metricCpuClock{ L"CPU clock", L"CPU 频率", L"CPU 時脈" };
inline constexpr Text metricMemory{ L"Memory usage", L"内存占用", L"記憶體用量" };
inline constexpr Text metricGpu{ L"GPU usage", L"GPU 占用", L"GPU 使用率" };
inline constexpr Text metricGpuTemp{ L"GPU temperature", L"GPU 温度", L"GPU 溫度" };
inline constexpr Text metricGpuClock{ L"GPU engine clock", L"GPU 引擎频率", L"GPU 引擎時脈" };
inline constexpr Text metricVram{ L"Dedicated GPU memory", L"独立显存用量", L"專用顯示記憶體用量" };
inline constexpr Text metricVramClock{ L"GPU memory clock", L"显存频率", L"顯示記憶體時脈" };
inline constexpr Text metricGpuFan{ L"GPU fan speed", L"GPU 风扇转速", L"GPU 風扇轉速" };
inline constexpr Text metricDisk{ L"Disk read and write speed", L"磁盘读写速度", L"磁碟讀寫速度" };
inline constexpr Text metricNetwork{ L"Network receive and send speed", L"网络接收与发送速度", L"網路接收與傳送速度" };
inline constexpr Text metricBattery{ L"Battery level", L"电池电量", L"電池電量" };
inline constexpr Text metricBars{ L"Show percentage bars", L"显示百分比进度条", L"顯示百分比進度條" };
inline constexpr Text metricBackground{ L"Keep readings ready in the background", L"后台预采样", L"背景預先取樣" };
inline constexpr Text metricBackgroundDetail{ L"Updates selected metrics every two seconds while hidden.", L"窗口隐藏时，每两秒更新所选指标。", L"視窗隱藏時，每兩秒更新所選指標。" };
inline constexpr Text headerStatusDescription{ L"Displays a clock or system usage beside the search field.", L"在搜索框右侧显示时钟或系统性能。", L"在搜尋欄右側顯示時鐘或系統效能。", L"検索欄の横に時計や使用率を表示します。", L"검색창 옆에 시계 또는 시스템 사용량을 표시합니다." };
inline constexpr Text statusDetail{ L"Hover over the display to reveal the settings and close buttons.", L"鼠标移到信息区即可显示设置与关闭按钮。", L"將游標移到資訊區即可顯示設定與關閉按鈕。", L"表示にマウスを重ねると設定と閉じるボタンが表示されます。", L"표시 영역에 마우스를 올리면 설정과 닫기 버튼이 나타납니다." };
inline constexpr Text statusButtons{ L"Buttons only", L"仅按钮", L"僅按鈕", L"ボタンのみ", L"버튼만" };
inline constexpr Text statusClock{ L"Clock", L"时钟", L"時鐘", L"時計", L"시계" };
inline constexpr Text statusPerformance{ L"Performance", L"性能", L"效能", L"パフォーマンス", L"성능" };
inline constexpr Text clock24Hour{ L"24-hour clock", L"24 小时制", L"24 小時制", L"24 時間表示", L"24시간제" };
inline constexpr Text clockSeconds{ L"Show seconds", L"显示秒", L"顯示秒", L"秒を表示", L"초 표시" };
inline constexpr Text clockYear{ L"Show year", L"显示年份", L"顯示年份", L"年を表示", L"연도 표시" };
inline constexpr Text clockMonth{ L"Show month", L"显示月份", L"顯示月份", L"月を表示", L"월 표시" };
inline constexpr Text clockDay{ L"Show day of month", L"显示日期", L"顯示日", L"日を表示", L"일 표시" };
inline constexpr Text clockWeekday{ L"Show weekday", L"显示星期", L"顯示星期", L"曜日を表示", L"요일 표시" };
inline constexpr Text gpuTemperature{ L"Show GPU temperature when available", L"可用时显示 GPU 温度", L"可用時顯示 GPU 溫度", L"取得できる場合に GPU 温度を表示", L"가능한 경우 GPU 온도 표시" };
}
