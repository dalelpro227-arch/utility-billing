#include "billing.hpp"

namespace utilities {
namespace {

constexpr ScaledNumber meterScale = 1'000;
constexpr ScaledNumber moneyScale = 100;

bool isDigit(wchar_t symbol) {
    return symbol >= L'0' && symbol <= L'9';
}

ScaledNumber parseDecimal(std::wstring_view input, unsigned precision, ScaledNumber limit) {
    constexpr std::wstring_view whitespace = L" \t\r\n";
    const auto first = input.find_first_not_of(whitespace);
    if (first == std::wstring_view::npos || !isDigit(input[first])) {
        throw BillingError(ErrorCode::invalidNumber);
    }
    input = input.substr(first, input.find_last_not_of(whitespace) - first + 1);

    ScaledNumber value = 0;
    unsigned fractionDigits = 0;
    bool fractionStarted = false;

    for (const wchar_t symbol : input) {
        if (isDigit(symbol)) {
            if (fractionStarted && ++fractionDigits > precision) {
                throw BillingError(ErrorCode::tooManyFractionDigits);
            }
            const auto digit = static_cast<ScaledNumber>(symbol - L'0');
            if (value > (limit - digit) / 10) {
                throw BillingError(ErrorCode::exceedsLimit);
            }
            value = value * 10 + digit;
        } else if ((symbol == L'.' || symbol == L',') && !fractionStarted) {
            fractionStarted = true;
        } else {
            throw BillingError(ErrorCode::invalidNumber);
        }
    }

    if (fractionStarted && fractionDigits == 0) {
        throw BillingError(ErrorCode::invalidNumber);
    }
    for (; fractionDigits < precision; ++fractionDigits) {
        if (value > limit / 10) {
            throw BillingError(ErrorCode::exceedsLimit);
        }
        value *= 10;
    }
    return value;
}

std::wstring formatDecimal(ScaledNumber value, ScaledNumber scale, std::size_t precision) {
    const auto whole = std::to_wstring(value / scale);
    const auto fraction = std::to_wstring(value % scale);
    return whole + L"." + std::wstring(precision - fraction.size(), L'0') + fraction;
}

}  // namespace

BillingError::BillingError(ErrorCode code) : std::invalid_argument("Invalid billing input"), code_(code) {}

ErrorCode BillingError::code() const noexcept {
    return code_;
}

MeterReading::MeterReading(ScaledNumber milliunits) : milliunits_(milliunits) {
    if (milliunits > maxReading) {
        throw BillingError(ErrorCode::exceedsLimit);
    }
}

MeterReading MeterReading::parse(std::wstring_view input) {
    return MeterReading(parseDecimal(input, 3, maxReading));
}

ScaledNumber MeterReading::milliunits() const noexcept {
    return milliunits_;
}

ServiceCharge::ServiceCharge(MeterReading previous, MeterReading current, ScaledNumber tariff) {
    if (tariff > maxTariff) {
        throw BillingError(ErrorCode::exceedsLimit);
    }
    if (current.milliunits() < previous.milliunits()) {
        throw BillingError(ErrorCode::meterDecreased);
    }
    usage_ = current.milliunits() - previous.milliunits();
    // The product fits within uint64_t under the reading and tariff limits.
    // The half-unit adjustment rounds a nonnegative amount to the nearest tiyn.
    amount_ = (usage_ * tariff + meterScale / 2) / meterScale;
}

ScaledNumber ServiceCharge::parseTariff(std::wstring_view input) {
    return parseDecimal(input, 2, maxTariff);
}

ScaledNumber ServiceCharge::usage() const noexcept {
    return usage_;
}

ScaledNumber ServiceCharge::amount() const noexcept {
    return amount_;
}

Bill::Bill(Charges charges) : charges_(charges) {}

const Bill::Charges& Bill::charges() const noexcept {
    return charges_;
}

ScaledNumber Bill::total() const noexcept {
    ScaledNumber result = 0;
    for (const auto& charge : charges_) {
        result += charge.amount();
    }
    return result;
}

std::wstring formatUsage(ScaledNumber milliunits) {
    return formatDecimal(milliunits, meterScale, 3);
}

std::wstring formatMoney(ScaledNumber tiyn) {
    return formatDecimal(tiyn, moneyScale, 2);
}

}  // namespace utilities
