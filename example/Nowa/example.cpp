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

#include "Nowa_average.h"

#include <scaled_value.h>
#include <fixings.h>
#include <index.h>
#include <average.h>

#include <modified_following.h>
#include <actual_365_fixed.h>

#include <boost/decimal.hpp>

#include <chrono>
#include <iostream>
#include <iomanip>
#include <ios>
#include <cassert>
#include <optional>
#include <string>
#include <string_view>

using namespace std;
using namespace std::chrono;

using namespace boost::decimal;
using namespace boost::decimal::literals;

using namespace fin_calendar;

using namespace reset;



// Nowa (Norwegian Overnight Weighted Average) is administered by Norges Bank (from January 1, 2020, when the principles for calculating it were changed as well)
// it is calculated for all Norwegian banking days, which is NOOS, and published on the following banking day

// from https://data.norges-bank.no/api/data/SHORT_RATES/B.NOWA.ON..?format=csv-ts&locale=en&dimensionAtObservation=UNIT_MEASURE&bom=include (retrieved on December 29, 2026),
// which is the link on https://www.norges-bank.no/en/topics/statistics/nowa-data/Nowa-daily/ without its lastNObservations=100
// (the file starts on September 30, 2011, but NOOS starts in 2012)
static auto parse_csv_fixings_Nowa() -> RateFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 1u,
		.from = 2012y / January / 2d,
		.until = 2026y / December / 28d,
		.separator = ';',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 2u, // Banks borrowing, Banks lending
		.skip_columns_before_date = 6u
	};

	return parse_csv_fixings<RateFixings>(
		"SHORT_RATES.csv",
		d,
		"NOOS",
		2u
	);
}

// from https://data.norges-bank.no/api/data/NB,SHORT_RATES/.NOWA.1D.I.?format=excel-ts&labels=name&locale=no&dimensionAtObservation=UNIT_MEASURE (retrieved on December 29, 2026),
// which is the "Nowa index - CSV" link on https://www.norges-bank.no/en/topics/statistics/nowa-data/nowa-index/
static auto parse_csv_fixings_Nowa_index() -> IndexFixings
{
	constexpr auto d = parser_detail{
		.header_lines = 5u,
		.from = 2020y / January / 2d,
		.until = 2026y / December / 29d,
		.separator = ',',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 0u
	};

	return parse_csv_fixings<IndexFixings>(
		"SHORT_RATES (1).csv",
		d,
		"NOOS",
		8u
	);
}

// from https://data.norges-bank.no/api/data/NB,SHORT_RATES/.NOWA_AVERAGE?format=csv-ts&labels=name&locale=en&dimensionAtObservation=UNIT_MEASURE (retrieved on December 29, 2026),
// which is the "Nowa average - CSV" link on https://www.norges-bank.no/en/topics/statistics/nowa-data/nowa-average/
// (the 3 averages are one after another in the file, each dated by the start of its interest rate period)
static auto _parse_csv_fixings_Nowa_average(const string_view line_prefix, const year_month_day& until) -> RateFixings
{
	const auto d = parser_detail{
		.header_lines = 1u,
		.from = 2020y / January / 6d,
		.until = until,
		.separator = ';',
		.padder = nullopt,
		.not_available = nullopt,
		.skip_columns = 3u, // Observation Period End, Observation Period Start, Publish Date
		.skip_columns_before_date = 3u,
		.line_prefix = line_prefix
	};

	return parse_csv_fixings<RateFixings>(
		"SHORT_RATES (2).csv",
		d,
		"NOOS",
		5u
	);
}

static auto parse_csv_fixings_Nowa_1_month_average() -> RateFixings
{
	return _parse_csv_fixings_Nowa_average("Business;Nowa Averages;1 months;", 2026y / November / 30d);
}

static auto parse_csv_fixings_Nowa_3_month_average() -> RateFixings
{
	return _parse_csv_fixings_Nowa_average("Business;Nowa Averages;3 months;", 2026y / September / 30d);
}

static auto parse_csv_fixings_Nowa_6_month_average() -> RateFixings
{
	return _parse_csv_fixings_Nowa_average("Business;Nowa Averages;6 months;", 2026y / June / 30d);
}



int main()
{
	const auto Nowa = parse_csv_fixings_Nowa();

	constexpr auto rfd = rate_fixings_detail{
		.day_count = actual_365_fixed<decimal128_t>{}
	};

	const auto Nowa_index = parse_csv_fixings_Nowa_index();

	const auto Nowa_1_month_average = parse_csv_fixings_Nowa_1_month_average();
	const auto Nowa_3_month_average = parse_csv_fixings_Nowa_3_month_average();
	const auto Nowa_6_month_average = parse_csv_fixings_Nowa_6_month_average();

	// from the technical documentation (see Nowa_average.h): the index is 100 on January 2, 2020, and each value is calculated from the one before;
	// the documentation does not say so, but its examples (and the data) use the published value, so the index is rounded at every step
	constexpr auto id = index_detail{
		.initial_value = 100_dl,
		.initial_date = 2020y / January / 2d,
		.step_round = 8u
	};

	constexpr auto _1md = average_detail{
		.term = months{ 1 },
		.business_day_convention = modified_following{},
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	constexpr auto _3md = average_detail{
		.term = months{ 3 },
		.business_day_convention = modified_following{},
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	constexpr auto _6md = average_detail{
		.term = months{ 6 },
		.business_day_convention = modified_following{},
		.final_round = 5u + 2u // as we deal with fractions, rather than rates
	};

	// check the latest data available in this example

	const auto date = Nowa_index.get_time_series().get_period().get_until();

	const auto& indx = Nowa_index[date];
	assert(indx);

	cout
		<< fixed
		<< setprecision(Nowa_index.get_decimal_places())
		<< "For "
		<< date
		<< " Nowa Index is "
		<< indx->get_value()
		<< " and the same computed value is "
		<< index(Nowa, rfd, date, id).get_value()
		<< endl;

	const auto print_average = [&Nowa, &rfd](const RateFixings& fixings, const average_detail& ad, const string& label)
	{
		const auto start = fixings.get_time_series().get_period().get_until(); // of the interest rate period

		const auto& a = fixings[start];
		assert(a);

		cout
			<< fixed
			<< setprecision(fixings.get_decimal_places())
			<< "For "
			<< start
			<< " "
			<< label
			<< " is "
			<< a->get_value()
			<< " and the same computed value is "
			<< Nowa_average(Nowa, rfd, start, ad).percent.get_value()
			<< endl;
	};

	print_average(Nowa_1_month_average, _1md, "Nowa 1 Month Average");
	print_average(Nowa_3_month_average, _3md, "Nowa 3 Month Average");
	print_average(Nowa_6_month_average, _6md, "Nowa 6 Month Average");

	// look for inconsistencies in the data
	//
	// 2 are expected: the 1 month average from November 30, 2023 and the 6 month average from June 30, 2023;
	// both interest rate periods end on Saturday, December 30, 2023, which is Friday, December 29, 2023 with modified following,
	// but in the published data they end on Tuesday, January 2, 2024 (so in another month)

	auto Nowa_index_task = make_compounded_index_from_start_check_task(
		Nowa,
		rfd,
		Nowa_index,
		id,
		"Nowa Index"
	);

	auto Nowa_1_month_average_task = make_compounded_average_check_task<Nowa_average>(
		Nowa,
		rfd,
		Nowa_1_month_average,
		_1md,
		"Nowa 1 Month Average"
	);

	auto Nowa_3_month_average_task = make_compounded_average_check_task<Nowa_average>(
		Nowa,
		rfd,
		Nowa_3_month_average,
		_3md,
		"Nowa 3 Month Average"
	);

	auto Nowa_6_month_average_task = make_compounded_average_check_task<Nowa_average>(
		Nowa,
		rfd,
		Nowa_6_month_average,
		_6md,
		"Nowa 6 Month Average"
	);

	Nowa_index_task.get();
	Nowa_1_month_average_task.get();
	Nowa_3_month_average_task.get();
	Nowa_6_month_average_task.get();

	return 0;
}
