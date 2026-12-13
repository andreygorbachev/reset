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

#include <calendar.h>
#include <static_data.h>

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
// (so a day is a holiday only if banks are closed in both Sydney and Melbourne - this is & of calendars, as & and | of calendars work on holidays;
// banks are closed in Sydney on NSW public holidays and on the NSW Bank Holiday, which is not a public holiday, so it has its own calendar,
// while in Melbourne banks are closed on Victorian public holidays only)
// (so the AONIA data only checks the days when both Sydney and Melbourne are closed, not the days when only one of them is)
static auto make_AONIA_calendar(const year_month_day& asof) -> gregorian::calendar
{
	using gregorian::static_data::locate_calendar;

	return
		(locate_calendar("Australia/Sydney", asof) | locate_calendar("Australia/NSWBankHoliday", asof)) &
		locate_calendar("Australia/Melbourne", asof);
}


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
		make_AONIA_calendar(d.until),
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
		make_AONIA_calendar(d.until),
		6u
	);
}



// SOFIA (Secured Overnight Funding Index Australia) is administered by ASX Benchmarks - from
// https://www.asx.com.au/connectivity-and-data/information-services/benchmarks/benchmark-data/sofia:
// "Non-publication days: Weekends, NSW public holidays and the NSW Bank Holiday (first Monday in August)."
// (the SOFIA Methodology and Conventions (Final), version 1.0 of 25/06/2026, does not define a business day)
// from the SOFIA Methodology and Conventions (Final):
// "SOFIA will be published on each business day based on transactions from the prior business day, for example:
// SOFIA with a fixing date/value date of 23 June 2026, will be published on the morning of 24 June 2026"
// (so, as for AONIA in F1, SOFIA is dated by the day it applies to)
static auto make_SOFIA_calendar(const year_month_day& asof) -> gregorian::calendar
{
	using gregorian::static_data::locate_calendar;

	return locate_calendar("Australia/Sydney", asof) | locate_calendar("Australia/NSWBankHoliday", asof);
}

// from the SOFIA beta spreadsheet (sofia-beta-version.xlsx on the page above, 4 January 2022 to 10 September 2026), saved as CSV
// (beta SOFIA is test data: "The beta rate is not intended for, and ASX expressly prohibits its use for, any other purpose,
// including as a reference, index or benchmark in financial instruments, financial contracts, or investment funds.")
// (SOFIA is published from 28 September 2026, but only 10 days of history are available on the ASX website)
[[maybe_unused]] static auto parse_csv_fixings_SOFIA() -> RateFixings // not used for now, see main
{
	// ToDo: the beta data is not consistent with the non-publication days on some days
	// (SOFIA on 7 August 2023 and 5 August 2024, NSW Bank Holidays, and on 2 October 2023, NSW Labour Day,
	// each from very few trades, and no SOFIA on 12 December 2022, a business day)
	// (also, 28 July 2023 and 14 June 2024 appear twice in the beta data, with the same values)
	const auto d = parser_detail{
		.header_lines = 8u, // the description of the beta rate is a single cell over 4 lines
		.from = 2022y / January / 4d,
		.until = 2026y / September / 10d,
		.date_format = "%d/%m/%Y",
		.separator = ',',
		.not_available = nullopt,
		.skip_columns = 0u // SOFIA Overnight (%) VWAP
	};

	// the final SOFIA rate "will be rounded to four decimal places",
	// but the beta spreadsheet shows two decimal places, which is what is saved as CSV
	return parse_csv_fixings<RateFixings>(
		"sofia-beta-version.csv",
		d,
		make_SOFIA_calendar(d.until),
		2u
	);
}



int main()
{
	const auto AONIA = parse_csv_fixings_AONIA();

	// ToDo: SOFIA is temporarily disabled, as the beta data is not consistent with the non-publication days on 4 days
	// (see parse_csv_fixings_SOFIA), which makes the fixings check fail - to be confirmed with ASX
	//const auto SOFIA = parse_csv_fixings_SOFIA();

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
	// - from 20 December 2021 we continue from our own TRI for 17 December 2021 (computed as above), rounding each step to 6 decimal places
	//   (not from the published TRI, so that an error in a published TRI which was used for the next Business Day would show for all the following Business Days)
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
	// (starts from 17 December 2021, the start of the chain with rounded steps)

	// computed from 17 December 2021 for each Business Day, with each step rounded
	const auto id_rounded = index_detail{
		.initial_value = index(AONIA, rfd, last_not_rounded, id_not_rounded).get_value(),
		.initial_date = last_not_rounded,
		.step_round = 6u,
		.final_round = 6u
	};

	const auto date = 2026y / December / 10d;

	const auto& indx = AONIA_total_return_index[date];
	assert(indx);

	// check the latest data available in this example
	cout
		<< fixed
		<< setprecision(AONIA_total_return_index.get_decimal_places())
		<< "For "
		<< date
		<< " Cash Rate Total Return Index is "
		<< indx->get_value()
		<< " and the same computed value is "
		<< index(AONIA, rfd, date, id_rounded).get_value()
		<< endl;

	//const auto SOFIA_date = 2026y / September / 10d;

	//const auto& SOFIA_rate = SOFIA[SOFIA_date];
	//assert(SOFIA_rate);

	//cout
	//	<< fixed
	//	<< setprecision(SOFIA.get_decimal_places())
	//	<< "For "
	//	<< SOFIA_date
	//	<< " SOFIA (beta) is "
	//	<< SOFIA_rate->get_value()
	//	<< endl;

	// look for inconsistencies in the index data
	// (5 October 2020 is reported: the published TRI is 124.402200 and the computed value is 124.402177,
	// so the published value looks like the computed value rounded to 4 decimal places instead of 6 (124.4022);
	// the TRI for 6 October 2020 matches the computed value, so the error was only in the value published for that day -
	// to be confirmed with the RBA)
	auto AONIA_total_return_index_not_rounded_task = make_compounded_index_from_start_check_task(
		AONIA,
		rfd,
		AONIA_total_return_index_not_rounded,
		id_not_rounded,
		"Cash Rate Total Return Index (before 20 December 2021)"
	);
	auto AONIA_total_return_index_rounded_task = make_compounded_index_from_start_check_task(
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
