#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>

#include "billing.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace {
using namespace utilities;

constexpr int clientWidth = 900;
constexpr int clientHeight = 360;
constexpr int fieldId = 100;
constexpr int calculateId = 400;
constexpr int exampleId = 401;
constexpr int clearId = 402;
constexpr wchar_t title[] = L"Расчёт стоимости коммунальных услуг";

std::wstring formText(HWND control) {
    const int length = GetWindowTextLengthW(control);
    std::wstring result(static_cast<std::size_t>(length) + 1, L'\0');
    const int received = GetWindowTextW(control, result.data(), length + 1);
    result.resize(static_cast<std::size_t>(received));
    return result;
}

std::wstring displayDecimal(std::wstring text) {
    std::replace(text.begin(), text.end(), L'.', L',');
    return text;
}

const wchar_t* errorText(ErrorCode code, bool tariff) {
    switch (code) {
        case ErrorCode::invalidNumber:
            return L"введите неотрицательное число, например 12,50.";
        case ErrorCode::tooManyFractionDigits:
            return tariff ? L"у тарифа не более двух знаков после запятой."
                          : L"у показания не более трёх знаков после запятой.";
        case ErrorCode::exceedsLimit:
            return tariff ? L"максимальный тариф — 999999,99 тг."
                          : L"максимальное показание — 999999,999.";
        case ErrorCode::meterDecreased:
            return L"текущее показание меньше предыдущего.";
    }
    return L"проверьте значение.";
}

class BillingWindow {
public:
    explicit BillingWindow(HINSTANCE instance) : instance_(instance) {
        HDC desktop = GetDC(nullptr);
        if (desktop != nullptr) {
            dpi_ = GetDeviceCaps(desktop, LOGPIXELSX);
            ReleaseDC(nullptr, desktop);
        }
    }

    ~BillingWindow() {
        if (normalFont_) DeleteObject(normalFont_);
        if (headingFont_) DeleteObject(headingFont_);
    }

    HWND create() {
        WNDCLASSW cls{};
        cls.lpfnWndProc = windowProcedure;
        cls.hInstance = instance_;
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        cls.lpszClassName = L"UtilityBillingWindow";
        if (!RegisterClassW(&cls)) return nullptr;

        constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT size{0, 0, scale(clientWidth), scale(clientHeight)};
        AdjustWindowRectEx(&size, style, FALSE, WS_EX_CONTROLPARENT);
        return CreateWindowExW(
            WS_EX_CONTROLPARENT, cls.lpszClassName, title, style,
            CW_USEDEFAULT, CW_USEDEFAULT, size.right - size.left, size.bottom - size.top,
            nullptr, nullptr, instance_, this);
    }

    // A hidden Windows message test checks the same actions used by visible controls.
    bool smokeTest() {
        SendMessageW(window_, WM_COMMAND, MAKEWPARAM(exampleId, BN_CLICKED), 0);
        if (formText(total_) != L"Итого: 4745,50 тг" ||
            formText(rows_[0].amount) != L"3137,50" ||
            formText(rows_[1].amount) != L"558,00" ||
            formText(rows_[2].amount) != L"1050,00") {
            return false;
        }
        SetWindowTextW(rows_[0].current, L"999");
        SendMessageW(window_, WM_COMMAND, MAKEWPARAM(calculateId, BN_CLICKED), 0);
        if (formText(total_) != L"Итого: —" ||
            formText(status_).find(L"текущее показание меньше предыдущего") == std::wstring::npos) {
            return false;
        }
        SendMessageW(window_, WM_COMMAND, MAKEWPARAM(clearId, BN_CLICKED), 0);
        return formText(rows_[0].previous).empty() && formText(rows_[2].tariff).empty();
    }

private:
    struct Row {
        HWND previous{};
        HWND current{};
        HWND tariff{};
        HWND usage{};
        HWND amount{};
    };

    HINSTANCE instance_;
    HWND window_{};
    std::array<Row, services.size()> rows_{};
    HWND total_{};
    HWND status_{};
    HFONT normalFont_{};
    HFONT headingFont_{};
    int dpi_ = 96;
    bool updating_ = false;

    int scale(int value) const { return MulDiv(value, dpi_, 96); }

    HWND control(
        const wchar_t* className, const wchar_t* text, DWORD type, int x, int y,
        int width, int height, int id = 0, bool heading = false, DWORD extended = 0) {
        auto child = CreateWindowExW(
            extended, className, text, WS_CHILD | WS_VISIBLE | type,
            scale(x), scale(y), scale(width), scale(height), window_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
        if (!child) throw std::runtime_error("Could not create a window control");
        const auto font = heading ? headingFont_ : normalFont_;
        if (font) SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        return child;
    }

    HWND edit(int x, int y, int id) {
        auto child = control(
            L"EDIT", L"", ES_AUTOHSCROLL | ES_RIGHT | WS_TABSTOP,
            x, y, 116, 28, id, false, WS_EX_CLIENTEDGE);
        SendMessageW(child, EM_SETLIMITTEXT, 32, 0);
        return child;
    }

    void createControls() {
        normalFont_ = CreateFontW(
            -scale(16), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        headingFont_ = CreateFontW(
            -scale(19), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

        control(L"STATIC", L"Показания счётчиков и тарифы", SS_LEFT, 24, 17, 800, 28, 0, true);
        control(L"STATIC", L"Введите числа с точкой или запятой. В примере используются учебные тарифы.",
                SS_LEFT, 24, 49, 850, 22);

        control(L"STATIC", L"Услуга", SS_LEFT, 24, 89, 190, 22);
        control(L"STATIC", L"Предыдущее", SS_RIGHT, 226, 89, 116, 22);
        control(L"STATIC", L"Текущее", SS_RIGHT, 353, 89, 116, 22);
        control(L"STATIC", L"Тариф, тг", SS_RIGHT, 480, 89, 116, 22);
        control(L"STATIC", L"Расход", SS_RIGHT, 616, 89, 108, 22);
        control(L"STATIC", L"Сумма, тг", SS_RIGHT, 745, 89, 130, 22);

        for (std::size_t index = 0; index < rows_.size(); ++index) {
            int y = 118 + static_cast<int>(index) * 40;
            int id = fieldId + static_cast<int>(index) * 3;
            const auto label = std::wstring(services[index].name) + L", " + std::wstring(services[index].unit);
            control(L"STATIC", label.c_str(), SS_LEFT, 24, y + 4, 198, 25);
            rows_[index] = {
                edit(226, y, id),
                edit(353, y, id + 1),
                edit(480, y, id + 2),
                control(L"STATIC", L"—", SS_RIGHT, 616, y + 4, 108, 25),
                control(L"STATIC", L"—", SS_RIGHT, 745, y + 4, 130, 25),
            };
        }

        control(L"BUTTON", L"Рассчитать", WS_TABSTOP | BS_DEFPUSHBUTTON,
                24, 248, 125, 32, calculateId);
        control(L"BUTTON", L"Загрузить пример", WS_TABSTOP | BS_PUSHBUTTON,
                160, 248, 164, 32, exampleId);
        control(L"BUTTON", L"Очистить", WS_TABSTOP | BS_PUSHBUTTON,
                335, 248, 112, 32, clearId);
        total_ = control(L"STATIC", L"Итого: —", SS_RIGHT, 500, 253, 375, 28, 0, true);
        status_ = control(L"STATIC", L"Заполните все поля или загрузите учебный пример.",
                          SS_LEFT, 24, 307, 851, 42);
    }

    void resetResults() {
        for (const auto& row : rows_) {
            SetWindowTextW(row.usage, L"—");
            SetWindowTextW(row.amount, L"—");
        }
        SetWindowTextW(total_, L"Итого: —");
    }

    void loadExample() {
        updating_ = true;
        for (std::size_t index = 0; index < rows_.size(); ++index) {
            const auto& entry = demoInput[index];
            const auto& row = rows_[index];
            SetWindowTextW(row.previous, entry.previous.data());
            SetWindowTextW(row.current, entry.current.data());
            SetWindowTextW(row.tariff, entry.tariff.data());
        }
        updating_ = false;
        calculate();
    }

    void clear() {
        updating_ = true;
        for (const auto& row : rows_) {
            SetWindowTextW(row.previous, L"");
            SetWindowTextW(row.current, L"");
            SetWindowTextW(row.tariff, L"");
        }
        updating_ = false;
        resetResults();
        SetWindowTextW(status_, L"Заполните все поля или загрузите учебный пример.");
        SetFocus(rows_.front().previous);
    }

    void calculate() {
        resetResults();
        const auto emptyReading = MeterReading(0);
        const auto emptyCharge = ServiceCharge(emptyReading, emptyReading, 0);
        Bill::Charges charges{emptyCharge, emptyCharge, emptyCharge};
        for (std::size_t index = 0; index < rows_.size(); ++index) {
            const auto& row = rows_[index];
            HWND field = row.previous;
            try {
                const auto previous = MeterReading::parse(formText(field));
                field = row.current;
                const auto current = MeterReading::parse(formText(field));
                field = row.tariff;
                const auto tariff = ServiceCharge::parseTariff(formText(field));
                charges[index] = ServiceCharge(previous, current, tariff);
            } catch (const BillingError& error) {
                if (error.code() == ErrorCode::meterDecreased) field = row.current;
                const auto message = std::wstring(services[index].name) + L": " +
                                     errorText(error.code(), field == row.tariff);
                SetWindowTextW(status_, message.c_str());
                SetFocus(field);
                SendMessageW(field, EM_SETSEL, 0, -1);
                return;
            }
        }

        const Bill bill(charges);
        for (std::size_t index = 0; index < rows_.size(); ++index) {
            const auto& charge = bill.charges()[index];
            const auto usage = displayDecimal(formatUsage(charge.usage()));
            const auto amount = displayDecimal(formatMoney(charge.amount()));
            SetWindowTextW(rows_[index].usage, usage.c_str());
            SetWindowTextW(rows_[index].amount, amount.c_str());
        }
        const auto totalText = L"Итого: " + displayDecimal(formatMoney(bill.total())) + L" тг";
        SetWindowTextW(total_, totalText.c_str());
        SetWindowTextW(status_, L"Готово. Суммы по услугам округлены до тиына.");
    }

    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
        switch (message) {
            case WM_CREATE:
                createControls();
                return 0;
            case WM_SETFOCUS:
                SetFocus(rows_.front().previous);
                return 0;
            case WM_COMMAND: {
                const int id = LOWORD(wParam);
                const int notification = HIWORD(wParam);
                if (notification == BN_CLICKED) {
                    if (id == calculateId || id == IDOK) calculate();
                    if (id == exampleId) loadExample();
                    if (id == clearId) clear();
                    return 0;
                }
                if (notification == EN_CHANGE && !updating_ && status_ &&
                    id >= fieldId && id < fieldId + static_cast<int>(services.size()) * 3) {
                    resetResults();
                    SetWindowTextW(status_, L"Данные изменены. Нажмите «Рассчитать».");
                    return 0;
                }
                break;
            }
            case DM_GETDEFID:
                return MAKELRESULT(calculateId, DC_HASDEFID);
            case WM_DESTROY:
                PostQuitMessage(0);
                return 0;
        }
        return DefWindowProcW(window_, message, wParam, lParam);
    }

    static LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_NCCREATE) {
            auto creation = reinterpret_cast<CREATESTRUCTW*>(lParam);
            auto* self = static_cast<BillingWindow*>(creation->lpCreateParams);
            self->window_ = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        const auto self = reinterpret_cast<BillingWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (!self) return DefWindowProcW(window, message, wParam, lParam);
        try {
            return self->handleMessage(message, wParam, lParam);
        } catch (...) {
            MessageBoxW(window, L"Не удалось обработать запрос.", title, MB_ICONERROR);
            return message == WM_CREATE ? -1 : 0;
        }
    }
};

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command, int show) {
    SetProcessDPIAware();
    BillingWindow app(instance);
    HWND window = app.create();
    if (!window) return 1;

    if (std::wstring_view(command) == L"--smoke-ui") {
        const bool passed = app.smokeTest();
        DestroyWindow(window);
        return passed ? 0 : 2;
    }

    ShowWindow(window, show);
    UpdateWindow(window);
    MSG message{};
    int result = 0;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    return result == -1 ? 1 : static_cast<int>(message.wParam);
}
