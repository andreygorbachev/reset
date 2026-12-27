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

#include <scaled_value.h>
#include <fixings.h>

#include <time_series.h>
#include <period.h>
#include <weekend.h>
#include <schedule.h>
#include <calendar.h>

#include <gtest/gtest.h>

#include <chrono>
#include <optional>
#include <stdexcept>
#include <utility>


using namespace gregorian;
using namespace gregorian::util;

using namespace std;
using namespace std::chrono;


namespace reset
{

	TEST(fixings, constructor)
	{
		auto ts = time_series<optional<Percent>>{
			days_period{ 2023y / January / 1d, 2023y / January / 1d }
		};

		auto c = calendar{
			SaturdaySundayWeekend,
			schedule{
				ts.get_period(),
				{ 2023y / January / 1d }
			}
		};

		const auto fix = fixings{ std::move(ts), std::move(c), 4u };

		const auto expected1 = time_series<optional<Percent>>{
			days_period{ 2023y / January / 1d, 2023y / January / 1d }
		};
		const auto expected2 = calendar{
			SaturdaySundayWeekend,
			schedule{
				ts.get_period(),
				{ 2023y / January / 1d }
			}
		};

		EXPECT_EQ(expected1, fix.get_time_series());
		EXPECT_EQ(expected2, fix.get_calendar());
	}

	// should test the case where ts starts before the start of calendar, ends after the end of calendar etc.

	TEST(fixings, operator_square_brackets)
	{
		auto ts = time_series<optional<Percent>>{ days_period{ 2023y / January / 1d, 2023y / January / 3d } };
		ts[2023y / January / 3d] = Percent{ "3.4269" };

		auto c = calendar{ SaturdaySundayWeekend, schedule{ ts.get_period(), { 2023y / January / 2d } } };

		const auto fix = fixings{ std::move(ts), std::move(c), 4u };

		EXPECT_TRUE(fix[2023y / January / 3d]);
		EXPECT_EQ(Percent{ "3.4269" }, *fix[2023y / January / 3d]);

		EXPECT_THROW(static_cast<void>(fix[2022y / December / 31d]), out_of_range);
		EXPECT_THROW(static_cast<void>(fix[2023y / January / 4d]), out_of_range);
	}

	TEST(fixings, needs_fallback)
	{
		auto ts = time_series<optional<Percent>>{ days_period{ 2026y / April / 2d, 2026y / April / 5d } };
		ts[2026y / April / 2d] = Percent{ "3.4" };
		// fallback on the 3rd of April
//		ts[2026y / April / 4d] = Percent{ "3.4" }; // missplaced fixing on Saturday (should not be there)
		// no Sunday fixing

		auto c = calendar{ SaturdaySundayWeekend, schedule{ ts.get_period(), { 2026y / April / 3d } } };

		const auto fix = fixings{ std::move(ts), std::move(c), 2u };

		EXPECT_FALSE(fix.needs_fallback(2026y / April / 2d)); // fixing is available, so no need for a fallback
		EXPECT_TRUE(fix.needs_fallback(2026y / April / 3d)); // fixing is not available (but expected), so fallback is needed
//		EXPECT_FALSE(fix.needs_fallback(2026y / April / 4d)); // fixing is available (but not expected), so no need for a fallback
//		EXPECT_FALSE(fix.needs_fallback(2026y / April / 5d)); // fixing is not available (but is not expected), so no need for a fallback

		// test outside calendar
	}

	TEST(fixings, with_fallback_1)
	{
		auto ts = time_series<optional<Percent>>{ days_period{ 2023y / January / 1d, 2023y / January / 3d } };
		ts[2023y / January / 3d] = Percent{ "3.4269" };

		auto c = calendar{ SaturdaySundayWeekend, schedule{ ts.get_period(), { 2023y / January / 2d } } };

		const auto fix = fixings{ std::move(ts), std::move(c), 4u };

		EXPECT_EQ(Percent{ "3.4269" }, fix.with_fallback(2023y / January / 3d));
	}

	TEST(fixings, with_fallback_2)
	{
		// test actual move when we ask for a non-business day (do we need to distinguish between non-business day and missing reset?)

		// Thu 4/2 has a fixing; Fri 4/3 is a holiday; Sat 4/4 and Sun 4/5 are weekend.
		// So asking with_fallback for any of Fri/Sat/Sun should walk back over more
		// than one non-business day and land on Thursday's published fixing.
		auto ts = time_series<optional<Percent>>{ days_period{ 2026y / April / 2d, 2026y / April / 5d } };
		ts[2026y / April / 2d] = Percent{ "3.4" };
		// Fri 4/3 (holiday), Sat 4/4, Sun 4/5 all left empty (non-business, no fixing)

		auto c = calendar{ SaturdaySundayWeekend, schedule{ ts.get_period(), { 2026y / April / 3d } } };

		const auto fix = fixings{ std::move(ts), std::move(c), 2u };

		EXPECT_EQ(Percent{ "3.4" }, fix.with_fallback(2026y / April / 3d)); // holiday, 1 day back
		EXPECT_EQ(Percent{ "3.4" }, fix.with_fallback(2026y / April / 4d)); // Saturday, 2 days back
		EXPECT_EQ(Percent{ "3.4" }, fix.with_fallback(2026y / April / 5d)); // Sunday, 3 days back
	}

	TEST(fixings, with_fallback_3)
	{
		// test move before the start of fixings (is that possible?)

		// Asking for a fallback before the very first date we have any fixing (or
		// calendar knowledge) for at all - there is nothing to fall back to, so this
		// should throw rather than recurse indefinitely.
		auto ts = time_series<optional<Percent>>{ days_period{ 2026y / April / 2d, 2026y / April / 3d } };
		ts[2026y / April / 2d] = Percent{ "3.4" };
		ts[2026y / April / 3d] = Percent{ "3.5" };

		auto c = calendar{ SaturdaySundayWeekend, schedule{ ts.get_period(), {} } };

		const auto fix = fixings{ std::move(ts), std::move(c), 2u };

		EXPECT_THROW(static_cast<void>(fix.with_fallback(2026y / April / 1d)), out_of_range);
	}
/*
	TEST(fixings, last_reset_year_month_day)
	{
		auto ts = time_series<optional<Percent>>{ days_period{ 2023y / January / 1d, 2023y / June / 5d } };
		ts[2023y / January / 3d] = Percent{ "3.4269" };

		auto c = calendar{ SaturdaySundayWeekend, schedule{ ts.get_period(), {} } };

		const auto fix = fixings{ std::move(ts), std::move(c), 4u };

		EXPECT_EQ(2023y / January / 3d, fix.last_reset_year_month_day());
	}
*/
}
