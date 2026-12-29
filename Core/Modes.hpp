#pragma once
#include <ctime>
#include <string>
#include <vector>

namespace pya {
// Candidates that are worked out rather than looked up.
// The date for rq, the time for sj and the weekday for xq, or nothing.
std::vector<std::string> moment(const std::string& key,const std::tm& now);
// What follows v: a number, a date or a sum, or nothing if it is none.
std::vector<std::string> figure(const std::string& typed);
// v2 or v0.3.0, which is more likely a version than a number.
bool version(const std::string& raw);
}
