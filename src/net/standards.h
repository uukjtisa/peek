// How a speed test compares with other home connections, in one country and worldwide. The numbers are in res/data/speeds.json.
#pragma once
#include <string>

enum class Measure { Down, Up, Ping };
struct Standing { bool known = false, checked = false; double percent = 0, middle = 0; std::wstring word; };   // percent: how many connections this one beats. checked: the country's middle value is a published one
struct Standards;
Standing standing(const std::string& data, const std::wstring& country, Measure m, double value);   // country: two letters, or empty for the world
std::wstring speedWord(double percent);                                       // Very slow, Slow, Average, Fast, Very fast
std::wstring standingsJson(const std::string& data, const std::wstring& country, double down, double up, double ping);
