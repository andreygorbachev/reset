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



// the OCR (Official Cash Rate) is set by the Reserve Bank of New Zealand; it is also known as NZIONA (ISDA, LCH)
// the OCR Compound Index is administered by the New Zealand Financial Benchmark Facility (NZFBF), from
// "OCR Compound Index and Realised NZONIA - Operating Principles and Methodology" (January 2026):
// "Realised NZONIA is a backward-looking rate based on the OCR, compounded daily in arrears over the relevant period."
// "A "New Zealand Business Day" is defined in the New Zealand Financial Markets Association (NZFMA) Business Day Guidance."
// from the NZFMA "New Zealand Business Day (NZBD) - FAQs" (current as at 14 November 2025) -
// https://www.nzfma.org/files/market-conventions/NZBD-FAQs---updated-14.11.2025.pdf:
// "The NZBD Guidance will be effective from 6 October 2025." - from then "all locally observed provincial Anniversary Day public holidays,
// including Wellington and Auckland" are good business days, while "no nationally observed public holiday will be good business day"
// (so a New Zealand Business Day is a business day of Pacific/NewZealand)
// before that, from https://www.nzfbf.co.nz/holidays: "where these public holidays occur on a standard business day (Monday to Friday),
// NO reference rates are published. Exception - BKBM rates (NZ Bank Bills) are calculated and published on both Wellington and Auckland Anniversary Days"
// the OCR Compound Index data (back to 17 March 1999, its base date) follows:
// - Pacific/NewZealand up to 2020 (the index was first published on 1 December 2020, so earlier values were computed afterwards),
// - Pacific/NewZealand and Wellington and Auckland Anniversary Days from 2021 to 2025,
// - Pacific/NewZealand from 2026 (the first Anniversary Days after the NZBD Guidance)
// (there is no OCR Compound Index or OCR in the data on any other weekday)
static auto make_OCR_calendar(const year_month_day& asof) -> gregorian::calendar
{
	using gregorian::static_data::locate_calendar;

	// Wellington and Auckland Anniversary Days on which the OCR Compound Index was not published
	const auto not_published = gregorian::calendar{
		gregorian::NoWeekend,
		gregorian::schedule{
			gregorian::util::days_period{ 1999y / March / 17d, asof },
			{
				2021y / January / 25d, // Wellington
				2021y / February / 1d, // Auckland
				2022y / January / 24d, // Wellington
				2022y / January / 31d, // Auckland
				2023y / January / 23d, // Wellington
				2023y / January / 30d, // Auckland
				2024y / January / 22d, // Wellington
				2024y / January / 29d, // Auckland
				2025y / January / 20d, // Wellington
				2025y / January / 27d, // Auckland
			}
		}
	};

	return locate_calendar("Pacific/NewZealand", asof) | not_published;
}


// from https://www.nzfma.org/nzdata/nz-ocr-compound-index - the 24-hour delayed OCR Compound Index file
// (https://www.nzdata.org/NZOCRCompoundIndex/NZOCRCompoundIndex.xlsx, 17 March 1999 to 17 December 2026), saved as CSV
// (the most recent date first)

static constexpr auto make_parser_detail() -> parser_detail
{
	return parser_detail{
		.header_lines = 1u,
		.from = 1999y / March / 17d,
		.until = 2026y / December / 17d,
		.date_format = "%d %B %Y",
		.separator = ',',
		.not_available = nullopt,
		.skip_columns = 0u
	};
}

static auto parse_csv_fixings_OCR() -> RateFixings
{
	const auto d = make_parser_detail();

	// the OCR is dated by the business day it applies to: "The rate is applicable to the current business day (T+0)."
	return parse_csv_fixings<RateFixings>(
		"NZOCRCompoundIndex.csv",
		d,
		make_OCR_calendar(d.until),
		2u
	);
}

static auto parse_csv_fixings_OCR_compound_index(
	const year_month_day& from,
	const year_month_day& until
) -> IndexFixings
{
	auto d = make_parser_detail();
	d.from = from;
	d.until = until;
	d.skip_columns = 1u;

	// "OCR Compound Index is rounded to 12 decimal places."
	return parse_csv_fixings<IndexFixings>(
		"NZOCRCompoundIndex.csv",
		d,
		make_OCR_calendar(d.until),
		12u
	);
}



int main()
{
	const auto OCR = parse_csv_fixings_OCR();
	const auto OCR_compound_index = parse_csv_fixings_OCR_compound_index(1999y / March / 17d, 2026y / December / 17d);

	constexpr auto rfd = rate_fixings_detail{
		.day_count = actual_365_fixed<decimal128_t>{}
	};

	// "OCR Compound Index_i = OCR Compound Index_{i-1} x (1 + OCR_{i-1} x a_{i-1} / 365)", where
	// "OCR Compound Index_{i-1} = The OCR Compound Index for the business day i-1, calculated on business day i-1, rounded to 12 decimal places" and
	// "a_{i-1} = The number of calendar days for which OCR_{i-1} applies. This is equal to the number of calendar days between business day i and business day i-1"
	// (e.g. the index for 10 December 2026 uses the OCR for 9 December 2026, 2.75, not the OCR for 10 December 2026, 3.00)
	// "The index will have a base of 100 as of 17 March 1999."
	// "OCR Compound Index is rounded to 12 decimal places."
	// (as each value is computed from the previous published value, the check below starts from the previous published value for each business day)

	// ToDo: 475 published values differ from the computed ones, each by 1 in the 12th decimal place,
	// as in the last row of the methodology's own (illustrative) example (268.132219336953 for 30 May 2024, while 268.132219336952 is computed) - to be confirmed with NZFBF
	// (not in the methodology, but every published value is matched if the factor (1 + OCR_{i-1} x a_{i-1} / 365) is
	// rounded to 15 decimal places up to 30 November 2020 (values computed before the index was first published on 1 December 2020)
	// and truncated to 15 decimal places from 1 December 2020 - index_detail has factor_round and factor_trunc for this, if confirmed)
	constexpr auto id = index_detail{
		.initial_value = 100_dl,
		.initial_date = 1999y / March / 17d,
		.step_round = 12u,
		.final_round = 12u
	};

	const auto date = 2026y / December / 17d;

	const auto& indx = OCR_compound_index[date];
	assert(indx);

	const auto previous_date = 2026y / December / 16d;

	auto id_previous = id;
	id_previous.initial_date = previous_date;
	id_previous.initial_value = OCR_compound_index[previous_date]->get_value();

	// check the latest data available in this example
	cout
		<< fixed
		<< setprecision(OCR_compound_index.get_decimal_places())
		<< "For "
		<< date
		<< " OCR Compound Index is "
		<< indx->get_value()
		<< " and the same computed value is "
		<< index(OCR, rfd, date, id_previous).get_value()
		<< endl;

	// look for inconsistencies in the index data
	auto OCR_compound_index_task = make_compounded_index_from_previous_business_day_check_task(
		OCR,
		rfd,
		OCR_compound_index,
		id,
		"OCR Compound Index"
	);
	OCR_compound_index_task.get();

	return 0;
}
