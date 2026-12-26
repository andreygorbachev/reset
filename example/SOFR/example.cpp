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
#include <average.h>
#include <rate.h>
#include <compounded.h>

#include <actual_360.h>

#include <calendar.h>

#include <fin_calendar/static_data.h>

#include <boost/decimal.hpp>

#include <chrono>
#include <iostream>
#include <iomanip>
#include <ios>
#include <cassert>
#include <optional>
#include <string>
#include <stdexcept>

using namespace std;
using namespace std::chrono;

using namespace boost::decimal;
using namespace boost::decimal::literals;

using namespace gregorian;
using namespace gregorian::util;

using namespace fin_calendar;

using namespace reset;



static auto parse_csv_fixings_SOFR() -> RateFixings
{
	// from https://www.newyorkfed.org/markets/reference-rates/sofr

	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2018y / April / 2d,
		.until = 2026y / April / 9d,
		.date_format = "%m/%d/%Y",
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 1u
	};

	return parse_csv_fixings<RateFixings>(
		"SOFR.csv",
		d,
		fin_calendar::static_data::locate_calendar("US/SOFR", d.until),
		2u
	);
}

static auto parse_csv_fixings_EFFR() -> RateFixings
{
	// from https://www.newyorkfed.org/markets/reference-rates/effr (the full history, downloaded on December 20, 2026 and saved as .csv)
	// published on Federal Reserve Bank of New York business days ("publication of the EFFR and OBFR follows the Federal Reserve Bank of New York's Holiday Schedule"),
	// so the fixings also test NYFD (e.g. the EFFR was published on Good Friday, on Lincoln's Birthday and Election Day, on the Fridays before Saturday holidays,
	// during Hurricane Sandy, on September 11-14, 2001 and on the national days of mourning in 2004, 2007, 2018 and 2025)
	// as published, EFFR.csv also has a row for Sunday, July 20, 2003 (with the same values as Monday, July 21, 2003), which is not a business day,
	// so these fixings are inconsistent with NYFD and the constructor throws - a question to the New York Fed (rateproduction@ny.frb.org) about it was drafted on December 20, 2026
	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2000y / July / 3d,
		.until = 2026y / December / 17d,
		.date_format = "%m/%d/%Y",
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 1u
	};

	return parse_csv_fixings<RateFixings>(
		"EFFR.csv",
		d,
		fin_calendar::static_data::locate_calendar("NYFD", d.until),
		2u
	);
}


static auto parse_csv_fixings_SOFR_compounded_index() -> IndexFixings
{
	// from https://www.newyorkfed.org/markets/reference-rates/sofr-averages-and-index

	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2020y / March / 2d, // get even earlier data?
		.until = 2026y / April / 10d,
		.date_format = "%m/%d/%Y",
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 15u
	};

	return parse_csv_fixings<IndexFixings>(
		"SOFR Compounded Index.csv", // also includes averages, so maybe needs a better name
		d,
		fin_calendar::static_data::locate_calendar("US/SOFR", d.until),
		8u
	);
}

static auto parse_csv_fixings_SOFR_30_day_average() -> RateFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2020y / March / 2d,
		.until = 2026y / April / 10d,
		.date_format = "%m/%d/%Y",
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 12u
	};

	return parse_csv_fixings<RateFixings>(
		"SOFR Compounded Index.csv",
		d,
		fin_calendar::static_data::locate_calendar("US/SOFR", d.until),
		5u
	);
}

static auto parse_csv_fixings_SOFR_90_day_average() -> RateFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2020y / March / 2d,
		.until = 2026y / April / 10d,
		.date_format = "%m/%d/%Y",
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 13u
	};

	return parse_csv_fixings<RateFixings>(
		"SOFR Compounded Index.csv",
		d,
		fin_calendar::static_data::locate_calendar("US/SOFR", d.until),
		5u
	);
}

static auto parse_csv_fixings_SOFR_180_day_average() -> RateFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2020y / March / 2d,
		.until = 2026y / April / 10d,
		.date_format = "%m/%d/%Y",
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 14u
	};

	return parse_csv_fixings<RateFixings>(
		"SOFR Compounded Index.csv",
		d,
		fin_calendar::static_data::locate_calendar("US/SOFR", d.until),
		5u
	);
}



int main()
{
	const auto SOFR = parse_csv_fixings_SOFR();

	constexpr auto rfd = rate_fixings_detail{
		.day_count = actual_360<decimal128_t>{}
	};

	const auto SOFR_compounded_index = parse_csv_fixings_SOFR_compounded_index();

	const auto SOFR_30_day_average = parse_csv_fixings_SOFR_30_day_average();
	assert(SOFR_30_day_average.get_calendar() == SOFR_compounded_index.get_calendar());
	const auto SOFR_90_day_average = parse_csv_fixings_SOFR_90_day_average();
	assert(SOFR_90_day_average.get_calendar() == SOFR_compounded_index.get_calendar());
	const auto SOFR_180_day_average = parse_csv_fixings_SOFR_180_day_average();
	assert(SOFR_180_day_average.get_calendar() == SOFR_compounded_index.get_calendar());

	// from https://www.newyorkfed.org/markets/opolicy/operating_policy_200212
	constexpr auto id = index_detail{
		.initial_value = 1_dl,
		.initial_date = 2018y / April / 2d,
		.final_round = 8u
	};

	constexpr auto _30dd = average_detail{
		.term = days{ 30 },
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	constexpr auto _90dd = average_detail{
		.term = days{ 90 },
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	constexpr auto _180dd = average_detail{
		.term = days{ 180 },
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	const auto date = 2026y / April / 10d;

	const auto& indx = SOFR_compounded_index[date];
	assert(indx);

	// check the latest data available in this example
	cout
		<< fixed
		<< setprecision(SOFR_compounded_index.get_decimal_places())
		<< "For "
		<< date
		<< " SOFR Compounded Index is "
		<< indx->get_value()
		<< " and the same computed value is "
		<< index(SOFR, rfd, date, id).get_value()
		<< endl;

	const auto& _30d_avg = SOFR_30_day_average[date];
	assert(_30d_avg);

	cout
		<< fixed
		<< setprecision(SOFR_30_day_average.get_decimal_places())
		<< "For "
		<< date
		<< " SOFR 30 Day Average is "
		<< _30d_avg->get_value()
		<< " and the same computed value is "
		<< average(SOFR, rfd, date, _30dd).percent.get_value()
		<< endl;

	const auto& _90d_avg = SOFR_90_day_average[date];
	assert(_90d_avg);

	cout
		<< fixed
		<< setprecision(SOFR_90_day_average.get_decimal_places())
		<< "For "
		<< date
		<< " SOFR 90 Day Average is "
		<< _90d_avg->get_value()
		<< " and the same computed value is "
		<< average(SOFR, rfd, date, _90dd).percent.get_value()
		<< endl;

	const auto& _180d_avg = SOFR_180_day_average[date];
	assert(_180d_avg);

	cout
		<< fixed
		<< setprecision(SOFR_180_day_average.get_decimal_places())
		<< "For "
		<< date
		<< " SOFR 180 Day Average is "
		<< _180d_avg->get_value()
		<< " and the same computed value is "
		<< average(SOFR, rfd, date, _180dd).percent.get_value()
		<< endl;

	const auto& SIFMA_calendar = fin_calendar::static_data::locate_calendar("USGS", date);

	// look for inconsistencies in the data

	const auto SOFR_compounded_index_label = "SOFR Compounded Index";
	auto SOFR_compounded_index_task = make_compounded_index_from_start_check_task(
		SOFR,
		rfd,
		SOFR_compounded_index,
		id,
		SOFR_compounded_index_label
	);

	const auto SOFR_30_day_average_label = "SOFR 30 Day Average";
	auto SOFR_30_day_average_task = make_compounded_average_check_task(
		SOFR,
		rfd,
		SOFR_30_day_average,
		_30dd,
		SOFR_30_day_average_label
	);

	const auto SOFR_90_day_average_label = "SOFR 90 Day Average";
	auto SOFR_90_day_average_task = make_compounded_average_check_task(
		SOFR,
		rfd,
		SOFR_90_day_average,
		_90dd,
		SOFR_90_day_average_label
	);

	const auto SOFR_180_day_average_label = "SOFR 180 Day Average";
	auto SOFR_180_day_average_task = make_compounded_average_check_task(
		SOFR,
		rfd,
		SOFR_180_day_average,
		_180dd,
		SOFR_180_day_average_label
	);

	SOFR_compounded_index_task.get();
	SOFR_30_day_average_task.get();
	SOFR_90_day_average_task.get();
	SOFR_180_day_average_task.get();

	// interesting case around Good Friday (April 3, 2026)
	// SOFR was not published for it, but it is a U.S. Government Securities Business Day (SIFMA recommended only an early close), so the same formula has two results:
	// - on the days when SOFR is published there is one step of 4 days from Thursday to Monday (this is how the New York Fed compounds the index)
	// - on the U.S. Government Securities Business Days (this is how the ISDA definitions compound) there is one more step on Friday, with Thursday's rate as a fallback
	// (the compounded index is rounded to 8 decimal places, so the rate from it can still differ from the first one in the last digits)
	constexpr auto rd = rate_detail{
		.start = 2026y / March / 30d,
		.end = 2026y / April / 10d,
		.day_count = actual_360<decimal128_t>{},
		.round = 5u + 2u // as we deal with fractions, rather than rates
	};
	const/*expr*/ auto cd_publication = compounded_detail{
		.calendar = SOFR.get_calendar()
	};
	const/*expr*/ auto cd_USGS = compounded_detail{
		.calendar = fin_calendar::static_data::locate_calendar("USGS", rd.end) // as known at the end, so with any closure announced during the period
	};
	cout
		<< fixed
		<< setprecision(rd.round) // should be 5 rather than 7
		<< "Compounded SOFR average rate between "
		<< rd.start
		<< " and "
		<< rd.end
		<< " from compounded index is "
		<< compounded(SOFR_compounded_index, rd).percent.get_value()
		<< ", the \"long formula\" rate over the same period on SOFR publication days is "
		<< compounded(SOFR, rfd, cd_publication, rd).percent.get_value()
		<< " and on U.S. Government Securities Business Days is "
		<< compounded(SOFR, rfd, cd_USGS, rd).percent.get_value()
		<< endl;

	// no compounded index or averages are published for EFFR to compare against, so only show a fixing
	// temporary: catch the exception from the row for July 20, 2003 (see parse_csv_fixings_EFFR) - remove the try/catch once the New York Fed has answered
	try
	{
		const auto EFFR = parse_csv_fixings_EFFR();

		const auto& EFFR_latest = EFFR[EFFR.get_time_series().get_period().get_until()];
		assert(EFFR_latest);

		cout
			<< fixed
			<< setprecision(EFFR.get_decimal_places())
			<< "For "
			<< EFFR.get_time_series().get_period().get_until()
			<< " EFFR is "
			<< EFFR_latest->get_value()
			<< endl;
	}
	catch (const out_of_range& e)
	{
		cerr << "EFFR could not be loaded: " << e.what() << endl;
	}

	return 0;
}
