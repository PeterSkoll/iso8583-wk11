#include "rb01.hpp"

namespace payment_gateway {
namespace {
bool four_digits(const std::string& value) {
    return value.size() == 4 &&
           value.find_first_not_of("0123456789") == std::string::npos;
}

bool valid_date(int year, int month, int day) {
    if (month < 1 || month > 12 || day < 1) return false;
    int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    if (leap) days[1] = 29;
    return day <= days[month - 1];
}
}

std::string expiration_decision(const ParsedMessage& request, int receipt_year) {
    // Only requests with DE14; reversal class and advice/response functions are exempt.
    if (request.mti.size() != 4 || request.mti[1] == '4' ||
        request.mti[2] != '0' || !request.present[14]) return "";

    if (!request.present[13] || !four_digits(request.fields[13]) ||
        !four_digits(request.fields[14])) return "30";

    int month = std::stoi(request.fields[13].substr(0, 2));
    int day = std::stoi(request.fields[13].substr(2, 2));
    int expiration_year = 2000 + std::stoi(request.fields[14].substr(0, 2));
    int expiration_month = std::stoi(request.fields[14].substr(2, 2));
    if (!valid_date(receipt_year, month, day) ||
        expiration_month < 1 || expiration_month > 12) return "30";

    // A card is valid until the end of its expiration month.
    if (receipt_year > expiration_year ||
        (receipt_year == expiration_year && month > expiration_month)) return "54";
    return "";
}
}
