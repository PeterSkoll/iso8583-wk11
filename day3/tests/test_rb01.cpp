#include "rb01.hpp"
#include <iostream>

using namespace payment_gateway;

int main() {
    int total = 0;
    int failed = 0;
    auto check = [&](const char* name, const char* mti, const char* de3,
                     const char* de13, const char* de14, int year,
                     const char* expected) {
        ParsedMessage request{};
        request.mti = mti;
        request.present[2] = true;
        request.fields[2] = "4111111111111111";
        request.present[4] = true;
        request.fields[4] = "000000001000";
        request.present[11] = true;
        request.fields[11] = "100001";
        request.present[37] = true;
        request.fields[37] = "123456789012";
        request.present[42] = true;
        request.fields[42] = "DEMO MERCHANT 1";
        request.present[3] = true;
        request.fields[3] = de3;
        if (de13) {
            request.present[13] = true;
            request.fields[13] = de13;
        }
        if (de14) {
            request.present[14] = true;
            request.fields[14] = de14;
        }
        ++total;
        std::string result = expiration_decision(request, year);
        if (result != expected) {
            ++failed;
            std::cerr << name << ": expected '" << expected
                      << "', got '" << result << "'\n";
        }
    };
    // Empty expected result means RB-01 makes no local rejection.
    check("valid card", "0100", "000000", "0315", "2704", 2027, "");
    check("expired card", "0100", "000000", "0401", "2703", 2027, "54");
    check("last day of expiration", "0200", "000000", "0331", "2703", 2027, "");
    check("first day after expiration", "0200", "000000", "0401", "2703", 2027, "54");
    check("December to January", "0200", "000000", "0101", "2612", 2027, "54");
    check("future year", "0200", "000000", "1231", "2801", 2027, "");
    check("invalid month", "0200", "000000", "1301", "2712", 2027, "30");
    check("invalid day", "0200", "000000", "0132", "2712", 2027, "30");
    check("April 31", "0200", "000000", "0431", "2712", 2027, "30");
    check("leap year", "0200", "000000", "0229", "2802", 2028, "");
    check("non-leap year", "0200", "000000", "0229", "2702", 2027, "30");
    check("missing DE13", "0200", "000000", nullptr, "2712", 2027, "30");
    check("missing DE14", "0200", "000000", nullptr, nullptr, 2027, "");
    check("bad DE13 digits", "0200", "000000", "0A01", "2712", 2027, "30");
    check("bad DE14 digits", "0200", "000000", "0101", "27AB", 2027, "30");
    check("bad DE14 month", "0200", "000000", "0101", "2713", 2027, "30");
    check("zero DE14 month", "0200", "000000", "0101", "2700", 2027, "30");
    check("other processing code", "0200", "200000", "0401", "2703", 2027, "54");
    check("other request MTI", "0300", "000000", "0401", "2703", 2027, "54");
    check("reversal request", "0400", "000000", "0401", "2703", 2027, "");
    check("reversal advice", "0420", "000000", "0401", "2703", 2027, "");
    check("financial advice", "0220", "000000", nullptr, "2700", 2027, "");
    check("authorization advice", "0120", "000000", "0401", "2703", 2027, "");
    check("response", "0210", "000000", nullptr, "2700", 2027, "");
    std::cout << total - failed << "/" << total << " RB-01 cases passed\n";
    return failed == 0 ? 0 : 1;
}
