// v0blox native Windows client (Win32 GUI, C++20).
// Screens: sign in, create account, dashboard with profile editor.
// Talks to the v0blox server through v0blox_client_core (plain HTTP/1.1 + JSON).

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

#include <cwctype>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "v0blox/client/api_client.hpp"

namespace {

using v0blox::client::ApiClient;
using v0blox::client::Session;
using v0blox::client::User;

// ---------------------------------------------------------------------------
// Window / control ids
// ---------------------------------------------------------------------------

constexpr wchar_t kWindowClass[] = L"V0BloxClientWindow";
constexpr wchar_t kAvatarClass[] = L"V0BloxAvatar";

enum ControlId : int {
  // Sign-in screen
  IDC_LOGIN_HEADING = 1100,
  IDC_LOGIN_SUBTITLE,
  IDC_LOGIN_USER_LABEL,
  IDC_LOGIN_USER,
  IDC_LOGIN_PASS_LABEL,
  IDC_LOGIN_PASS,
  IDC_LOGIN_ERROR,
  IDC_BTN_LOGIN,
  IDC_BTN_GO_REGISTER,
  IDC_LOGIN_SERVER_LABEL,
  IDC_LOGIN_SERVER,
  IDC_LOGIN_SERVER_HINT,

  // Create-account screen
  IDC_REG_HEADING = 1200,
  IDC_REG_SUBTITLE,
  IDC_REG_USER_LABEL,
  IDC_REG_USER,
  IDC_REG_EMAIL_LABEL,
  IDC_REG_EMAIL,
  IDC_REG_NAME_LABEL,
  IDC_REG_NAME,
  IDC_REG_PASS_LABEL,
  IDC_REG_PASS,
  IDC_REG_ERROR,
  IDC_BTN_REGISTER,
  IDC_BTN_GO_LOGIN,
  IDC_REG_HINT,

  // Dashboard screen
  IDC_DASH_WELCOME = 1300,
  IDC_DASH_SUBTITLE,
  IDC_DASH_AVATAR,
  IDC_DASH_PROFILE_HEADING,
  IDC_DASH_MESSAGE,
  IDC_PROFILE_NAME_LABEL,
  IDC_PROFILE_NAME,
  IDC_PROFILE_BIO_LABEL,
  IDC_PROFILE_BIO,
  IDC_PROFILE_COLOR_LABEL,
  IDC_PROFILE_COLOR,
  IDC_BTN_SAVE,
  IDC_BTN_LOGOUT,
  IDC_DASH_ACCOUNT_HEADING,
  IDC_DASH_ACCOUNT,

  // Colour presets on the dashboard
  IDC_SWATCH_FIRST = 1400,
};

// ---------------------------------------------------------------------------
// Theme
// ---------------------------------------------------------------------------

constexpr COLORREF kBg = RGB(11, 13, 20);
constexpr COLORREF kEditBg = RGB(18, 21, 34);
constexpr COLORREF kText = RGB(238, 241, 255);
constexpr COLORREF kMuted = RGB(154, 163, 199);
constexpr COLORREF kError = RGB(248, 113, 113);
constexpr COLORREF kSuccess = RGB(134, 239, 172);
constexpr COLORREF kWhite = RGB(255, 255, 255);

constexpr int kClientWidth = 724;
constexpr int kClientHeight = 700;
constexpr int kFwSemiBold = 600;

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

std::wstring toWide(const std::string& text) {
  if (text.empty()) return {};
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  if (length <= 0) return {};
  std::wstring wide(static_cast<std::size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
  return wide;
}

std::string toUtf8(const std::wstring& text) {
  if (text.empty()) return {};
  const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
  if (length <= 0) return {};
  std::string utf8(static_cast<std::size_t>(length), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), utf8.data(), length, nullptr, nullptr);
  return utf8;
}

std::wstring trimWide(const std::wstring& text) {
  std::size_t begin = 0;
  std::size_t end = text.size();
  while (begin < end && std::iswspace(text[begin]) != 0) ++begin;
  while (end > begin && std::iswspace(text[end - 1]) != 0) --end;
  return text.substr(begin, end - begin);
}

std::wstring upperWide(std::wstring text) {
  for (wchar_t& ch : text) ch = static_cast<wchar_t>(std::towupper(ch));
  return text;
}

int hexDigit(wchar_t ch) {
  if (ch >= L'0' && ch <= L'9') return ch - L'0';
  if (ch >= L'a' && ch <= L'f') return ch - L'a' + 10;
  if (ch >= L'A' && ch <= L'F') return ch - L'A' + 10;
  return -1;
}

// Parses "#RRGGBB". Returns the uppercase hex text and the colour.
bool parseHexColor(const std::wstring& raw, std::wstring& normalizedHex, COLORREF& color) {
  const std::wstring text = trimWide(raw);
  if (text.size() != 7 || text[0] != L'#') return false;
  int values[6];
  for (int i = 0; i < 6; ++i) {
    values[i] = hexDigit(text[static_cast<std::size_t>(i) + 1]);
    if (values[i] < 0) return false;
  }
  normalizedHex = upperWide(text);
  color = RGB(values[0] * 16 + values[1], values[2] * 16 + values[3], values[4] * 16 + values[5]);
  return true;
}

std::wstring initialsFrom(const std::wstring& displayName) {
  std::vector<std::wstring> words;
  std::wstring current;
  for (wchar_t ch : displayName) {
    if (std::iswspace(ch) != 0) {
      if (!current.empty()) {
        words.push_back(current);
        current.clear();
      }
    } else {
      current.push_back(ch);
    }
  }
  if (!current.empty()) words.push_back(current);
  if (words.empty()) return L"?";
  std::wstring initials;
  initials.push_back(static_cast<wchar_t>(std::towupper(words.front().front())));
  if (words.size() > 1) initials.push_back(static_cast<wchar_t>(std::towupper(words.back().front())));
  return initials;
}

// "2026-12-31T04:26:25Z" -> "2026-12-31 04:26 UTC"
std::wstring formatUtc(const std::string& iso) {
  std::wstring text = toWide(iso);
  if (text.size() < 16) return text.empty() ? L"-" : text;
  std::wstring out = text.substr(0, 10) + L" " + text.substr(11, 5) + L" UTC";
  return out;
}

// ---------------------------------------------------------------------------
// Application
// ---------------------------------------------------------------------------

class App {
 public:
  explicit App(HINSTANCE instance)
      : instance_(instance),
        bgBrush_(CreateSolidBrush(kBg)),
        editBrush_(CreateSolidBrush(kEditBg)),
        api_(defaultServerUrl()) {}

  ~App() {
    destroyFonts();
    if (bgBrush_) DeleteObject(bgBrush_);
    if (editBrush_) DeleteObject(editBrush_);
  }

  App(const App&) = delete;
  App& operator=(const App&) = delete;

  int run(int showCommand);

 private:
  enum Screen { ScreenLogin = 0, ScreenRegister = 1, ScreenDashboard = 2, ScreenCount = 3 };
  enum class MessageKind { None, Success, Error };


  struct Swatch {
    int id = 0;
    std::wstring hex;
    COLORREF color = 0;
    HWND hwnd = nullptr;
  };

  static std::string defaultServerUrl() {
    wchar_t buffer[256];
    const DWORD length = GetEnvironmentVariableW(L"V0_SERVER_URL", buffer, 256);
    if (length > 0 && length < 256) return toUtf8(std::wstring(buffer, length));
    return "http://127.0.0.1:8080";
  }

  // --- window procs ---------------------------------------------------------
  static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
  static LRESULT CALLBACK avatarProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
  LRESULT handleMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
  void paintAvatar(HDC dc, const RECT& rect);

  // --- setup ----------------------------------------------------------------
  void createFonts();
  void destroyFonts();
  void createControls(HWND hwnd);
  HWND addStatic(int id, const std::wstring& text, int x, int y, int w, int h, HFONT font, COLORREF color);
  HWND addEdit(int id, const std::wstring& text, int x, int y, int w, int h, DWORD extraStyle = 0);
  HWND addButton(int id, const std::wstring& text, int x, int y, int w, int h);
  void addSwatch(int index, int x, int y);

  // --- screens --------------------------------------------------------------
  void showScreen(Screen screen);
  void setText(int id, const std::wstring& text);
  std::wstring getText(int id) const;
  void setMessage(MessageKind kind, const std::wstring& text);
  void updateAvatarPreview();
  void refreshSwatches();
  void populateDashboard();
  std::wstring describeError(const ApiClient::Error& error) const;

  // --- actions --------------------------------------------------------------
  void onLogin();
  void onRegister();
  void onSaveProfile();
  void onLogout();
  void onEnterPressed(HWND focus);
  void goToScreen(Screen screen);

  HINSTANCE instance_ = nullptr;
  HWND hwnd_ = nullptr;
  HWND avatarHwnd_ = nullptr;
  HBRUSH bgBrush_ = nullptr;
  HBRUSH editBrush_ = nullptr;

  HFONT fontBrand_ = nullptr;
  HFONT fontHeading_ = nullptr;
  HFONT fontBody_ = nullptr;
  HFONT fontBold_ = nullptr;
  HFONT fontSmall_ = nullptr;
  HFONT fontAvatar_ = nullptr;

  ApiClient api_;
  Session session_;
  Screen current_ = ScreenLogin;

  std::vector<HWND> screenControls_[ScreenCount];
  std::vector<HWND> editControls_;  // controls that submit the form on Enter
  std::map<HWND, COLORREF> textColors_;
  std::vector<Swatch> swatches_;
  std::wstring selectedColor_ = L"#6366F1";
  COLORREF avatarColor_ = RGB(99, 102, 241);
  std::wstring avatarInitials_ = L"?";
};

// ---------------------------------------------------------------------------
// Window creation and setup
// ---------------------------------------------------------------------------

int App::run(int showCommand) {
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = &App::windowProc;
  wc.hInstance = instance_;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = bgBrush_;
  wc.lpszClassName = kWindowClass;
  if (RegisterClassExW(&wc) == 0) return 1;

  WNDCLASSEXW avatarClass{};
  avatarClass.cbSize = sizeof(avatarClass);
  avatarClass.lpfnWndProc = &App::avatarProc;
  avatarClass.hInstance = instance_;
  avatarClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  avatarClass.lpszClassName = kAvatarClass;
  if (RegisterClassExW(&avatarClass) == 0) return 1;

  const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  RECT rect{0, 0, kClientWidth, kClientHeight};
  AdjustWindowRectEx(&rect, style, FALSE, WS_EX_CONTROLPARENT);

  hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT, kWindowClass, L"v0blox", style, CW_USEDEFAULT, CW_USEDEFAULT,
                          rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, instance_, this);
  if (hwnd_ == nullptr) return 1;

  ShowWindow(hwnd_, showCommand);
  UpdateWindow(hwnd_);

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    // Enter submits the current form when an edit box has focus, or clicks the focused button.
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && hwnd_ != nullptr &&
        GetAncestor(msg.hwnd, GA_ROOT) == hwnd_) {
      onEnterPressed(GetFocus());
      continue;
    }
    if (!IsDialogMessageW(hwnd_, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK App::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  App* app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    const auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
    app = reinterpret_cast<App*>(create->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
  }
  if (app == nullptr) return DefWindowProcW(hwnd, message, wParam, lParam);
  return app->handleMessage(hwnd, message, wParam, lParam);
}

LRESULT CALLBACK App::avatarProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  App* app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    const auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
    app = reinterpret_cast<App*>(create->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
  }
  switch (message) {
    case WM_PAINT: {
      PAINTSTRUCT paint{};
      HDC dc = BeginPaint(hwnd, &paint);
      if (app != nullptr) {
        RECT rect{};
        GetClientRect(hwnd, &rect);
        app->paintAvatar(dc, rect);
      }
      EndPaint(hwnd, &paint);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_NCHITTEST:
      return HTTRANSPARENT;
    default:
      return DefWindowProcW(hwnd, message, wParam, lParam);
  }
}

void App::paintAvatar(HDC dc, const RECT& rect) {
  FillRect(dc, &rect, bgBrush_);
  HBRUSH brush = CreateSolidBrush(avatarColor_);
  HPEN pen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
  const HGDIOBJ oldBrush = SelectObject(dc, brush);
  const HGDIOBJ oldPen = SelectObject(dc, pen);
  Ellipse(dc, rect.left + 1, rect.top + 1, rect.right - 1, rect.bottom - 1);
  SelectObject(dc, oldPen);
  SelectObject(dc, oldBrush);
  DeleteObject(pen);
  DeleteObject(brush);

  const HGDIOBJ oldFont = SelectObject(dc, fontAvatar_);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, kWhite);
  RECT textRect = rect;
  DrawTextW(dc, avatarInitials_.c_str(), static_cast<int>(avatarInitials_.size()), &textRect,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  SelectObject(dc, oldFont);
}

void App::createFonts() {
  auto makeFont = [](int height, int weight) {
    return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
  };
  fontBrand_ = makeFont(24, FW_BOLD);
  fontHeading_ = makeFont(26, FW_BOLD);
  fontBody_ = makeFont(15, FW_NORMAL);
  fontBold_ = makeFont(15, kFwSemiBold);
  fontSmall_ = makeFont(12, FW_NORMAL);
  fontAvatar_ = makeFont(20, FW_BOLD);
}

void App::destroyFonts() {
  for (HFONT* font : {&fontBrand_, &fontHeading_, &fontBody_, &fontBold_, &fontSmall_, &fontAvatar_}) {
    if (*font != nullptr) {
      DeleteObject(*font);
      *font = nullptr;
    }
  }
}

HWND App::addStatic(int id, const std::wstring& text, int x, int y, int w, int h, HFONT font, COLORREF color) {
  HWND control = CreateWindowExW(0, L"STATIC", text.c_str(), WS_CHILD | SS_LEFT, x, y, w, h, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
  SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
  textColors_[control] = color;
  screenControls_[current_].push_back(control);
  return control;
}

HWND App::addEdit(int id, const std::wstring& text, int x, int y, int w, int h, DWORD extraStyle) {
  HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text.c_str(),
                                 WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | extraStyle, x, y, w, h, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
  SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(fontBody_), TRUE);
  screenControls_[current_].push_back(control);
  editControls_.push_back(control);
  return control;
}

HWND App::addButton(int id, const std::wstring& text, int x, int y, int w, int h) {
  HWND control = CreateWindowExW(0, L"BUTTON", text.c_str(), WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON, x, y, w, h,
                                 hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
  SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(fontBold_), TRUE);
  screenControls_[current_].push_back(control);
  return control;
}

void App::addSwatch(int index, int x, int y) {
  Swatch swatch;
  swatch.id = IDC_SWATCH_FIRST + index;
  swatch.hex = swatches_[static_cast<std::size_t>(index)].hex;
  swatch.color = swatches_[static_cast<std::size_t>(index)].color;
  HWND control = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, x, y, 28, 28, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(swatch.id)), instance_, nullptr);
  swatch.hwnd = control;
  swatches_[static_cast<std::size_t>(index)] = swatch;
  screenControls_[current_].push_back(control);
}

void App::createControls(HWND hwnd) {
  (void)hwnd;
  createFonts();

  const int margin = 38;
  const int contentWidth = kClientWidth - margin * 2;

  // Brand line, visible on every screen.
  {
    HWND brand = CreateWindowExW(0, L"STATIC", L"v0blox", WS_CHILD | SS_LEFT, margin, 26, 200, 34, hwnd_,
                                 nullptr, instance_, nullptr);
    SendMessageW(brand, WM_SETFONT, reinterpret_cast<WPARAM>(fontBrand_), TRUE);
    textColors_[brand] = kText;
  }

  // ---------------- Sign in ----------------
  current_ = ScreenLogin;
  addStatic(0, L"Welcome back", margin, 96, contentWidth, 34, fontHeading_, kText);
  addStatic(0, L"Sign in with your username or email to continue.", margin, 140, contentWidth, 22, fontBody_, kMuted);
  addStatic(0, L"Username or email", margin, 194, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_LOGIN_USER, L"", margin, 218, 420, 30);
  addStatic(0, L"Password", margin, 264, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_LOGIN_PASS, L"", margin, 288, 420, 30, ES_PASSWORD);
  addStatic(IDC_LOGIN_ERROR, L"", margin, 332, contentWidth, 44, fontBody_, kError);
  addButton(IDC_BTN_LOGIN, L"Sign in", margin, 390, 130, 34);
  addButton(IDC_BTN_GO_REGISTER, L"New here? Create an account", margin + 142, 390, 220, 34);
  addStatic(0, L"Server URL", margin, 462, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_LOGIN_SERVER, toWide(api_.baseUrl()), margin, 486, 420, 30);
  addStatic(0, L"Address of the v0blox server, for example http://127.0.0.1:8080", margin, 524, contentWidth, 20,
            fontSmall_, kMuted);

  // ---------------- Create account ----------------
  current_ = ScreenRegister;
  addStatic(0, L"Create your account", margin, 96, contentWidth, 34, fontHeading_, kText);
  addStatic(0, L"Claim your username and set up your player profile.", margin, 140, contentWidth, 22, fontBody_, kMuted);
  addStatic(0, L"Username", margin, 176, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_REG_USER, L"", margin, 200, 420, 30);
  addStatic(0, L"Email", margin, 242, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_REG_EMAIL, L"", margin, 266, 420, 30);
  addStatic(0, L"Display name (optional)", margin, 308, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_REG_NAME, L"", margin, 332, 420, 30);
  addStatic(0, L"Password", margin, 374, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_REG_PASS, L"", margin, 398, 420, 30, ES_PASSWORD);
  addStatic(IDC_REG_ERROR, L"", margin, 442, contentWidth, 44, fontBody_, kError);
  addButton(IDC_BTN_REGISTER, L"Create account", margin, 500, 150, 34);
  addButton(IDC_BTN_GO_LOGIN, L"Back to sign in", margin + 162, 500, 150, 34);
  addStatic(0, L"Username: 3-20 letters, digits or underscore. Password: at least 8 characters.", margin, 548,
            contentWidth, 20, fontSmall_, kMuted);

  // ---------------- Dashboard ----------------
  current_ = ScreenDashboard;
  addStatic(IDC_DASH_WELCOME, L"Welcome back", margin, 96, 520, 34, fontHeading_, kText);
  addStatic(0, L"This is your v0blox dashboard.", margin, 140, contentWidth, 22, fontBody_, kMuted);

  const int presetCount = 10;
  swatches_.resize(static_cast<std::size_t>(presetCount));
  const wchar_t* presets[presetCount] = {L"#6366F1", L"#8B5CF6", L"#EC4899", L"#EF4444", L"#F97316",
                                         L"#F59E0B", L"#22C55E", L"#14B8A6", L"#0EA5E9", L"#64748B"};
  for (int i = 0; i < presetCount; ++i) {
    std::wstring hex;
    COLORREF color{};
    parseHexColor(presets[i], hex, color);
    swatches_[static_cast<std::size_t>(i)].hex = hex;
    swatches_[static_cast<std::size_t>(i)].color = color;
  }

  addStatic(0, L"Your profile", margin, 186, contentWidth, 24, fontBold_, kText);
  addStatic(IDC_DASH_MESSAGE, L"", margin, 214, contentWidth, 44, fontBody_, kMuted);
  addStatic(0, L"Display name", margin, 268, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_PROFILE_NAME, L"", margin, 292, 380, 30);
  addStatic(0, L"Bio", margin, 334, contentWidth, 20, fontBold_, kText);
  addEdit(IDC_PROFILE_BIO, L"", margin, 358, contentWidth, 82,
          ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL);
  addStatic(0, L"Avatar colour", margin, 452, 120, 20, fontBold_, kText);
  addEdit(IDC_PROFILE_COLOR, selectedColor_, margin, 476, 110, 30);
  for (int i = 0; i < presetCount; ++i) addSwatch(i, margin + 128 + i * 34, 477);
  addButton(IDC_BTN_SAVE, L"Save profile", margin, 524, 130, 34);
  addButton(IDC_BTN_LOGOUT, L"Sign out", margin + 142, 524, 110, 34);
  addStatic(0, L"Account", margin, 580, contentWidth, 24, fontBold_, kText);
  addStatic(IDC_DASH_ACCOUNT, L"", margin, 606, contentWidth, 84, fontBody_, kMuted);

  // Avatar preview (custom-drawn circle with initials) in the top right corner.
  avatarHwnd_ = CreateWindowExW(0, kAvatarClass, L"", WS_CHILD, kClientWidth - margin - 72, 84, 72, 72, hwnd_,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_DASH_AVATAR)), instance_, this);
  screenControls_[current_].push_back(avatarHwnd_);

  for (auto& controls : screenControls_) {
    for (HWND control : controls) {
      // Freshly created controls are visible; hide everything, then show the login screen.
      ShowWindow(control, SW_HIDE);
    }
  }
  showScreen(ScreenLogin);
}

// ---------------------------------------------------------------------------
// Message handling
// ---------------------------------------------------------------------------

LRESULT App::handleMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  switch (message) {
    case WM_CREATE:
      hwnd_ = hwnd;
      createControls(hwnd);
      return 0;

    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;

    case WM_CTLCOLORSTATIC: {
      HDC dc = reinterpret_cast<HDC>(wParam);
      HWND control = reinterpret_cast<HWND>(lParam);
      SetBkMode(dc, TRANSPARENT);
      const auto it = textColors_.find(control);
      SetTextColor(dc, it != textColors_.end() ? it->second : kText);
      return reinterpret_cast<LRESULT>(bgBrush_);
    }

    case WM_CTLCOLOREDIT: {
      HDC dc = reinterpret_cast<HDC>(wParam);
      SetTextColor(dc, kText);
      SetBkColor(dc, kEditBg);
      return reinterpret_cast<LRESULT>(editBrush_);
    }

    case WM_DRAWITEM: {
      const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
      const int control_id = static_cast<int>(item->CtlID);
      if (control_id >= IDC_SWATCH_FIRST && control_id < IDC_SWATCH_FIRST + static_cast<int>(swatches_.size())) {
        const Swatch& swatch = swatches_[static_cast<std::size_t>(control_id - IDC_SWATCH_FIRST)];
        HDC dc = item->hDC;
        const RECT& rect = item->rcItem;
        FillRect(dc, &rect, bgBrush_);
        const bool selected = swatch.hex == selectedColor_;
        const HBRUSH fill = CreateSolidBrush(swatch.color);
        const HPEN ring = CreatePen(PS_SOLID, selected ? 2 : 1, selected ? kWhite : swatch.color);
        const HGDIOBJ oldBrush = SelectObject(dc, fill);
        const HGDIOBJ oldPen = SelectObject(dc, ring);
        Ellipse(dc, rect.left + 2, rect.top + 2, rect.right - 2, rect.bottom - 2);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        DeleteObject(ring);
        DeleteObject(fill);
        return TRUE;
      }
      break;
    }

    case WM_COMMAND: {
      const int id = LOWORD(wParam);
      const int code = HIWORD(wParam);
      if (code == BN_CLICKED) {
        switch (id) {
          case IDC_BTN_LOGIN:
            onLogin();
            return 0;
          case IDC_BTN_GO_REGISTER:
            goToScreen(ScreenRegister);
            return 0;
          case IDC_BTN_REGISTER:
            onRegister();
            return 0;
          case IDC_BTN_GO_LOGIN:
            goToScreen(ScreenLogin);
            return 0;
          case IDC_BTN_SAVE:
            onSaveProfile();
            return 0;
          case IDC_BTN_LOGOUT:
            onLogout();
            return 0;
          default:
            break;
        }
        if (id >= IDC_SWATCH_FIRST && id < IDC_SWATCH_FIRST + static_cast<int>(swatches_.size())) {
          selectedColor_ = swatches_[static_cast<std::size_t>(id - IDC_SWATCH_FIRST)].hex;
          setText(IDC_PROFILE_COLOR, selectedColor_);
          refreshSwatches();
          updateAvatarPreview();
          return 0;
        }
      } else if (code == EN_CHANGE && id == IDC_PROFILE_COLOR) {
        std::wstring hex;
        COLORREF color{};
        selectedColor_ = parseHexColor(getText(IDC_PROFILE_COLOR), hex, color) ? hex : std::wstring();
        refreshSwatches();
        updateAvatarPreview();
        return 0;
      }
      break;
    }

    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;

    default:
      break;
  }
  return DefWindowProcW(hwnd, message, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Screens and field helpers
// ---------------------------------------------------------------------------

void App::showScreen(Screen screen) {
  current_ = screen;
  for (int i = 0; i < ScreenCount; ++i) {
    for (HWND control : screenControls_[i]) {
      ShowWindow(control, i == static_cast<int>(screen) ? SW_SHOW : SW_HIDE);
    }
  }
  HWND focusTarget = nullptr;
  if (screen == ScreenLogin) {
    focusTarget = GetDlgItem(hwnd_, IDC_LOGIN_USER);
  } else if (screen == ScreenRegister) {
    focusTarget = GetDlgItem(hwnd_, IDC_REG_USER);
  } else {
    focusTarget = GetDlgItem(hwnd_, IDC_PROFILE_NAME);
  }
  if (focusTarget != nullptr) {
    SetFocus(focusTarget);
    SendMessageW(focusTarget, EM_SETSEL, 0, -1);
  }
}

void App::goToScreen(Screen screen) {
  if (screen == ScreenLogin) setText(IDC_LOGIN_ERROR, L"");
  if (screen == ScreenRegister) setText(IDC_REG_ERROR, L"");
  showScreen(screen);
}

void App::setText(int id, const std::wstring& text) {
  if (HWND control = GetDlgItem(hwnd_, id)) SetWindowTextW(control, text.c_str());
}

std::wstring App::getText(int id) const {
  HWND control = GetDlgItem(hwnd_, id);
  if (control == nullptr) return {};
  const int length = GetWindowTextLengthW(control);
  std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
  GetWindowTextW(control, text.data(), length + 1);
  text.resize(static_cast<std::size_t>(length));
  return text;
}

void App::setMessage(MessageKind kind, const std::wstring& text) {
  HWND control = GetDlgItem(hwnd_, IDC_DASH_MESSAGE);
  if (control == nullptr) return;
  textColors_[control] = kind == MessageKind::Error ? kError : kind == MessageKind::Success ? kSuccess : kMuted;
  SetWindowTextW(control, text.c_str());
  InvalidateRect(control, nullptr, TRUE);
}

std::wstring App::describeError(const ApiClient::Error& error) const {
  std::wstring text = toWide(error.what());
  if (!error.fields().empty()) {
    for (const auto& [field, message] : error.fields()) {
      text += L"\r\n" + toWide(field) + L": " + toWide(message);
    }
  }
  return text;
}

void App::refreshSwatches() {
  for (const Swatch& swatch : swatches_) {
    if (swatch.hwnd != nullptr) InvalidateRect(swatch.hwnd, nullptr, TRUE);
  }
}

void App::updateAvatarPreview() {
  std::wstring hex;
  COLORREF color{};
  if (parseHexColor(getText(IDC_PROFILE_COLOR), hex, color)) avatarColor_ = color;
  avatarInitials_ = initialsFrom(trimWide(getText(IDC_PROFILE_NAME)));
  if (avatarHwnd_ != nullptr) InvalidateRect(avatarHwnd_, nullptr, TRUE);
}

void App::populateDashboard() {
  const User& user = session_.user;
  setText(IDC_DASH_WELCOME, L"Welcome back, " + toWide(user.displayName));
  setText(IDC_PROFILE_NAME, toWide(user.displayName));
  setText(IDC_PROFILE_BIO, toWide(user.bio));
  selectedColor_ = upperWide(toWide(user.avatarColor));
  setText(IDC_PROFILE_COLOR, selectedColor_);
  refreshSwatches();
  updateAvatarPreview();

  std::wstring facts;
  facts += L"Username: @" + toWide(user.username) + L"\r\n";
  facts += L"Role: " + toWide(user.role) + L"\r\n";
  facts += L"Member since: " + formatUtc(user.createdAt) + L"\r\n";
  facts += L"Session expires: " + formatUtc(session_.expiresAt);
  setText(IDC_DASH_ACCOUNT, facts);
  setMessage(MessageKind::None, L"");
  showScreen(ScreenDashboard);
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void App::onLogin() {
  setText(IDC_LOGIN_ERROR, L"");
  const std::string server = toUtf8(trimWide(getText(IDC_LOGIN_SERVER)));
  const std::string login = toUtf8(trimWide(getText(IDC_LOGIN_USER)));
  const std::string password = toUtf8(getText(IDC_LOGIN_PASS));
  if (!ApiClient::isValidBaseUrl(server)) {
    setText(IDC_LOGIN_ERROR, L"Server URL must look like http://host:port, for example http://127.0.0.1:8080.");
    return;
  }
  if (login.empty() || password.empty()) {
    setText(IDC_LOGIN_ERROR, L"Enter your username (or email) and your password.");
    return;
  }
  api_.setBaseUrl(server);
  const HCURSOR previousCursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
  try {
    session_ = api_.login(login, password);
    SetCursor(previousCursor);
    populateDashboard();
    return;
  } catch (const ApiClient::Error& error) {
    setText(IDC_LOGIN_ERROR, describeError(error));
  } catch (const std::exception& error) {
    setText(IDC_LOGIN_ERROR, L"Unexpected error: " + toWide(error.what()));
  }
  SetCursor(previousCursor);
}

void App::onRegister() {
  setText(IDC_REG_ERROR, L"");
  const std::string username = toUtf8(trimWide(getText(IDC_REG_USER)));
  const std::string email = toUtf8(trimWide(getText(IDC_REG_EMAIL)));
  const std::string displayName = toUtf8(trimWide(getText(IDC_REG_NAME)));
  const std::string password = toUtf8(getText(IDC_REG_PASS));
  if (username.empty() || email.empty() || password.empty()) {
    setText(IDC_REG_ERROR, L"Username, email and password are required.");
    return;
  }
  const HCURSOR previousCursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
  try {
    session_ = api_.registerAccount(username, email, password, displayName);
    SetCursor(previousCursor);
    setText(IDC_REG_PASS, L"");
    populateDashboard();
    return;
  } catch (const ApiClient::Error& error) {
    setText(IDC_REG_ERROR, describeError(error));
  } catch (const std::exception& error) {
    setText(IDC_REG_ERROR, L"Unexpected error: " + toWide(error.what()));
  }
  SetCursor(previousCursor);
}

void App::onSaveProfile() {
  const std::wstring displayName = trimWide(getText(IDC_PROFILE_NAME));
  const std::string bio = toUtf8(getText(IDC_PROFILE_BIO));
  std::wstring colorHex;
  COLORREF color{};
  if (displayName.empty()) {
    setMessage(MessageKind::Error, L"Display name must be at least 1 character long.");
    SetFocus(GetDlgItem(hwnd_, IDC_PROFILE_NAME));
    return;
  }
  if (!parseHexColor(getText(IDC_PROFILE_COLOR), colorHex, color)) {
    setMessage(MessageKind::Error, L"Avatar colour must be a hex colour like #6366F1.");
    SetFocus(GetDlgItem(hwnd_, IDC_PROFILE_COLOR));
    return;
  }
  const HCURSOR previousCursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
  try {
    const User updated = api_.updateProfile(toUtf8(displayName), bio, toUtf8(colorHex));
    session_.user = updated;
    SetCursor(previousCursor);
    setText(IDC_DASH_WELCOME, L"Welcome back, " + toWide(updated.displayName));
    selectedColor_ = colorHex;
    setText(IDC_PROFILE_COLOR, selectedColor_);
    refreshSwatches();
    updateAvatarPreview();
    setMessage(MessageKind::Success, L"Profile saved.");
    return;
  } catch (const ApiClient::Error& error) {
    if (error.status() == 401) {
      SetCursor(previousCursor);
      api_.clearSession();
      session_ = Session{};
      setText(IDC_LOGIN_ERROR, L"Your session expired. Sign in again.");
      showScreen(ScreenLogin);
      return;
    }
    setMessage(MessageKind::Error, describeError(error));
  } catch (const std::exception& error) {
    setMessage(MessageKind::Error, L"Unexpected error: " + toWide(error.what()));
  }
  SetCursor(previousCursor);
}

void App::onLogout() {
  const HCURSOR previousCursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
  api_.logout();
  SetCursor(previousCursor);
  session_ = Session{};
  setText(IDC_LOGIN_PASS, L"");
  setText(IDC_LOGIN_ERROR, L"");
  showScreen(ScreenLogin);
}

void App::onEnterPressed(HWND focus) {
  if (focus == nullptr) return;
  for (HWND edit : editControls_) {
    if (edit == focus) {
      if (current_ == ScreenLogin) {
        onLogin();
      } else if (current_ == ScreenRegister) {
        onRegister();
      } else if (current_ == ScreenDashboard) {
        onSaveProfile();
      }
      return;
    }
  }
  wchar_t className[32];
  if (GetClassNameW(focus, className, 32) > 0 && lstrcmpiW(className, L"Button") == 0) {
    SendMessageW(focus, BM_CLICK, 0, 0);
  }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
  App app(instance);
  return app.run(showCommand);
}
