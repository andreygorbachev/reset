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



// from https://www.rba.gov.au/mkt-operations/resources/cash-rate-methodology/cash-rate-procedures-manual.html (last updated 21 July 2026):
// "The Cash Rate is also known by the acronym AONIA in financial markets."
// "Business Day – a day upon which the Cash Market is open; this is a weekday on which banks generally are open for business in Sydney or Melbourne
// (this aligns with the definition of Settlement Day in the RITS Regulations)."
// "No Cash Rate will be published by the Cash Rate Administrator for those days on which the Cash Market is closed."
// (so AONIA uses both Sydney and Melbourne calendars - a day is a holiday only if it is a holiday in both)
// (so the AONIA data only checks the days when both Sydney and Melbourne are closed, not the days when only one of them is)
static constexpr auto Sydney = "Australia/Sydney";
static constexpr auto Melbourne = "Australia/Melbourne";


// from https://www.rba.gov.au/statistics/tables/csv/f1-data.csv (Statistical Table F1, "Interest Rates and Yields – Money Market", published 10 December 2026)
// (F1 starts on 4 January 2011, which is also the base date of the Cash Rate Total Return Index;
// earlier Cash Rate data is in the Historical Statistical Table F1)

static constexpr auto make_parser_detail() -> parser_detail
{
	return parser_detail{
		.header_lines = 11u,
		.from = 2011y / January / 4d,
		.until = 2026y / December / 10d,
		.date_format = "%d-%b-%Y",
		.separator = ',',
		.not_available = nullopt,
		.skip_columns = 2u
	};
}

static auto parse_csv_fixings_AONIA() -> RateFixings
{
	auto d = make_parser_detail();
	// in F1 the Cash Rate is dated by the Report Date (the day it applies to), not by the Publication Date (the next Business Day):
	// the TRI is 100 on 4 January 2011 (the base period) and the TRI on 5 January 2011 is 100.013014 = 100 x (1 + 4.75 x 1 / (365 x 100)),
	// which uses the Cash Rate on 4 January 2011 row, and the TRI formula uses "the Cash Rate for the previous Business Day"
	// (so the Cash Rate for 10 December 2026 is not yet available, while the TRI for 10 December 2026 is)
	d.until = 2026y / December / 9d;

	// "The Cash Rate is rounded to two decimal places."
	return parse_csv_fixings<RateFixings>(
		"f1-data.csv",
		d,
		Sydney,
		Melbourne,
		2u
	);
}

static auto parse_csv_fixings_AONIA_total_return_index(
	const year_month_day& from,
	const year_month_day& until
) -> IndexFixings
{
	auto d = make_parser_detail();
	d.from = from;
	d.until = until;
	d.skip_columns = 7u;

	// "The TRI is published to six decimal places."
	// (unlike the Cash Rate, the TRI is for the Publication Date)
	return parse_csv_fixings<IndexFixings>(
		"f1-data.csv",
		d,
		Sydney,
		Melbourne,
		6u
	);
}



int main()
{
	const auto AONIA = parse_csv_fixings_AONIA();

	constexpr auto rfd = rate_fixings_detail{
		.day_count = actual_365_fixed<decimal128_t>{}
	};

	// "The TRI measures the performance of an investment earning the Cash Rate, where interest is reinvested"
	// "The formula indicates that interest earnings are only paid and reinvested on Business Days. On non-Business Days, interest accrues
	// at the Cash Rate of the preceding Business Day, but is not paid and reinvested until the next Business Day."
	// "TRI_t = TRI_{t-d} x (1 + Cash Rate_{t-d} x d / (365 x 100))", where "t = a Business Day (a day that the Cash Market is open)"
	// and "d = the number of days since the previous Business Day" (so actual/365 fixed, with the Cash Rate in per cent)
	// "The base period for the TRI is 4 January 2011 = 100."

	// "From 20 December 2021 the TRI for a particular Business Day will be calculated using: the value of the TRI for the previous Business Day
	// rounded to 6 decimal places; and the Cash Rate for the previous Business Day ...
	// Prior to 20 December 2021 the TRI for a particular Business Day will be calculated using: the value of the TRI for the previous Business Day
	// rounded to floating point accuracy; and the Cash Rate for the previous Business Day ..."
	// so we check the TRI in 2 different ways:
	// - before 20 December 2021 we compute the TRI from the start (4 January 2011 = 100), without rounding between the steps,
	//   as the published TRI was only the unrounded TRI rounded to 6 decimal places, and was not used for the next Business Day
	//   (e.g. from the published TRI for 5 October 2020 the next Business Day would be 124.402643, but the published TRI for 6 October 2020 is 124.402620)
	// - from 20 December 2021 we compute the TRI from the TRI published for the previous Business Day (as for SAION in the SARON example)
	const auto last_not_rounded = 2021y / December / 17d; // the Business Day before 20 December 2021

	const auto AONIA_total_return_index = parse_csv_fixings_AONIA_total_return_index(2011y / January / 4d, 2026y / December / 10d);

	const auto AONIA_total_return_index_not_rounded = parse_csv_fixings_AONIA_total_return_index(2011y / January / 4d, last_not_rounded);

	// computed from the start for each Business Day
	constexpr auto id_not_rounded = index_detail{
		.initial_value = 100_dl,
		.initial_date = 2011y / January / 4d,
		.final_round = 6u
	};

	const auto AONIA_total_return_index_rounded = parse_csv_fixings_AONIA_total_return_index(last_not_rounded, 2026y / December / 10d);
	// (starts from the previous Business Day, so that the first check is for 20 December 2021)

	// computed from the previous Business Day for each Business Day
	// (initial_value and initial_date are set for each Business Day to the previous Business Day and its published TRI,
	// by make_compounded_index_from_previous_business_day_check_task below)
	constexpr auto id_rounded = index_detail{
		.step_round = 6u,
		.final_round = 6u
	};

	const auto date = 2026y / December / 10d;
	const auto previous_date = 2026y / December / 9d; // the previous Business Day

	const auto& indx = AONIA_total_return_index[date];
	assert(indx);

	const auto& previous_indx = AONIA_total_return_index[previous_date];
	assert(previous_indx);

	// computed from the previous Business Day (as the TRI after 20 December 2021 is)
	auto id = id_rounded;
	id.initial_value = previous_indx->get_value();
	id.initial_date = previous_date;

	// check the latest data available in this example
	cout
		<< fixed
		<< setprecision(AONIA_total_return_index.get_decimal_places())
		<< "For "
		<< date
		<< " Cash Rate Total Return Index is "
		<< indx->get_value()
		<< " and the same computed value is "
		<< index(AONIA, rfd, date, id).get_value()
		<< endl;

	// look for inconsistencies in the index data
	// (5 October 2020 is reported: the published TRI is 124.402200 and the computed value is 124.402177,
	// but the TRI for 6 October 2020 matches the computed value, so it looks like the error was only in the value published for that day -
	// we have not found it in the RBA's quarterly Error Reports yet)
	auto AONIA_total_return_index_not_rounded_task = make_compounded_index_from_start_check_task(
		AONIA,
		rfd,
		AONIA_total_return_index_not_rounded,
		id_not_rounded,
		"Cash Rate Total Return Index (before 20 December 2021)"
	);
	auto AONIA_total_return_index_rounded_task = make_compounded_index_from_previous_business_day_check_task(
		AONIA,
		rfd,
		AONIA_total_return_index_rounded,
		id_rounded,
		"Cash Rate Total Return Index (from 20 December 2021)"
	);
	AONIA_total_return_index_not_rounded_task.get();
	AONIA_total_return_index_rounded_task.get();

	return 0;
}
