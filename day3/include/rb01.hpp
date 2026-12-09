#pragma once
#include "iso8583_parser.hpp"
#include <string>

namespace payment_gateway {
// Empty means continue with the existing gateway rules.
std::string expiration_decision(const ParsedMessage& request, int receipt_year);
}
