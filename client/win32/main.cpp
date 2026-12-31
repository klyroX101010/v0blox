// v0blox native Windows client (Win32 GUI, C++20).
// Screens: sign in, create account, dashboard with profile editor.
// Custom-drawn dark interface: sidebar, rounded cards and fields, gradient buttons.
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
  IDC_DASH_SIDEBAR_NAME,
  IDC_DASH_SIDEBAR_USER,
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
constexpr COLORREF kSidebarBg = RGB(14, 17, 32);
constexpr COLORREF kCardBg = RGB(18, 21, 34);
constexpr COLORREF kFieldBg = RGB(13, 16, 28);
constexpr COLORREF kUserCardBg = RGB(23, 27, 48);
constexpr COLORREF kNavPillBg = RGB(35, 31, 74);
constexpr COLORREF kBorder = RGB(30, 36, 64);
constexpr COLORREF kBorderHi = RGB(38, 44, 73);
constexpr COLORREF kFieldBorder = RGB(52, 60, 99);
constexpr COLORREF kNavPillBorder = RGB(74, 62, 160);
constexpr COLORREF kAccent = RGB(124, 92, 255);
constexpr COLORREF kAccent2 = RGB(56, 189, 248);
constexpr COLORREF kAccentLight = RGB(125, 211, 252);
constexpr COLORREF kText = RGB(238, 241, 255);
constexpr COLORREF kLabel = RGB(203, 210, 232);
constexpr COLORREF kMuted = RGB(154, 163, 199);
constexpr COLORREF kFaint = RGB(110, 120, 155);
constexpr COLORREF kError = RGB(248, 113, 113);
constexpr COLORREF kSuccess = RGB(134, 239, 172);
constexpr COLORREF kSoon = RGB(251, 191, 36);
constexpr COLORREF kWhite = RGB(255, 255, 255);

constexpr int kClientWidth = 880;
constexpr int kClientHeight = 700;
constexpr int kSidebarWidth = 268;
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
// GDI drawing helpers
// ---------------------------------------------------------------------------

COLOR16 channel16(BYTE value) {
  return static_cast<COLOR16>(static_cast<unsigned int>(value) * 257u);
}

// Fills a rectangle with a smooth two-colour gradient (msimg32.dll).
void gradientRect(HDC dc, const RECT& rc, COLORREF first, COLORREF second, bool horizontal) {
  TRIVERTEX vert[2]{};
  vert[0].x = rc.left;
  vert[0].y = rc.top;
  vert[0].Red = channel16(GetRValue(first));
  vert[0].Green = channel16(GetGValue(first));
  vert[0].Blue = channel16(GetBValue(first));
  vert[1].x = rc.right;
  vert[1].y = rc.bottom;
  vert[1].Red = channel16(GetRValue(second));
  vert[1].Green = channel16(GetGValue(second));
  vert[1].Blue = channel16(GetBValue(second));
  GRADIENT_RECT block{0, 1};
  GradientFill(dc, vert, 2, &block, 1, horizontal ? GRADIENT_FILL_RECT_H : GRADIENT_FILL_RECT_V);
}

void gradientRoundRect(HDC dc, const RECT& rc, int radius, COLORREF first, COLORREF second, bool horizontal) {
  const HRGN region = CreateRoundRectRgn(rc.left, rc.top, rc.right + 1, rc.bottom + 1, radius * 2, radius * 2);
  if (region == nullptr) {
    gradientRect(dc, rc, first, second, horizontal);
    return;
  }
  const int saved = SaveDC(dc);
  SelectClipRgn(dc, region);
  gradientRect(dc, rc, first, second, horizontal);
  RestoreDC(dc, saved);
  DeleteObject(region);
}

void fillRounded(HDC dc, const RECT& rc, int radius, COLORREF fill, COLORREF border, int borderWidth) {
  const HBRUSH brush = CreateSolidBrush(fill);
  const HPEN pen = borderWidth > 0 ? CreatePen(PS_SOLID, borderWidth, border)
                                   : static_cast<HPEN>(GetStockObject(NULL_PEN));
  const HGDIOBJ oldBrush = SelectObject(dc, brush);
  const HGDIOBJ oldPen = SelectObject(dc, pen);
  RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, radius * 2, radius * 2);
  SelectObject(dc, oldPen);
  SelectObject(dc, oldBrush);
  if (borderWidth > 0) DeleteObject(pen);
  DeleteObject(brush);
}

// ---------------------------------------------------------------------------
// Application
// ---------------------------------------------------------------------------

class App {
 public:
  explicit App(HINSTANCE instance)
      : instance_(instance), api_(defaultServerUrl()) {}

  ~App() {
    destroyFonts();
    for (const auto& entry : brushes_) {
      if (entry.second != nullptr) DeleteObject(entry.second);
    }
  }

  App(const App&) = delete;
  App& operator=(const App&) = delete;

  int run(int showCommand);

 private:
  enum Screen { ScreenLogin = 0, ScreenRegister = 1, ScreenDashboard = 2, ScreenCount = 3 };
  enum class MessageKind { None, Success, Error };
  enum class ButtonKind { Primary, Secondary, Ghost };

  struct Swatch {
    int id = 0;
    std::wstring hex;
    COLORREF color = 0;
    HWND hwnd = nullptr;
  };

  struct ButtonStyle {
    ButtonKind kind = ButtonKind::Primary;
    COLORREF backdrop = kBg;
  };

  struct StaticStyle {
    COLORREF text = kText;
    COLORREF bg = kBg;
  };

  // An edit box plus the rounded field frame the window paints around it.
  struct FieldBox {
    HWND hwnd = nullptr;
    int id = 0;
    RECT box{};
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
  static LRESULT CALLBACK controlProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
  LRESULT handleMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
  void onControlMouseMove(HWND control);
  void setHovered(HWND control);

  // --- setup ----------------------------------------------------------------
  void createFonts();
  void destroyFonts();
  void createControls(HWND hwnd);
  HBRUSH brushFor(COLORREF color);
  void trackControl(HWND control);
  HWND addStatic(int id, const std::wstring& text, int x, int y, int w, int h, HFONT font, COLORREF color,
                 COLORREF bg, DWORD align = SS_LEFT);
  HWND addEdit(int id, const std::wstring& text, int x, int y, int w, int h, DWORD extraStyle = 0);
  HWND addButton(int id, const std::wstring& text, int x, int y, int w, int h, ButtonKind kind = ButtonKind::Primary,
                 COLORREF backdrop = kBg);
  void addSwatch(int index, int x, int y, int size);
  void createPresets();

  // --- painting -------------------------------------------------------------
  void paintWindow(HDC dc, const RECT& client);
  void paintBrand(HDC dc);
  void paintFooter(HDC dc);
  void paintDashboardChrome(HDC dc);
  void paintFields(HDC dc);
  void paintButton(const DRAWITEMSTRUCT& item);
  void paintSwatch(const DRAWITEMSTRUCT& item);
  void paintAvatar(HDC dc, const RECT& rect);

  // --- screens --------------------------------------------------------------
  void showScreen(Screen screen);
  void setText(int id, const std::wstring& text);
  std::wstring getText(int id) const;
  void setMessage(MessageKind kind, const std::wstring& text);
  void updateAvatarPreview();
  void refreshSwatches();
  void populateDashboard();
  void setFocusedField(int index);
  std::wstring describeError(const ApiClient::Error& error) const;

  // --- actions --------------------------------------------------------------
  void setBusy(int buttonId, bool busy, const wchar_t* busyLabel, const wchar_t* normalLabel);
  void onLogin();
  void onRegister();
  void onSaveProfile();
  void onLogout();
  void onEnterPressed(HWND focus);
  void onEscapePressed();
  void goToScreen(Screen screen);

  HINSTANCE instance_ = nullptr;
  HWND hwnd_ = nullptr;
  HWND avatarHwnd_ = nullptr;
  std::map<COLORREF, HBRUSH> brushes_;

  HFONT fontBrand_ = nullptr;
  HFONT fontGlyph_ = nullptr;
  HFONT fontHeading_ = nullptr;
  HFONT fontHeadline_ = nullptr;
  HFONT fontSection_ = nullptr;
  HFONT fontBody_ = nullptr;
  HFONT fontBold_ = nullptr;
  HFONT fontLabel_ = nullptr;
  HFONT fontSmall_ = nullptr;
  HFONT fontAvatar_ = nullptr;

  ApiClient api_;
  Session session_;
  Screen current_ = ScreenLogin;

  std::vector<HWND> screenControls_[ScreenCount];
  std::vector<HWND> editControls_;  // controls that submit the form on Enter
  std::map<HWND, StaticStyle> staticStyles_;
  std::map<HWND, ButtonStyle> buttonKinds_;
  std::map<HWND, WNDPROC> originalControlProcs_;
  HWND hoveredControl_ = nullptr;
  std::vector<FieldBox> fields_;
  int focusedField_ = -1;
  std::vector<Swatch> swatches_;
  std::wstring selectedColor_ = L"#6366F1";
  COLORREF avatarColor_ = RGB(99, 102, 241);
  std::wstring avatarInitials_ = L"?";
};

// ---------------------------------------------------------------------------
// Window creation and setup
// ---------------------------------------------------------------------------

int App::run(int showCommand) {
  HICON icon = LoadIconW(instance_, MAKEINTRESOURCEW(1));

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = &App::windowProc;
  wc.hInstance = instance_;
  wc.hIcon = icon;
  wc.hIconSm = icon;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = brushFor(kBg);
  wc.lpszClassName = kWindowClass;
  if (RegisterClassExW(&wc) == 0) return 1;

  WNDCLASSEXW avatarClass{};
  avatarClass.cbSize = sizeof(avatarClass);
  avatarClass.lpfnWndProc = &App::avatarProc;
  avatarClass.hInstance = instance_;
  avatarClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  avatarClass.lpszClassName = kAvatarClass;
  if (RegisterClassExW(&avatarClass) == 0) return 1;

  const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
  RECT rect{0, 0, kClientWidth, kClientHeight};
  AdjustWindowRectEx(&rect, style, FALSE, WS_EX_CONTROLPARENT);

  hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT, kWindowClass, L"v0blox", style, CW_USEDEFAULT, CW_USEDEFAULT,
                          rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, instance_, this);
  if (hwnd_ == nullptr) return 1;

  ShowWindow(hwnd_, showCommand);
  UpdateWindow(hwnd_);

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    // Enter submits the current form or clicks the focused button; Esc returns to sign in.
    if (msg.message == WM_KEYDOWN && (msg.wParam == VK_RETURN || msg.wParam == VK_ESCAPE) && hwnd_ != nullptr &&
        GetAncestor(msg.hwnd, GA_ROOT) == hwnd_) {
      if (msg.wParam == VK_RETURN) {
        onEnterPressed(GetFocus());
      } else {
        onEscapePressed();
      }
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

LRESULT CALLBACK App::controlProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  App* app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  WNDPROC original = nullptr;
  if (app != nullptr) {
    const auto it = app->originalControlProcs_.find(hwnd);
    if (it != app->originalControlProcs_.end()) original = it->second;
    if (message == WM_MOUSEMOVE) {
      app->onControlMouseMove(hwnd);
    } else if (message == WM_MOUSELEAVE) {
      app->setHovered(nullptr);
    } else if (message == WM_NCDESTROY) {
      if (it != app->originalControlProcs_.end()) app->originalControlProcs_.erase(it);
      if (app->hoveredControl_ == hwnd) app->hoveredControl_ = nullptr;
    }
  }
  if (original != nullptr) return CallWindowProcW(original, hwnd, message, wParam, lParam);
  return DefWindowProcW(hwnd, message, wParam, lParam);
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

void App::onControlMouseMove(HWND control) {
  TRACKMOUSEEVENT tracking{};
  tracking.cbSize = sizeof(tracking);
  tracking.dwFlags = TME_LEAVE;
  tracking.hwndTrack = control;
  TrackMouseEvent(&tracking);
  setHovered(control);
}

void App::setHovered(HWND control) {
  if (hoveredControl_ == control) return;
  if (hoveredControl_ != nullptr) InvalidateRect(hoveredControl_, nullptr, FALSE);
  hoveredControl_ = control;
  if (hoveredControl_ != nullptr) InvalidateRect(hoveredControl_, nullptr, FALSE);
}

HBRUSH App::brushFor(COLORREF color) {
  const auto it = brushes_.find(color);
  if (it != brushes_.end()) return it->second;
  const HBRUSH brush = CreateSolidBrush(color);
  brushes_[color] = brush;
  return brush;
}

void App::trackControl(HWND control) {
  SetWindowLongPtrW(control, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  const LONG_PTR previous = SetWindowLongPtrW(control, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&App::controlProc));
  originalControlProcs_[control] = reinterpret_cast<WNDPROC>(previous);
}

void App::paintAvatar(HDC dc, const RECT& rect) {
  RECT full = rect;
  FillRect(dc, &full, brushFor(kUserCardBg));
  const HBRUSH brush = CreateSolidBrush(avatarColor_);
  const HPEN pen = CreatePen(PS_SOLID, 2, kWhite);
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
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  SelectObject(dc, oldFont);
}

void App::createFonts() {
  auto makeFont = [](int height, int weight) {
    return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
  };
  fontBrand_ = makeFont(24, FW_BOLD);
  fontGlyph_ = makeFont(19, FW_BOLD);
  fontHeading_ = makeFont(27, FW_BOLD);
  fontHeadline_ = makeFont(20, FW_BOLD);
  fontSection_ = makeFont(16, kFwSemiBold);
  fontBody_ = makeFont(15, FW_NORMAL);
  fontBold_ = makeFont(15, kFwSemiBold);
  fontLabel_ = makeFont(13, kFwSemiBold);
  fontSmall_ = makeFont(12, FW_NORMAL);
  fontAvatar_ = makeFont(22, FW_BOLD);
}

void App::destroyFonts() {
  for (HFONT* font : {&fontBrand_, &fontGlyph_, &fontHeading_, &fontHeadline_, &fontSection_, &fontBody_, &fontBold_,
                      &fontLabel_, &fontSmall_, &fontAvatar_}) {
    if (*font != nullptr) {
      DeleteObject(*font);
      *font = nullptr;
    }
  }
}

HWND App::addStatic(int id, const std::wstring& text, int x, int y, int w, int h, HFONT font, COLORREF color,
                    COLORREF bg, DWORD align) {
  HWND control = CreateWindowExW(0, L"STATIC", text.c_str(), WS_CHILD | align | SS_NOPREFIX, x, y, w, h, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
  SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
  staticStyles_[control] = StaticStyle{color, bg};
  screenControls_[current_].push_back(control);
  return control;
}

HWND App::addEdit(int id, const std::wstring& text, int x, int y, int w, int h, DWORD extraStyle) {
  HWND control = CreateWindowExW(0, L"EDIT", text.c_str(), WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | extraStyle, x, y, w,
                                 h, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
  SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(fontBody_), TRUE);
  SendMessageW(control, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8));
  screenControls_[current_].push_back(control);
  editControls_.push_back(control);
  FieldBox field;
  field.hwnd = control;
  field.id = id;
  field.box = RECT{x - 4, y - 4, x + w + 4, y + h + 4};
  fields_.push_back(field);
  return control;
}

HWND App::addButton(int id, const std::wstring& text, int x, int y, int w, int h, ButtonKind kind, COLORREF backdrop) {
  HWND control = CreateWindowExW(0, L"BUTTON", text.c_str(), WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, x, y, w, h, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
  SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(fontBold_), TRUE);
  buttonKinds_[control] = ButtonStyle{kind, backdrop};
  trackControl(control);
  screenControls_[current_].push_back(control);
  return control;
}

void App::addSwatch(int index, int x, int y, int size) {
  Swatch swatch;
  swatch.id = IDC_SWATCH_FIRST + index;
  swatch.hex = swatches_[static_cast<std::size_t>(index)].hex;
  swatch.color = swatches_[static_cast<std::size_t>(index)].color;
  HWND control = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, x, y, size, size, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(swatch.id)), instance_, nullptr);
  swatch.hwnd = control;
  swatches_[static_cast<std::size_t>(index)] = swatch;
  trackControl(control);
  screenControls_[current_].push_back(control);
}

void App::createPresets() {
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
}

void App::createControls(HWND hwnd) {
  (void)hwnd;
  createFonts();
  createPresets();

  // Sidebar statics shared by the two account screens (painted sidebar: flat kSidebarBg).
  auto addAuthSidebar = [this]() {
    addStatic(0, L"Your world starts here.", 32, 392, 212, 62, fontHeadline_, kText, kSidebarBg);
    addStatic(0, L"Create an account to build your avatar, publish worlds and play with friends.", 32, 466, 212, 84,
              fontBody_, kMuted, kSidebarBg);
    addStatic(0, L"\u2022  Secure accounts\r\n\u2022  A profile that is yours\r\n\u2022  Native Windows app", 32, 578,
              212, 64, fontSmall_, kMuted, kSidebarBg);
  };

  // ---------------- Sign in ----------------
  current_ = ScreenLogin;
  addAuthSidebar();
  addStatic(0, L"Welcome back", 308, 84, 500, 38, fontHeading_, kText, kBg);
  addStatic(0, L"Sign in with your username or email to continue.", 308, 128, 520, 22, fontBody_, kMuted, kBg);
  addStatic(0, L"Username or email", 308, 184, 400, 18, fontLabel_, kLabel, kBg);
  addEdit(IDC_LOGIN_USER, L"", 308, 206, 452, 36);
  addStatic(0, L"Password", 308, 262, 400, 18, fontLabel_, kLabel, kBg);
  addEdit(IDC_LOGIN_PASS, L"", 308, 284, 452, 36, ES_PASSWORD);
  addStatic(IDC_LOGIN_ERROR, L"", 308, 334, 532, 44, fontBody_, kError, kBg);
  addButton(IDC_BTN_LOGIN, L"Sign in", 308, 390, 150, 42, ButtonKind::Primary);
  addButton(IDC_BTN_GO_REGISTER, L"New here? Create an account", 472, 390, 250, 42, ButtonKind::Ghost);
  addStatic(0, L"Server URL", 308, 464, 300, 18, fontLabel_, kLabel, kBg);
  addEdit(IDC_LOGIN_SERVER, toWide(api_.baseUrl()), 308, 486, 452, 36);
  addStatic(0, L"Address of the v0blox server, for example http://127.0.0.1:8080", 308, 536, 532, 18, fontSmall_,
            kMuted, kBg);

  // ---------------- Create account ----------------
  current_ = ScreenRegister;
  addAuthSidebar();
  addStatic(0, L"Create your account", 308, 64, 532, 38, fontHeading_, kText, kBg);
  addStatic(0, L"Claim your username and set up your player profile.", 308, 106, 532, 22, fontBody_, kMuted, kBg);
  addStatic(0, L"Username", 308, 152, 400, 18, fontLabel_, kLabel, kBg);
  addEdit(IDC_REG_USER, L"", 308, 174, 452, 36);
  addStatic(0, L"Email", 308, 228, 400, 18, fontLabel_, kLabel, kBg);
  addEdit(IDC_REG_EMAIL, L"", 308, 250, 452, 36);
  addStatic(0, L"Display name (optional)", 308, 304, 400, 18, fontLabel_, kLabel, kBg);
  addEdit(IDC_REG_NAME, L"", 308, 326, 452, 36);
  addStatic(0, L"Password", 308, 384, 400, 18, fontLabel_, kLabel, kBg);
  addEdit(IDC_REG_PASS, L"", 308, 406, 452, 36, ES_PASSWORD);
  addStatic(IDC_REG_ERROR, L"", 308, 454, 532, 44, fontBody_, kError, kBg);
  addButton(IDC_BTN_REGISTER, L"Create account", 308, 510, 160, 42, ButtonKind::Primary);
  addButton(IDC_BTN_GO_LOGIN, L"Back to sign in", 480, 510, 140, 42, ButtonKind::Secondary);
  addStatic(0, L"Username: 3-20 letters, digits or underscore. Password: at least 8 characters.", 308, 570, 532, 18,
            fontSmall_, kMuted, kBg);

  // ---------------- Dashboard ----------------
  current_ = ScreenDashboard;

  // Sidebar: user card, navigation, sign out.
  avatarHwnd_ = CreateWindowExW(0, kAvatarClass, L"", WS_CHILD, 36, 124, 64, 64, hwnd_,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_DASH_AVATAR)), instance_, this);
  screenControls_[current_].push_back(avatarHwnd_);
  addStatic(IDC_DASH_SIDEBAR_NAME, L"", 112, 130, 124, 20, fontBold_, kText, kUserCardBg);
  addStatic(IDC_DASH_SIDEBAR_USER, L"", 112, 154, 124, 18, fontSmall_, kMuted, kUserCardBg);
  addStatic(0, L"NAVIGATION", 32, 230, 200, 16, fontLabel_, kFaint, kSidebarBg);
  addStatic(0, L"Overview", 48, 268, 150, 20, fontBold_, kText, kNavPillBg);
  struct NavItem {
    const wchar_t* title;
    int y;
  };
  const NavItem upcoming[] = {{L"Discover", 306}, {L"Creator Studio", 350}, {L"Marketplace", 394},
                              {L"Friends & Chat", 438}};
  for (const NavItem& item : upcoming) {
    addStatic(0, item.title, 48, item.y + 10, 150, 20, fontBody_, kMuted, kSidebarBg);
    addStatic(0, L"Soon", 192, item.y + 11, 44, 18, fontSmall_, kSoon, kSidebarBg);
  }
  addButton(IDC_BTN_LOGOUT, L"Sign out", 24, 628, 220, 40, ButtonKind::Secondary, kSidebarBg);

  // Content: heading, profile card, account card.
  addStatic(IDC_DASH_WELCOME, L"Welcome back", 308, 66, 520, 36, fontHeading_, kText, kBg, SS_LEFT | SS_ENDELLIPSIS);
  addStatic(0, L"Manage your profile and account.", 308, 108, 520, 20, fontBody_, kMuted, kBg);
  addStatic(0, L"Your profile", 312, 160, 300, 22, fontSection_, kText, kCardBg);
  addStatic(0, L"Changes are saved to your account right away.", 312, 184, 420, 18, fontSmall_, kMuted, kCardBg);
  addStatic(IDC_DASH_MESSAGE, L"", 312, 208, 516, 32, fontBody_, kMuted, kCardBg);
  addStatic(0, L"Display name", 312, 248, 200, 18, fontLabel_, kLabel, kCardBg);
  addEdit(IDC_PROFILE_NAME, L"", 312, 270, 360, 36);
  addStatic(0, L"Bio", 312, 314, 100, 18, fontLabel_, kLabel, kCardBg);
  addEdit(IDC_PROFILE_BIO, L"", 312, 336, 516, 60, ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL);
  addStatic(0, L"Avatar colour", 312, 410, 120, 18, fontLabel_, kLabel, kCardBg);
  addEdit(IDC_PROFILE_COLOR, selectedColor_, 312, 432, 110, 32);
  for (int i = 0; i < static_cast<int>(swatches_.size()); ++i) addSwatch(i, 444 + i * 36, 431, 32);
  addButton(IDC_BTN_SAVE, L"Save profile", 312, 490, 140, 40, ButtonKind::Primary);
  addStatic(0, L"Account", 312, 574, 200, 20, fontSection_, kText, kCardBg);
  addStatic(IDC_DASH_ACCOUNT, L"", 312, 602, 516, 60, fontSmall_, kMuted, kCardBg);

  for (auto& controls : screenControls_) {
    for (HWND control : controls) ShowWindow(control, SW_HIDE);
  }
  showScreen(ScreenLogin);
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------

void App::paintWindow(HDC dc, const RECT& client) {
  RECT full = client;
  FillRect(dc, &full, brushFor(kBg));

  RECT sidebar{client.left, client.top, client.left + kSidebarWidth, client.bottom};
  FillRect(dc, &sidebar, brushFor(kSidebarBg));
  const HPEN pen = CreatePen(PS_SOLID, 1, kBorder);
  const HGDIOBJ oldPen = SelectObject(dc, pen);
  MoveToEx(dc, client.left + kSidebarWidth - 1, client.top, nullptr);
  LineTo(dc, client.left + kSidebarWidth - 1, client.bottom);
  SelectObject(dc, oldPen);
  DeleteObject(pen);

  if (current_ == ScreenDashboard) paintDashboardChrome(dc);
  paintFields(dc);
  paintBrand(dc);
  paintFooter(dc);
}

void App::paintBrand(HDC dc) {
  const RECT mark{32, 26, 72, 66};
  gradientRoundRect(dc, mark, 10, kAccent, kAccent2, true);

  const HGDIOBJ oldFont = SelectObject(dc, fontGlyph_);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, kWhite);
  RECT glyphRect = mark;
  DrawTextW(dc, L"V", 1, &glyphRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  SelectObject(dc, fontBrand_);
  SIZE firstSize{};
  GetTextExtentPoint32W(dc, L"v0", 2, &firstSize);
  RECT wordRect{82, 26, 262, 66};
  SetTextColor(dc, kText);
  RECT firstRect = wordRect;
  DrawTextW(dc, L"v0", 2, &firstRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  SetTextColor(dc, kAccent2);
  RECT secondRect = wordRect;
  secondRect.left += firstSize.cx;
  DrawTextW(dc, L"blox", 4, &secondRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  SelectObject(dc, oldFont);
}

void App::paintFooter(HDC dc) {
  const HGDIOBJ oldFont = SelectObject(dc, fontSmall_);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, kFaint);
  RECT footer{32, 666, 260, 684};
  DrawTextW(dc, L"v0blox client  \u00B7  v0.3.0", -1, &footer, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  SelectObject(dc, oldFont);
}

void App::paintDashboardChrome(HDC dc) {
  fillRounded(dc, RECT{24, 108, 244, 208}, 12, kUserCardBg, kBorderHi, 1);      // user card
  fillRounded(dc, RECT{20, 258, 248, 298}, 10, kNavPillBg, kNavPillBorder, 1);  // active nav item
  fillRounded(dc, RECT{288, 144, 852, 548}, 16, kCardBg, kBorderHi, 1);         // profile card
  fillRounded(dc, RECT{288, 562, 852, 678}, 16, kCardBg, kBorderHi, 1);         // account card
}

void App::paintFields(HDC dc) {
  for (int i = 0; i < static_cast<int>(fields_.size()); ++i) {
    const FieldBox& field = fields_[static_cast<std::size_t>(i)];
    if (IsWindowVisible(field.hwnd) == FALSE) continue;
    const bool focused = i == focusedField_;
    fillRounded(dc, field.box, 8, kFieldBg, focused ? kAccent : kFieldBorder, focused ? 2 : 1);
  }
}

void App::paintButton(const DRAWITEMSTRUCT& item) {
  const auto styleIt = buttonKinds_.find(item.hwndItem);
  const ButtonStyle style = styleIt != buttonKinds_.end() ? styleIt->second : ButtonStyle{};
  HDC dc = item.hDC;
  const RECT rc = item.rcItem;
  const bool disabled = (item.itemState & ODS_DISABLED) != 0;
  const bool pressed = (item.itemState & ODS_SELECTED) != 0;
  const bool focused = (item.itemState & ODS_FOCUS) != 0 && !disabled;
  const bool hovered = hoveredControl_ == item.hwndItem && !disabled;

  RECT backdrop = rc;
  FillRect(dc, &backdrop, brushFor(style.backdrop));

  wchar_t text[128]{};
  GetWindowTextW(item.hwndItem, text, 128);
  const HFONT font = reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0));
  const HGDIOBJ oldFont = font != nullptr ? SelectObject(dc, font) : nullptr;
  SetBkMode(dc, TRANSPARENT);

  if (style.kind == ButtonKind::Primary) {
    COLORREF first = RGB(124, 92, 255);
    COLORREF second = RGB(56, 189, 248);
    COLORREF textColor = kWhite;
    if (disabled) {
      first = RGB(46, 44, 82);
      second = RGB(36, 62, 82);
      textColor = RGB(150, 156, 190);
    } else if (pressed) {
      first = RGB(98, 72, 224);
      second = RGB(36, 160, 214);
    }
    gradientRoundRect(dc, rc, 10, first, second, true);
    SetTextColor(dc, textColor);
    RECT textRect = rc;
    DrawTextW(dc, text, -1, &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (focused) {
      const HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
      const HPEN ring = CreatePen(PS_SOLID, 2, kWhite);
      const HGDIOBJ oldPen = SelectObject(dc, ring);
      RoundRect(dc, rc.left + 3, rc.top + 3, rc.right - 3, rc.bottom - 3, 14, 14);
      SelectObject(dc, oldPen);
      SelectObject(dc, oldBrush);
      DeleteObject(ring);
    }
  } else if (style.kind == ButtonKind::Secondary) {
    const COLORREF fill = pressed ? RGB(30, 35, 62) : hovered ? RGB(28, 33, 58) : RGB(23, 27, 48);
    const COLORREF border = focused ? kAccent : hovered ? RGB(90, 100, 160) : kBorderHi;
    fillRounded(dc, rc, 10, fill, border, focused ? 2 : 1);
    SetTextColor(dc, disabled ? RGB(120, 126, 155) : kText);
    RECT textRect = rc;
    DrawTextW(dc, text, -1, &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  } else {
    SetTextColor(dc, disabled ? RGB(110, 120, 160) : pressed ? RGB(14, 165, 233) : hovered ? kAccentLight : kAccent2);
    RECT textRect = rc;
    DrawTextW(dc, text, -1, &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (hovered && !pressed) {
      // Underline on hover, like a web link.
      SIZE textSize{};
      GetTextExtentPoint32W(dc, text, lstrlenW(text), &textSize);
      const int left = rc.left + ((rc.right - rc.left) - textSize.cx) / 2;
      const int lineY = rc.top + (rc.bottom - rc.top) / 2 + textSize.cy / 2 + 1;
      const HPEN underlinePen = CreatePen(PS_SOLID, 1, kAccentLight);
      const HGDIOBJ oldPen = SelectObject(dc, underlinePen);
      MoveToEx(dc, left, lineY, nullptr);
      LineTo(dc, left + textSize.cx, lineY);
      SelectObject(dc, oldPen);
      DeleteObject(underlinePen);
    }
    if (focused) {
      const HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
      const HPEN ring = CreatePen(PS_SOLID, 1, kAccent);
      const HGDIOBJ oldPen = SelectObject(dc, ring);
      RoundRect(dc, rc.left + 2, rc.top + 2, rc.right - 2, rc.bottom - 2, 14, 14);
      SelectObject(dc, oldPen);
      SelectObject(dc, oldBrush);
      DeleteObject(ring);
    }
  }
  if (oldFont != nullptr) SelectObject(dc, oldFont);
}

void App::paintSwatch(const DRAWITEMSTRUCT& item) {
  const int index = static_cast<int>(item.CtlID) - IDC_SWATCH_FIRST;
  if (index < 0 || index >= static_cast<int>(swatches_.size())) return;
  const Swatch& swatch = swatches_[static_cast<std::size_t>(index)];
  HDC dc = item.hDC;
  const RECT rc = item.rcItem;
  RECT backdrop = rc;
  FillRect(dc, &backdrop, brushFor(kCardBg));

  const HBRUSH fill = CreateSolidBrush(swatch.color);
  const HGDIOBJ oldBrush = SelectObject(dc, fill);
  const HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
  Ellipse(dc, rc.left + 4, rc.top + 4, rc.right - 4, rc.bottom - 4);
  SelectObject(dc, oldPen);
  SelectObject(dc, oldBrush);
  DeleteObject(fill);

  const bool selected = swatch.hex == selectedColor_;
  const bool hovered = hoveredControl_ == item.hwndItem;
  if (selected || hovered) {
    const HPEN ring = CreatePen(PS_SOLID, 2, selected ? kWhite : kAccentLight);
    const HGDIOBJ ringOldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    const HGDIOBJ ringOldPen = SelectObject(dc, ring);
    Ellipse(dc, rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1);
    SelectObject(dc, ringOldPen);
    SelectObject(dc, ringOldBrush);
    DeleteObject(ring);
  }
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

    case WM_PAINT: {
      PAINTSTRUCT paint{};
      HDC dc = BeginPaint(hwnd, &paint);
      RECT client{};
      GetClientRect(hwnd, &client);
      paintWindow(dc, client);
      EndPaint(hwnd, &paint);
      return 0;
    }

    case WM_CTLCOLORSTATIC: {
      HDC dc = reinterpret_cast<HDC>(wParam);
      HWND control = reinterpret_cast<HWND>(lParam);
      StaticStyle style;
      const auto it = staticStyles_.find(control);
      if (it != staticStyles_.end()) style = it->second;
      SetTextColor(dc, style.text);
      SetBkColor(dc, style.bg);
      SetBkMode(dc, OPAQUE);
      return reinterpret_cast<LRESULT>(brushFor(style.bg));
    }

    case WM_CTLCOLOREDIT: {
      HDC dc = reinterpret_cast<HDC>(wParam);
      SetTextColor(dc, kText);
      SetBkColor(dc, kFieldBg);
      SetBkMode(dc, OPAQUE);
      return reinterpret_cast<LRESULT>(brushFor(kFieldBg));
    }

    case WM_DRAWITEM: {
      const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
      if (item == nullptr) break;
      const int controlId = static_cast<int>(item->CtlID);
      if (controlId >= IDC_SWATCH_FIRST && controlId < IDC_SWATCH_FIRST + static_cast<int>(swatches_.size())) {
        paintSwatch(*item);
        return TRUE;
      }
      if (buttonKinds_.find(item->hwndItem) != buttonKinds_.end()) {
        paintButton(*item);
        return TRUE;
      }
      break;
    }

    case WM_COMMAND: {
      const int id = LOWORD(wParam);
      const int code = HIWORD(wParam);
      if (code == EN_SETFOCUS || code == EN_KILLFOCUS) {
        for (int i = 0; i < static_cast<int>(fields_.size()); ++i) {
          if (fields_[static_cast<std::size_t>(i)].id != id) continue;
          if (code == EN_SETFOCUS) {
            setFocusedField(i);
          } else if (focusedField_ == i) {
            setFocusedField(-1);
          }
          break;
        }
        return 0;
      }
      if (code == EN_CHANGE && id == IDC_PROFILE_COLOR) {
        std::wstring hex;
        COLORREF color{};
        selectedColor_ = parseHexColor(getText(IDC_PROFILE_COLOR), hex, color) ? hex : std::wstring();
        refreshSwatches();
        updateAvatarPreview();
        return 0;
      }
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

void App::setFocusedField(int index) {
  if (focusedField_ == index) return;
  if (focusedField_ >= 0) {
    InvalidateRect(hwnd_, &fields_[static_cast<std::size_t>(focusedField_)].box, FALSE);
  }
  focusedField_ = index;
  if (focusedField_ >= 0) {
    InvalidateRect(hwnd_, &fields_[static_cast<std::size_t>(focusedField_)].box, FALSE);
  }
}

void App::showScreen(Screen screen) {
  const int previousField = focusedField_;
  focusedField_ = -1;
  if (previousField >= 0) InvalidateRect(hwnd_, &fields_[static_cast<std::size_t>(previousField)].box, FALSE);
  hoveredControl_ = nullptr;
  current_ = screen;
  for (int i = 0; i < ScreenCount; ++i) {
    for (HWND control : screenControls_[i]) {
      ShowWindow(control, i == static_cast<int>(screen) ? SW_SHOW : SW_HIDE);
    }
  }
  InvalidateRect(hwnd_, nullptr, FALSE);

  if (screen == ScreenLogin) {
    HWND target = GetDlgItem(hwnd_, IDC_LOGIN_USER);
    if (target != nullptr) {
      SetFocus(target);
      SendMessageW(target, EM_SETSEL, 0, -1);
    }
  } else if (screen == ScreenRegister) {
    HWND target = GetDlgItem(hwnd_, IDC_REG_USER);
    if (target != nullptr) {
      SetFocus(target);
      SendMessageW(target, EM_SETSEL, 0, -1);
    }
  } else {
    if (HWND target = GetDlgItem(hwnd_, IDC_PROFILE_NAME)) SetFocus(target);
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
  StaticStyle style = staticStyles_[control];
  style.text = kind == MessageKind::Error ? kError : kind == MessageKind::Success ? kSuccess : kMuted;
  staticStyles_[control] = style;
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
    if (swatch.hwnd != nullptr) InvalidateRect(swatch.hwnd, nullptr, FALSE);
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
  const std::wstring displayName = toWide(user.displayName);
  const std::wstring handle = L"@" + toWide(user.username);
  setText(IDC_DASH_WELCOME, L"Welcome back, " + displayName);
  setText(IDC_DASH_SIDEBAR_NAME, displayName);
  setText(IDC_DASH_SIDEBAR_USER, handle);
  setText(IDC_PROFILE_NAME, displayName);
  setText(IDC_PROFILE_BIO, toWide(user.bio));
  selectedColor_ = upperWide(toWide(user.avatarColor));
  setText(IDC_PROFILE_COLOR, selectedColor_);
  refreshSwatches();
  updateAvatarPreview();

  std::wstring facts;
  facts += L"Username: " + handle + L"   \u00B7   Role: " + toWide(user.role) + L"\r\n";
  facts += L"Member since: " + formatUtc(user.createdAt) + L"   \u00B7   Session expires: " +
           formatUtc(session_.expiresAt);
  setText(IDC_DASH_ACCOUNT, facts);
  setMessage(MessageKind::None, L"");
  showScreen(ScreenDashboard);
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void App::setBusy(int buttonId, bool busy, const wchar_t* busyLabel, const wchar_t* normalLabel) {
  HWND button = GetDlgItem(hwnd_, buttonId);
  if (button != nullptr) {
    EnableWindow(button, busy ? FALSE : TRUE);
    SetWindowTextW(button, busy ? busyLabel : normalLabel);
    InvalidateRect(button, nullptr, FALSE);
    UpdateWindow(button);
  }
  SetCursor(LoadCursorW(nullptr, busy ? IDC_WAIT : IDC_ARROW));
}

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
  bool signedIn = false;
  setBusy(IDC_BTN_LOGIN, true, L"Signing in...", L"Sign in");
  try {
    session_ = api_.login(login, password);
    signedIn = true;
  } catch (const ApiClient::Error& error) {
    setText(IDC_LOGIN_ERROR, describeError(error));
  } catch (const std::exception& error) {
    setText(IDC_LOGIN_ERROR, L"Unexpected error: " + toWide(error.what()));
  }
  setBusy(IDC_BTN_LOGIN, false, L"", L"Sign in");
  if (signedIn) populateDashboard();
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
  bool created = false;
  setBusy(IDC_BTN_REGISTER, true, L"Creating account...", L"Create account");
  try {
    session_ = api_.registerAccount(username, email, password, displayName);
    created = true;
  } catch (const ApiClient::Error& error) {
    setText(IDC_REG_ERROR, describeError(error));
  } catch (const std::exception& error) {
    setText(IDC_REG_ERROR, L"Unexpected error: " + toWide(error.what()));
  }
  setBusy(IDC_BTN_REGISTER, false, L"", L"Create account");
  if (created) {
    setText(IDC_REG_PASS, L"");
    populateDashboard();
  }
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
  bool saved = false;
  bool expired = false;
  setBusy(IDC_BTN_SAVE, true, L"Saving...", L"Save profile");
  try {
    const User updated = api_.updateProfile(toUtf8(displayName), bio, toUtf8(colorHex));
    session_.user = updated;
    saved = true;
  } catch (const ApiClient::Error& error) {
    if (error.status() == 401) {
      expired = true;
    } else {
      setMessage(MessageKind::Error, describeError(error));
    }
  } catch (const std::exception& error) {
    setMessage(MessageKind::Error, L"Unexpected error: " + toWide(error.what()));
  }
  setBusy(IDC_BTN_SAVE, false, L"", L"Save profile");
  if (expired) {
    api_.clearSession();
    session_ = Session{};
    setText(IDC_LOGIN_ERROR, L"Your session expired. Sign in again.");
    showScreen(ScreenLogin);
    return;
  }
  if (saved) {
    const User& user = session_.user;
    const std::wstring name = toWide(user.displayName);
    setText(IDC_DASH_WELCOME, L"Welcome back, " + name);
    setText(IDC_DASH_SIDEBAR_NAME, name);
    selectedColor_ = colorHex;
    setText(IDC_PROFILE_COLOR, selectedColor_);
    refreshSwatches();
    updateAvatarPreview();
    setMessage(MessageKind::Success, L"Profile saved.");
  }
}

void App::onLogout() {
  setBusy(IDC_BTN_LOGOUT, true, L"Signing out...", L"Sign out");
  api_.logout();
  setBusy(IDC_BTN_LOGOUT, false, L"", L"Sign out");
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

void App::onEscapePressed() {
  if (current_ == ScreenRegister) goToScreen(ScreenLogin);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
  App app(instance);
  return app.run(showCommand);
}
