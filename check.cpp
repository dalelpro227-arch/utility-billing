#include "billing.hpp"

#include <exception>
#include <iostream>
#include <string>
#include <string_view>

namespace {
using namespace utilities;

ServiceCharge makeCharge(const FormRow& row) {
    return ServiceCharge(MeterReading::parse(row.previous), MeterReading::parse(row.current),
                         ServiceCharge::parseTariff(row.tariff));
}

Bill demoBill() {
    return Bill({makeCharge(demoInput[0]), makeCharge(demoInput[1]), makeCharge(demoInput[2])});
}

std::string asciiNumber(const std::wstring& text) {
    return {text.begin(), text.end()};
}

void showDemo() {
    const auto bill = demoBill();
    std::cout << "service,previous,current,tariff_KZT,usage,charge_KZT\n";
    for (std::size_t index = 0; index < services.size(); ++index) {
        const auto& input = demoInput[index];
        const auto& charge = bill.charges()[index];
        std::cout << services[index].identifier << ','
                  << asciiNumber(std::wstring(input.previous)) << ','
                  << asciiNumber(std::wstring(input.current)) << ','
                  << asciiNumber(std::wstring(input.tariff)) << ','
                  << asciiNumber(formatUsage(charge.usage())) << ','
                  << asciiNumber(formatMoney(charge.amount())) << '\n';
    }
    std::cout << "TOTAL_KZT=" << asciiNumber(formatMoney(bill.total())) << '\n';
}

template <typename Function>
bool rejects(ErrorCode expected, Function operation) {
    try {
        operation();
    } catch (const BillingError& error) {
        return error.code() == expected;
    }
    return false;
}

int runTests() {
    int count = 0;
    int failures = 0;
    auto check = [&](std::string_view name, bool passed) {
        ++count;
        if (!passed) ++failures;
        std::cout << (passed ? "PASS " : "FAIL ") << name << '\n';
    };

    const auto demo = demoBill();
    check("demo line values and total", demo.charges()[0].amount() == 313750 &&
          demo.charges()[1].amount() == 55800 && demo.charges()[2].amount() == 105000 &&
          demo.total() == 474550);
    check("comma and outer spaces", MeterReading::parse(L" 12,037\t").milliunits() == 12037);
    check("decimal point and unit scaling", MeterReading::parse(L"1.2").milliunits() == 1200 &&
          ServiceCharge::parseTariff(L"25.5") == 2550);
    check("zero use, zero tariff", makeCharge({L"12", L"12", L"50"}).amount() == 0 &&
          makeCharge({L"12", L"13", L"0"}).amount() == 0);
    const auto half = makeCharge({L"0", L"0.500", L"0.01"});
    check("half tiyn rounds up", half.amount() == 1);
    check("below half tiyn rounds down", makeCharge({L"0", L"0.499", L"0.01"}).amount() == 0);
    check("total adds rounded line values", Bill({half, half, half}).total() == 3);
    check("descending meter rejected", rejects(ErrorCode::meterDecreased, [] {
        makeCharge({L"15", L"14", L"10"});
    }));
    check("empty, negative and malformed input rejected",
          rejects(ErrorCode::invalidNumber, [] { MeterReading::parse(L" "); }) &&
          rejects(ErrorCode::invalidNumber, [] { MeterReading::parse(L"-1"); }) &&
          rejects(ErrorCode::invalidNumber, [] { ServiceCharge::parseTariff(L"1,,2"); }) &&
          rejects(ErrorCode::invalidNumber, [] { ServiceCharge::parseTariff(L"21."); }));
    check("excess decimal digits rejected",
          rejects(ErrorCode::tooManyFractionDigits, [] { MeterReading::parse(L"1,0001"); }) &&
          rejects(ErrorCode::tooManyFractionDigits, [] { ServiceCharge::parseTariff(L"1.005"); }));
    check("values above the limit rejected",
          rejects(ErrorCode::exceedsLimit, [] { MeterReading::parse(L"1000000"); }) &&
          rejects(ErrorCode::exceedsLimit, [] { ServiceCharge::parseTariff(L"1000000"); }));
    check("maximum valid values stay in range",
          makeCharge({L"0", L"999999.999", L"999999.99"}).amount() == 99'999'998'900'000);

    std::cout << count - failures << '/' << count << " tests passed\n";
    return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const std::string_view command = argc == 2 ? argv[1] : "";
        if (command == "--demo") {
            showDemo();
            return 0;
        }
        if (command == "--self-test") return runTests();
        std::cout << "Usage: utility-billing-check --demo | --self-test\n";
        return argc == 1 ? 0 : 2;
    } catch (const std::exception& error) {
        std::cerr << "ERROR " << error.what() << '\n';
        return 2;
    }
}
