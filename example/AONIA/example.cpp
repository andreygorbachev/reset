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

#include <chrono>
#include <iostream>
#include <iomanip>
#include <ios>
#include <cassert>
#include <optional>

using namespace std;
using namespace std::chrono;

using namespace reset;



// from https://www.rba.gov.au/mkt-operations/resources/cash-rate-methodology/cash-rate-procedures-manual.html (last updated 21 July 2026):
// "The Cash Rate is also known by the acronym AONIA in financial markets."
// "Business Day – a day upon which the Cash Market is open; this is a weekday on which banks generally are open for business in Sydney or Melbourne
// (this aligns with the definition of Settlement Day in the RITS Regulations)."
// "No Cash Rate will be published by the Cash Rate Administrator for those days on which the Cash Market is closed."
// (so AONIA uses both Sydney and Melbourne calendars - a day is a holiday only if it is a holiday in both)
static constexpr auto Sydney = "Australia/Sydney";
static constexpr auto Melbourne = "Australia/Melbourne";


// from https://www.rba.gov.au/statistics/tables/ (Statistical Table F1, "Interest Rates and Yields – Money Market", published 10 December 2026)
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
	// in F1 the Cash Rate is dated by the Report Date (the day it applies to), and is published on the next Business Day (the Publication Date),
	// so the Cash Rate for 10 December 2026 is not yet available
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

static auto parse_csv_fixings_AONIA_total_return_index() -> IndexFixings
{
	auto d = make_parser_detail();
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

	const auto AONIA_total_return_index = parse_csv_fixings_AONIA_total_return_index();
	// "The base period for the TRI is 4 January 2011 = 100."
	// "From 20 December 2021 the TRI for a particular Business Day will be calculated using: the value of the TRI for the previous Business Day rounded to 6 decimal places ...
	// Prior to 20 December 2021 ... the value of the TRI for the previous Business Day rounded to floating point accuracy"
	// (checking the TRI against AONIA is the next step)

	const auto date = 2026y / December / 9d;

	const auto& rate = AONIA[date];
	assert(rate);

	const auto& indx = AONIA_total_return_index[date];
	assert(indx);

	cout
		<< fixed
		<< setprecision(AONIA.get_decimal_places())
		<< "For "
		<< date
		<< " AONIA is "
		<< rate->get_value()
		<< setprecision(AONIA_total_return_index.get_decimal_places())
		<< " and the Cash Rate Total Return Index is "
		<< indx->get_value()
		<< endl;

	return 0;
}
