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

#include <scaled_value.h>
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



// not an RFR: the 10-year Treasury yield is used here only as a test of USGS
static auto parse_csv_fixings_DGS10() -> RateFixings
{
	// from https://fred.stlouisfed.org/series/DGS10 (Market Yield on U.S. Treasury Securities at 10-Year Constant Maturity, Quoted on an Investment Basis,
	// from the Federal Reserve Board's H.15 release, based on the U.S. Treasury's daily yield curve; the full history, downloaded on December 22, 2026 as .csv),
	// where a day without a value has an empty field
	// a yield is published on the days the Treasury market trades, so the fixings test USGS (and not America/USA):
	// e.g. no yield on the SIFMA full closes (Good Friday, Hurricane Sandy on October 30, 2012, the National Day of Mourning for President George H.W. Bush on December 5, 2018),
	// but a yield on the SIFMA early closes (the Good Fridays with an Employment Situation release, e.g. April 3, 2015, the noon close on October 29, 2012)
	// and on the federal holidays observed on a Friday when SIFMA does not close (e.g. June 18, 2021, December 31, 2021, November 10, 2023)
	// (the history starts in 1962, but USGS starts at the beginning of Epoch)
	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2012y / January / 1d,
		.until = 2026y / December / 18d,
		.date_format = "%Y-%m-%d",
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 0u
	};

	return parse_csv_fixings<RateFixings>(
		"DGS10.csv",
		d,
		fin_calendar::static_data::locate_calendar("USGS", d.until),
		2u
	);
}



int main()
{
	// parsing the fixings checks them against USGS (a yield on each business day and on no other day), otherwise it throws
	const auto DGS10 = parse_csv_fixings_DGS10();

	const auto& DGS10_latest = DGS10[DGS10.get_time_series().get_period().get_until()];
	assert(DGS10_latest);

	cout
		<< fixed
		<< setprecision(DGS10.get_decimal_places())
		<< "For "
		<< DGS10.get_time_series().get_period().get_until()
		<< " the 10-year Treasury yield (DGS10) is "
		<< DGS10_latest->get_value()
		<< endl;

	return 0;
}
