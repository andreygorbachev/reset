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

#include <scaled_value.h>

#include <fin_calendar/static_data.h>

#include <period.h>

#include <string>
#include <chrono>
#include <istream>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <algorithm>
#include <cassert>


inline auto _parse_date(std::istream& fs)
{
	auto ymd = std::chrono::year_month_day{};

// std::chrono::from_stream is in MSVC STL and libstdc++ (GCC 14), but not yet in libc++ (Apple clang on macOS),
// so we test the feature itself (MSVC STL and libstdc++ define __cpp_lib_chrono as 201907L from C++20,
// libc++ does not while its parsing is not implemented)
#if defined(__cpp_lib_chrono) && __cpp_lib_chrono >= 201907L
	std::chrono::from_stream(fs, "\"%Y-%m-%d\"", ymd);
#else
	throw std::domain_error{ "Not implemented" };
#endif

	return ymd;
}

template<typename Fixings>
auto _parse_observation(std::istream& fs)
{
	auto o = std::string{};
	std::getline(fs, o);

	const auto comma_pos = o.find(',');
	if (comma_pos != std::string::npos)
		// not the last column
		return typename Fixings::observation{
			o.substr(1uz, comma_pos - 2uz)
		}; // we ignore the first and last characters (quotes)
	else
		// the last column
		return typename Fixings::observation{
			o.substr(1uz, o.length() - 2uz)
		}; // we ignore the first and last characters (quotes)
}


template<typename Fixings>
auto _parse_csv_fixings_storage(
	std::istream& fs,
	const unsigned int skip, // how many columns to skip after date before observation
	const std::chrono::year_month_day& from, // these could also be read from the file
	const std::chrono::year_month_day& until
)
{
	auto result = typename Fixings::storage{ gregorian::util::days_period{ from, until } };

	while (!fs.eof())
	{
		const auto ymd = _parse_date(fs);

		if (ymd >= from && ymd <= until) // or should we have a period and check if ymd is in the period?
		{
			auto s = std::string{};
			std::getline(fs, s, ','); // skip ","
			for (auto i = 0u; i < skip; ++i)
				std::getline(fs, s, ','); // skip "xyz,"

			result[ymd] = _parse_observation<Fixings>(fs);
		}
		else
		{
			auto s = std::string{};
			std::getline(fs, s); // skip
		}
	}

	return result;
}


template<typename Fixings>
auto parse_csv_fixings(
	const std::string& fileName,
	const unsigned int skip, // how many columns to skip after date before observation
	const std::chrono::year_month_day& from, // these could also be read from the file
	const std::chrono::year_month_day& until,
	const unsigned int dp
) -> Fixings
{
	/*const*/ auto fs = std::ifstream{ fileName }; // should we handle a default .csv file extension?
	assert(fs);

	// skip the first line (header)
	auto t = std::string{};
	std::getline(fs, t);

	auto ts = _parse_csv_fixings_storage<Fixings>(fs, skip, from, until);
	// we can check the fixings vs decimal places

	return Fixings{
		std::move(ts),
		fin_calendar::static_data::locate_calendar(
			"EUTA",
			std::chrono::year{ 2026 } / std::chrono::April / std::chrono::day{ 26u }
		),
		dp
	};
}
