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

#include <preceding.h>
#include <modified_preceding.h>
#include <actual_360.h>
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

using namespace fin_calendar;

using namespace reset;



// SWESTR (Swedish krona Short Term Rate) is administered by the Riksbank - from "Framework for the transaction-based reference rate SWESTR" (June 2025,
// https://www.riksbank.se/globalassets/media/statistik/swestr/250605/framework-for-the-transaction-based-reference-rate-swestr.pdf):
// SWESTR is published on every banking day ("Business day: Day on which the RIX payment system is open for transactions"), which is SEST;
// SWESTR is dated by the day of the transactions and published on the following banking day,
// while its average rates and index are dated by the day they are published (their value date is the publication date)
// SWESTR started on September 1, 2021 (the first value that can be used as a reference rate), so the index and the averages start on that day
// (the historical estimates before it are parsed as well, see below)

// from https://www.riksbank.se/en-gb/statistics/swestr/search-swestr/?from=01/09/2021&to=24/12/2026&t=Day&s=Dot&export=csv (retrieved on December 24, 2026)
static auto parse_csv_fixings_SWESTR() -> RateFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 3u,
		.from = 2021y / September / 1d,
		.until = 2026y / December / 22d,
		.date_format = "%d/%m/%Y",
		.separator = ';',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 2u // Publication time, Publicationtype
	};

	return parse_csv_fixings<RateFixings>(
		"SWESTR_2026-12-24_16_1.csv",
		d,
		fin_calendar::static_data::locate_calendar("SEST", d.until),
		3u
	);
}

// the historical estimates of SWESTR, 4 January 2016 to 31 August 2021, from https://www.riksbank.se/en-gb/statistics/swestr/historical-proxy-for-swestr/
// (https://www.riksbank.se/globalassets/media/statistik/swestr/skattning-proxy/dataserie---historiska-skattningar-av-swestr.xlsx, the page updated on 05/06/2025,
// retrieved on December 24, 2026, saved as CSV): "This data series gives an indication of what SWESTR would have been if the transaction-based reference rate
// had been developed during this period" (calculated as SWESTR is, but from a transaction dataset "recreated retrospectively", so without the same quality checks);
// it is only parsed here, to test SEST for the years before SWESTR (its dates are exactly the Riksbank's banking days), not used for the index or the averages
static auto parse_csv_fixings_SWESTR_historical_estimates() -> RateFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 4u,
		.from = 2016y / January / 4d,
		.until = 2021y / August / 31d,
		.date_format = "%d/%m/%Y",
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 0u
	};

	return parse_csv_fixings<RateFixings>(
		"dataserie---historiska-skattningar-av-swestr.csv",
		d,
		fin_calendar::static_data::locate_calendar("SEST", d.until),
		3u
	);
}

// from https://www.riksbank.se/en-gb/statistics/swestr/search-swestr/?from=01/09/2021&to=24/12/2026&t=Average&s=Dot&avgs=SWESTRINDEX&avgs=SWESTRAVG1W&avgs=SWESTRAVG1M&avgs=SWESTRAVG2M&avgs=SWESTRAVG3M&avgs=SWESTRAVG6M&export=csv
// (retrieved on December 24, 2026): the index and the average rates for 1 week, 1, 2, 3 and 6 months, each average with its start date
// (a date is followed by a space before the separator, and the averages are "-" before their first full period, so each one is parsed from its first value:
// September 8, 2021 for 1 week, October 1, 2021 for 1 month, November 1, 2021 for 2 months, December 1, 2021 for 3 months and March 1, 2022 for 6 months)
template<typename Fixings>
static auto _parse_csv_fixings_SWESTR_averages(const std::chrono::year_month_day& from, const unsigned int skip_columns, const unsigned int decimal_places) -> Fixings
{
	const auto d = parser_detail{
		.header_lines = 3u,
		.from = from,
		.until = 2026y / December / 23d,
		.date_format = "%d/%m/%Y",
		.separator = ';',
		.padder = nullopt,
		.not_available = nullopt, // not "-", as negative values start with "-" too (the averages are parsed from their first value)
		.skip_columns = skip_columns // the date's separator, and the columns before
	};

	return parse_csv_fixings<Fixings>(
		"SWESTR_2026-12-24_16_2.csv",
		d,
		fin_calendar::static_data::locate_calendar("SEST", d.until),
		decimal_places
	);
}

static auto parse_csv_fixings_SWESTR_index() -> IndexFixings
{
	return _parse_csv_fixings_SWESTR_averages<IndexFixings>(2021y / September / 1d, 1u, 8u);
}

static auto parse_csv_fixings_SWESTR_1_week_average() -> RateFixings
{
	return _parse_csv_fixings_SWESTR_averages<RateFixings>(2021y / September / 8d, 3u, 5u);
}

static auto parse_csv_fixings_SWESTR_1_month_average() -> RateFixings
{
	return _parse_csv_fixings_SWESTR_averages<RateFixings>(2021y / October / 1d, 5u, 5u);
}

static auto parse_csv_fixings_SWESTR_2_month_average() -> RateFixings
{
	return _parse_csv_fixings_SWESTR_averages<RateFixings>(2021y / November / 1d, 7u, 5u);
}

static auto parse_csv_fixings_SWESTR_3_month_average() -> RateFixings
{
	return _parse_csv_fixings_SWESTR_averages<RateFixings>(2021y / December / 1d, 9u, 5u);
}

static auto parse_csv_fixings_SWESTR_6_month_average() -> RateFixings
{
	return _parse_csv_fixings_SWESTR_averages<RateFixings>(2022y / March / 1d, 11u, 5u);
}



int main()
{
	const auto SWESTR = parse_csv_fixings_SWESTR();
	const auto SWESTR_historical_estimates = parse_csv_fixings_SWESTR_historical_estimates(); // parsing checks SEST from 2016
	// how can we "add" these 2 together? (as for EuroSTR and its pre-EuroSTR)

	const auto last_estimate_date = 2021y / August / 31d;
	const auto& last_estimate = SWESTR_historical_estimates[last_estimate_date];
	assert(last_estimate);

	cout
		<< fixed
		<< setprecision(SWESTR_historical_estimates.get_decimal_places())
		<< "For "
		<< last_estimate_date
		<< " the historical estimate of SWESTR is "
		<< last_estimate->get_value()
		<< endl;

	// from the Framework (section 3.3.3), Index_i = 100 x prod(1 + r_t x n_t / 360), with r_t = SWESTR_(t-1),
	// the SWESTR of the previous banking day, applied for n_t calendar days (so for the weekends and holidays as well)
	constexpr auto rfd = rate_fixings_detail{
		.day_count = actual_360<decimal128_t>{}
	};

	const auto SWESTR_index = parse_csv_fixings_SWESTR_index();

	const auto SWESTR_1_week_average = parse_csv_fixings_SWESTR_1_week_average();
	const auto SWESTR_1_month_average = parse_csv_fixings_SWESTR_1_month_average();
	const auto SWESTR_2_month_average = parse_csv_fixings_SWESTR_2_month_average();
	const auto SWESTR_3_month_average = parse_csv_fixings_SWESTR_3_month_average();
	const auto SWESTR_6_month_average = parse_csv_fixings_SWESTR_6_month_average();

	// the Framework: the index is 100 on September 1, 2021 (t = 0), with 8 decimal places, rounded as late as possible before publication
	constexpr auto id = index_detail{
		.initial_value = 100_dl,
		.initial_date = 2021y / September / 1d,
		.final_round = 8u
	};

	// the Framework: a start date which is not a banking day moves to the preceding banking day, for 1 week (preceding),
	// and for the other periods unless it is in another month (modified preceding); 5 decimal places
	constexpr auto _1wd = average_detail{
		.term = weeks{ 1 },
		.business_day_convention = preceding{},
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	constexpr auto _1md = average_detail{
		.term = months{ 1 },
		.business_day_convention = modified_preceding{},
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	constexpr auto _2md = average_detail{
		.term = months{ 2 },
		.business_day_convention = modified_preceding{},
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	constexpr auto _3md = average_detail{
		.term = months{ 3 },
		.business_day_convention = modified_preceding{},
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	constexpr auto _6md = average_detail{
		.term = months{ 6 },
		.business_day_convention = modified_preceding{},
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	const auto date = 2026y / December / 23d;

	const auto& indx = SWESTR_index[date];
	assert(indx);

	// check the latest data available in this example
	cout
		<< fixed
		<< setprecision(SWESTR_index.get_decimal_places())
		<< "For "
		<< date
		<< " SWESTR Index is "
		<< indx->get_value()
		<< " and the same computed value is "
		<< index(SWESTR, rfd, date, id).get_value()
		<< endl;

	const auto print_average = [&SWESTR, &rfd, &date](const RateFixings& fixings, const average_detail& ad, const string& label)
	{
		const auto& a = fixings[date];
		assert(a);

		cout
			<< fixed
			<< setprecision(fixings.get_decimal_places())
			<< "For "
			<< date
			<< " "
			<< label
			<< " is "
			<< a->get_value()
			<< " and the same computed value is "
			<< average(SWESTR, rfd, date, ad).percent.get_value()
			<< endl;
	};

	print_average(SWESTR_1_week_average, _1wd, "SWESTR 1 Week Average");
	print_average(SWESTR_1_month_average, _1md, "SWESTR 1 Month Average");
	print_average(SWESTR_2_month_average, _2md, "SWESTR 2 Month Average");
	print_average(SWESTR_3_month_average, _3md, "SWESTR 3 Month Average");
	print_average(SWESTR_6_month_average, _6md, "SWESTR 6 Month Average");

	// look for inconsistencies in the data

	auto SWESTR_index_task = make_compounded_index_from_start_check_task(
		SWESTR,
		rfd,
		SWESTR_index,
		id,
		"SWESTR Index"
	);

	auto SWESTR_1_week_average_task = make_compounded_average_check_task(
		SWESTR,
		rfd,
		SWESTR_1_week_average,
		_1wd,
		"SWESTR 1 Week Average"
	);

	auto SWESTR_1_month_average_task = make_compounded_average_check_task(
		SWESTR,
		rfd,
		SWESTR_1_month_average,
		_1md,
		"SWESTR 1 Month Average"
	);

	auto SWESTR_2_month_average_task = make_compounded_average_check_task(
		SWESTR,
		rfd,
		SWESTR_2_month_average,
		_2md,
		"SWESTR 2 Month Average"
	);

	auto SWESTR_3_month_average_task = make_compounded_average_check_task(
		SWESTR,
		rfd,
		SWESTR_3_month_average,
		_3md,
		"SWESTR 3 Month Average"
	);

	auto SWESTR_6_month_average_task = make_compounded_average_check_task(
		SWESTR,
		rfd,
		SWESTR_6_month_average,
		_6md,
		"SWESTR 6 Month Average"
	);

	SWESTR_index_task.get();
	SWESTR_1_week_average_task.get();
	SWESTR_1_month_average_task.get();
	SWESTR_2_month_average_task.get();
	SWESTR_3_month_average_task.get();
	SWESTR_6_month_average_task.get();

	return 0;
}
