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

#include <chrono>
#include <utility>

#include <boost/decimal.hpp>

#include <period.h>
#include <weekend.h>
#include <schedule.h>
#include <calendar.h>

#include <actual_360.h>

#include <scaled_value.h>
#include <index.h>
#include <fixings.h>

#include <gtest/gtest.h>

#include "setup.h"

using namespace std;
using namespace std::chrono;
using namespace boost::decimal;
using namespace boost::decimal::literals;
using namespace fin_calendar;
using namespace gregorian;
using namespace gregorian::util;


namespace reset
{

	TEST(index, index_1)
	{
		// from "Statement Regarding Publication of SOFR Averages and a SOFR Index"

		const auto fix = make_SOFR_fixings();

		constexpr auto rfd = rate_fixings_detail{
			.day_count = actual_360<decimal128_t>{}
		};

		constexpr auto id = index_detail{
			.initial_value = 1_dl,
			.initial_date = 2018y / April / 2d,
			.final_round = 8u
		};

//		EXPECT_EQ(Value{ 1.00000000_dl }, index(fix, rfd, 2018y / April / 2d, id));
		EXPECT_EQ(Value{ 1.00005000_dl }, index(fix, rfd, 2018y / April / 3d, id));
		EXPECT_EQ(Value{ 1.00010084_dl }, index(fix, rfd, 2018y / April / 4d, id));
		EXPECT_EQ(Value{ 1.00014917_dl }, index(fix, rfd, 2018y / April / 5d, id));
		EXPECT_EQ(Value{ 1.00019779_dl }, index(fix, rfd, 2018y / April / 6d, id));
//		EXPECT_EQ(Value{ 1.00034365_dl }, index(fix, rfd, 2018y / April / 9d, id));
	}

	TEST(index, index_2)
	{
		// test the step rounding - maybe SONIA?
	}

	TEST(index, index_3)
	{
		// test the factor rounding
	}

	// tests for "brazi" and trunc?

	TEST(index, index_4)
	{
		const auto fix = make_SOFR_fixings();

		// don't allow for an index to be generated before it actually exists
//		EXPECT_THROW(index(fix, 2018y / March / 29d), out_of_range); // the last business day before the SOFR started

		// don't allow for an index to be generated on a non-business day
//		EXPECT_THROW(index(fix, 2018y / April / 7d), out_of_range);
	}


	TEST(index, index_5)
	{
		// asking for an index on a non-business day
		// (for example F-TIIE compounded index in "Formula for non-business days")

		auto c = calendar{
			SaturdaySundayWeekend,
			schedule{
				days_period{ 2023y / April / 5d, 2023y / April / 9d },
				{
					2023y / April / 6d,
					2023y / April / 7d,
					2023y / April / 8d,
					2023y / April / 9d
				}
			}
		};

		auto ts = RateFixings::storage{ days_period{ 2023y / April / 5d, 2023y / April / 9d } };
		ts[2023y / April / 5d] = Percent{ "11.25" }; // correct date?

		const auto fix = fixings{ std::move(ts), std::move(c), 2u };

		constexpr auto rfd = rate_fixings_detail{
			.day_count = actual_360<decimal128_t>{}
		};

		constexpr auto id = index_detail{
			.initial_value = 272254.4115_dl,
			.initial_date = 2023y / April / 5d,
			.step_round = 16u,
			.final_round = 4u
		};

		EXPECT_EQ(Value{ 272254.4115_dl }, index(fix, rfd, 2023y / April / 5d, id));
//		EXPECT_EQ(Value{ 272339.4910_dl }, index(fix, rfd, 2023y / April / 6d, id));
//		EXPECT_EQ(Value{ 272424.5705_dl }, index(fix, rfd, 2023y / April / 7d, id));
//		EXPECT_EQ(Value{ 272509.6500_dl }, index(fix, rfd, 2023y / April / 8d, id));
//		EXPECT_EQ(Value{ 272594.7295_dl }, index(fix, rfd, 2023y / April / 9d, id));
	}

}
