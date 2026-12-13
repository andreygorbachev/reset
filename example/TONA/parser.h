// The MIT License (MIT)
//
// Copyright (c) 2023 Andrey Gorbachev
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#pragma once

#include <fixings.h>

#include <calendar.h>
#include <schedule.h>
#include <period.h>
#include <weekend.h>

#include <string>
#include <chrono>
#include <istream>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <optional>
#include <cassert>
#include <vector>


inline auto _parse_date(std::istream& fs)
{
	auto ymd = std::chrono::year_month_day{};

// std::chrono::from_stream is in MSVC STL and libstdc++ (GCC 14), but not yet in libc++ (Apple clang on macOS),
// so we test the feature itself (MSVC STL and libstdc++ define __cpp_lib_chrono as 201907L from C++20,
// libc++ does not while its parsing is not implemented)
#if defined(__cpp_lib_chrono) && __cpp_lib_chrono >= 201907L
	std::chrono::from_stream(fs, "%Y/%m/%d", ymd);
#else
	throw std::domain_error{ "Not implemented" };
#endif

	return ymd;
}

template<typename Fixings>
auto _parse_observation(std::istream& fs) -> std::optional<typename Fixings::observation>
{
	auto o = std::string{};
	std::getline(fs, o, ',');

	if (o == "NA")
		return std::nullopt;
	else
		return typename Fixings::observation{ o };
}


template<typename Fixings>
auto _parse_csv_fixings_storage(
	std::istream& fs,
	const std::chrono::year_month_day& from, // these could also be read from the file
	const std::chrono::year_month_day& until
)
{
	auto result = typename Fixings::storage{ gregorian::util::days_period{ from, until } };

	while (!fs.eof())
	{
		const auto ymd = _parse_date(fs);

		auto s = std::string{};
		std::getline(fs, s, ','); // skip ","

		result[ymd] = _parse_observation<Fixings>(fs);

		std::getline(fs, s); // skip the rest
	}

	return result;
}


template<typename Fixings>
auto _make_calendar(const typename Fixings::storage& ts)
{
	const auto& fu = ts.get_period();

	auto hols = gregorian::schedule::dates{};
	for (
		auto d = fu.get_from();
		d <= fu.get_until();
		d = std::chrono::sys_days{ d } + std::chrono::days{ 1 }
	)
		if (ts[d] == std::nullopt)
			hols.insert(d);

	return gregorian::calendar{
		gregorian::NoWeekend,
		gregorian::schedule{ fu, hols }
	};
}


template<typename Fixings>
auto parse_csv_fixings(
	const std::string& fileName,
	const std::chrono::year_month_day& from, // these could also be read from the file
	const std::chrono::year_month_day& until,
	const unsigned int dp
) -> Fixings
{
	/*const*/ auto fs = std::ifstream{ fileName }; // should we handle a default .csv file extension?
	assert(fs);

	// skip the first 3 lines (header)
	auto s = std::string{};
	std::getline(fs, s);
	std::getline(fs, s);
	std::getline(fs, s);

	auto ts = _parse_csv_fixings_storage<Fixings>(fs, from, until);
	// we can check the fixings vs decimal places

	auto c = _make_calendar<Fixings>(ts);

	return Fixings{ std::move(ts), std::move(c), dp };
}
