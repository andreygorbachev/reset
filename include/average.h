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

#pragma once

#include <chrono>
#include <ranges>
#include <utility>
#include <vector>

#include <boost/decimal.hpp>

#include <period.h>

#include <calendar.h>

#include <business_day_convention.h>
#include <no_adjustment.h>
#include <day_count.h>

#include "rate.h"
#include "fixings.h"
#include "term.h"
#include "reset_math.h"


namespace reset
{

	struct average_detail // should it be called metadata?
	{
		reset::term term{}; // for 30 day average, do we want it to be days{ 30 } or days{ -30 }?
		fin_calendar::business_day_convention business_day_convention = fin_calendar::no_adjustment{};
		unsigned int final_round; // should rounding and truncation be int?
	};


	void average_step_(
		boost::decimal::decimal128_t &a,
		const std::chrono::year_month_day& start,
		const std::chrono::year_month_day& end,
		const RateFixings& fix,
		const rate_fixings_detail& rfd
	);


	// maybe this needs a better name? (like compounded average)
	[[nodiscard]] inline auto average(
		const RateFixings& fix,
		const rate_fixings_detail& rfd,
		const std::chrono::year_month_day& ymd,
		const average_detail& detail = average_detail{} // does it need a default?
	) -> rate
	{
		using namespace boost::decimal::literals;

		// do we handle the case where detail.term is empty?

		// implement in terms of compounded?

		const auto average_start = fin_calendar::make_business_day(
			retreat(ymd, detail.term),
			detail.business_day_convention,
			fix.get_calendar()
		);
		const auto average_end = ymd; // I think we assume that ymd is a good business day - should we check for that?

		const auto& c = fix.get_calendar();
		const auto schedule = c.make_business_days_schedule(
			gregorian::util::days_period{ average_start, average_end }
		); // is this a wrong data structure?
		// assert that it is not empty?

		auto dates = schedule.get_dates(); // we might consider something not making a copy as most use cases would not need to insert
		// assert that dates are not empty (and ordered?)
		if (*dates.cbegin() != average_start)
			dates.insert(dates.begin(), average_start);

		auto val = 1_dl;

#if defined(__cpp_lib_ranges_zip) && __cpp_lib_ranges_zip >= 202110L
		for (const auto& [start, end] : dates | std::views::pairwise)
#else
		for (const auto& [start, end] : std::views::zip(dates, dates | std::views::drop(1)))
#endif
			average_step_(val, start, end, fix, rfd);

		const auto year_fraction = fin_calendar::fraction(schedule.get_period(), rfd.day_count);

		auto rate = (val - 1_dl) / year_fraction;

		rate = round_dp(rate, detail.final_round);

		return {
			std::move(rate),
			rate_detail{
				.start = average_start,
				.end = average_end,
				.day_count = rfd.day_count, // or should the average has its own day count? (is there a way to default it to underlying daily rate day count?)
				.round = detail.final_round
			}
		};
	}


	inline void average_step_( // should it be the same as index_step_ in index.h?
		boost::decimal::decimal128_t& val, // should it take and return a value? (no in/out parameter)
		const std::chrono::year_month_day& start,
		const std::chrono::year_month_day& end,
		const RateFixings& fix,
		const rate_fixings_detail& rfd
	)
	{
		using namespace boost::decimal::literals;

		const auto& fixing = fix.with_fallback(start); // or we can create special average_step_ for the first step when average starts on a non business day (and we need to use the previous reset)
		const auto rate = static_cast<boost::decimal::decimal128_t>(fixing);

		const auto year_fraction = fin_calendar::fraction(start, end, rfd.day_count);

		val *= 1_dl + rate * year_fraction; // should these have some kind of units?
	}

}
