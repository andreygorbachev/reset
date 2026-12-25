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

using namespace std;
using namespace std::chrono;

using namespace boost::decimal;
using namespace boost::decimal::literals;

using namespace fin_calendar;

using namespace reset;



// CORRA (Canadian Overnight Repo Rate Average) is administered by the Bank of Canada - from
// https://www.bankofcanada.ca/rates/interest-rates/corra/corra-methodology/ ("Methodology for calculating CORRA", publication schedule):
// "CORRA is published each day that Schedule I banks under the Bank Act (Canada) are open for business in Toronto, Ontario, Canada"
// (CORRA follows the banks and does not set its own days, as SOFR does: these are the days of CATO, the recommended closings
// of the domestic bond and money markets, which the Bank of Canada holiday schedule follows as well;
// the weekdays without CORRA since June 12, 2020 are exactly the CATO holidays)
// the Bank of Canada took over the calculation and publication of CORRA from Refinitiv on June 15, 2020 (the first rate it published was for June 12, 2020,
// also the base date of the CORRA Compounded Index); CORRA published by Refinitiv (and earlier Thomson Reuters) from 1997 used a different methodology
// and is ignored here, so this example starts on June 12, 2020

// from https://www.bankofcanada.ca/valet/observations/AVG.INTWO/csv (retrieved on December 20, 2026)
// (CORRA is dated by the day it applies to, and published at 11:00 ET on the following business day)
static auto parse_csv_fixings_CORRA() -> RateFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 9u,
		.from = 2020y / June / 12d,
		.until = 2026y / December / 17d,
		.date_format = "\"%Y-%m-%d\"",
		.separator = ',',
		.padder = '"',
		.not_available = nullopt,
		.skip_columns = 0u
	};

	// the file has 4 decimal places, but from June 12, 2020 all values have only 2 (as published by the Bank of Canada)
	return parse_csv_fixings<RateFixings>(
		"CORRA.csv",
		d,
		fin_calendar::static_data::locate_calendar("CATO", d.until),
		4u
	);
}

// from https://www.bankofcanada.ca/valet/observations/CORRA.COMPOUNDED.INDEX/csv (retrieved on December 20, 2026):
// "A measure of the cumulative impact of CORRA compounding over time, starting from a base value of 100 on June 12, 2020."
// the CORRA Compounded Index "is published on business days using the same holiday convention as CORRA" (the methodology above)
static auto parse_csv_fixings_CORRA_compounded_index() -> IndexFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 9u,
		.from = 2020y / June / 12d,
		.until = 2026y / December / 18d,
		.date_format = "\"%Y-%m-%d\"",
		.separator = ',',
		.padder = '"',
		.not_available = nullopt,
		.skip_columns = 0u
	};

	return parse_csv_fixings<IndexFixings>(
		"CORRA_Compounded_Index.csv",
		d,
		fin_calendar::static_data::locate_calendar("CATO", d.until),
		8u
	);
}



int main()
{
	const auto CORRA = parse_csv_fixings_CORRA();

	// from "Overview of methodology for CORRA compounded-in-arrears" (November 2021,
	// https://www.bankofcanada.ca/wp-content/uploads/2021/12/CORRA-in-arrears-methodology.pdf):
	// "Interest only compounds on business days (that is days when Schedule I banks under the Bank Act (Canada) are open for business in Toronto
	// (i.e. days when CORRA was published)), on an actual/365 (fixed) basis."
	// "The CORRA value published on the following business day will apply to weekends and holidays."
	constexpr auto rfd = rate_fixings_detail{
		.day_count = actual_365_fixed<decimal128_t>{}
	};

	const auto CORRA_compounded_index = parse_csv_fixings_CORRA_compounded_index();

	// the methodology does not say how the index is rounded:
	// it is computed from the start (June 12, 2020 = 100) without rounding between the steps, and the published value is rounded to 8 decimal places
	// (this reproduces every published value, while rounding each step to 8 decimal places does not)
	constexpr auto id = index_detail{
		.initial_value = 100_dl,
		.initial_date = 2020y / June / 12d,
		.final_round = 8u
	};

	const auto date = 2026y / December / 18d;

	const auto& indx = CORRA_compounded_index[date];
	assert(indx);

	// check the latest data available in this example
	cout
		<< fixed
		<< setprecision(CORRA_compounded_index.get_decimal_places())
		<< "For "
		<< date
		<< " CORRA Compounded Index is "
		<< indx->get_value()
		<< " and the same computed value is "
		<< index(CORRA, rfd, date, id).get_value()
		<< endl;

	// look for inconsistencies in the index data
	auto CORRA_compounded_index_task = make_compounded_index_from_start_check_task(
		CORRA,
		rfd,
		CORRA_compounded_index,
		id,
		"CORRA Compounded Index"
	);
	CORRA_compounded_index_task.get();

	return 0;
}
