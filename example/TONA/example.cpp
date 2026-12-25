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

#include <parsers.h>

#include <fixings.h>

#include <fin_calendar/static_data.h>

#include <chrono>
#include <iostream>
#include <iomanip>
#include <ios>
#include <cassert>
#include <optional>

using namespace std;
using namespace std::chrono;

using namespace reset;



static auto parse_csv_fixings_TONA() -> RateFixings
{
	// from https://www.stat-search.boj.or.jp/index_en.html (series FM01'STRDCLUCON, the uncollateralized overnight call rate, average)
	constexpr auto d = parser_detail{
		.header_lines = 3u,
		.from = 2011y / January / 1d, // FM01.csv goes back to 5 January 1998, but Asia/Tokyo (so JPTO) starts in 2011 for now
		.until = 2026y / May / 18d,
		.date_format = "%Y/%m/%d",
		.separator = ',',
		.padder = nullopt,
		.not_available = "NA",
		.skip_columns = 0u
	};

	// TONA is published on the Bank of Japan's business days (JPTO), so parsing checks the calendar
	return parse_csv_fixings<RateFixings>(
		"FM01.csv",
		d,
		fin_calendar::static_data::locate_calendar("JPTO", d.until),
		3u
	);
}



int main()
{
	const auto TONA = parse_csv_fixings_TONA();

	// according to BoJ they do not provide compounded index or compounded averages, so only show a fixing
	const auto& TONA_latest = TONA[TONA.get_time_series().get_period().get_until()];
	assert(TONA_latest);

	cout
		<< fixed
		<< setprecision(TONA.get_decimal_places())
		<< "For "
		<< TONA.get_time_series().get_period().get_until()
		<< " TONA is "
		<< TONA_latest->get_value()
		<< endl;

	return 0;
}
