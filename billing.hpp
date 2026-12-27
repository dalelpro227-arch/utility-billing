#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace utilities {

using ScaledNumber = std::uint64_t;
inline constexpr ScaledNumber maxReading = 999'999'999;
inline constexpr ScaledNumber maxTariff = 99'999'999;

enum class ErrorCode {
    invalidNumber,
    tooManyFractionDigits,
    exceedsLimit,
    meterDecreased,
};

class BillingError : public std::invalid_argument {
public:
    explicit BillingError(ErrorCode code);
    ErrorCode code() const noexcept;

private:
    ErrorCode code_;
};

class MeterReading {
public:
    explicit MeterReading(ScaledNumber milliunits);
    static MeterReading parse(std::wstring_view input);
    ScaledNumber milliunits() const noexcept;

private:
    ScaledNumber milliunits_;
};

struct Service {
    std::wstring_view name;
    std::wstring_view unit;
    std::string_view identifier;
};

inline constexpr std::array<Service, 3> services{{
    {L"Электроэнергия", L"кВт·ч", "electricity"},
    {L"Холодная вода", L"м³", "cold_water"},
    {L"Горячая вода", L"м³", "hot_water"},
}};

class ServiceCharge {
public:
    ServiceCharge(MeterReading previous, MeterReading current, ScaledNumber tariff);
    static ScaledNumber parseTariff(std::wstring_view input);
    ScaledNumber usage() const noexcept;
    ScaledNumber amount() const noexcept;

private:
    ScaledNumber usage_;
    ScaledNumber amount_;
};

class Bill {
public:
    using Charges = std::array<ServiceCharge, services.size()>;
    explicit Bill(Charges charges);
    const Charges& charges() const noexcept;
    ScaledNumber total() const noexcept;

private:
    Charges charges_;
};

struct FormRow {
    std::wstring_view previous;
    std::wstring_view current;
    std::wstring_view tariff;
};

inline constexpr std::array<FormRow, services.size()> demoInput{{
    {L"1000", L"1125.500", L"25.00"},
    {L"50", L"56.200", L"90.00"},
    {L"70", L"73.000", L"350.00"},
}};

std::wstring formatUsage(ScaledNumber milliunits);
std::wstring formatMoney(ScaledNumber tiyn);

}  // namespace utilities
