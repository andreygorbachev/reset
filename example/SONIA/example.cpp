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
#include <checkers.h>

#include <scaled_value.h>
#include <fixings.h>
#include <index.h>

#include <actual_365_fixed.h>
#include <fin_calendar/static_data.h>

#include <boost/decimal.hpp>

#include <chrono>
#include <iostream>
#include <iomanip>
#include <ios>
#include <cassert>
#include <optional>
#include <string>

using namespace std;
using namespace std::chrono;

using namespace boost::decimal;
using namespace boost::decimal::literals;

using namespace gregorian;
using namespace gregorian::util;

using namespace fin_calendar;

using namespace reset;



static auto parse_csv_fixings_SONIA() -> RateFixings
{
	// from https://www.bankofengland.co.uk/markets/sonia-benchmark

	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 1997y / January / 1d,
		.until = 2025y / May / 12d,
		.date_format = "\"%d %b %y\"",
		.separator = ',',
		.padder = '"',
		.not_available = nullopt,
		.skip_columns = 0u
	};

	return parse_csv_fixings<RateFixings>(
		"SONIA.csv",
		d,
		fin_calendar::static_data::locate_calendar("GBLO", d.until),
		4u
	);
}

static auto parse_csv_fixings_SONIA_compounded_index() -> IndexFixings
{
	// from https://www.bankofengland.co.uk/markets/sonia-benchmark

	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2018y / April / 23d,
		.until = 2025y / May / 13d,
		.date_format = "\"%d %b %y\"",
		.separator = ',',
		.padder = '"',
		.not_available = nullopt,
		.skip_columns = 0u
	};

	return parse_csv_fixings<IndexFixings>(
		"SONIA Compounded Index.csv",
		d,
		fin_calendar::static_data::locate_calendar("GBLO", d.until),
		8u
	);
}



int main()
{
	const auto SONIA = parse_csv_fixings_SONIA();

	constexpr auto rfd = rate_fixings_detail{
		.day_count = actual_365_fixed<decimal128_t>{}
	};

	const auto SONIA_compounded_index = parse_csv_fixings_SONIA_compounded_index();
	// I think BoE website does not fully describe the compounded index
	// more clarity would be welcome there on how rounding is done daily (*)

	constexpr auto id = index_detail{
		.initial_value = 100_dl,
		.initial_date = 2018y / April / 23d,
		.step_round = 18u,
		.final_round = 8u
	};

	const auto date = 2025y / May / 13d;

	const auto& indx = SONIA_compounded_index[date];
	assert(indx);

	// check the latest data available in this example
	cout
		<< fixed
		<< setprecision(SONIA_compounded_index.get_decimal_places())
		<< "For "
		<< date
		<< " SONIA Compounded Index is "
		<< indx->get_value()
		<< " and the same computed value is "
		<< index(SONIA, rfd, date, id).get_value()
		<< endl;

	// look for inconsistencies in the index data
	const auto SONIA_compounded_index_label = "SONIA Compounded Index";
	auto SONIA_compounded_index_task = make_compounded_index_from_start_check_task(
		SONIA,
		rfd,
		SONIA_compounded_index,
		id,
		SONIA_compounded_index_label
	);
	SONIA_compounded_index_task.get();

	return 0;
}
