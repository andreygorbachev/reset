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

#include <rate.h>
#include <term.h>
#include <fixings.h>
#include <average.h>
#include <compounded.h>

#include <business_day_convention.h>

#include <business_day.h>
#include <business_days.h>



// from "Technical documentation for the Nowa compounded index Nowai (Nowa index) and compounded Nowa averages" (version 2, May 3, 2021,
// https://www.norges-bank.no/globalassets/upload/markeder/nowa/technical-doc-for--nowa-compounded-index.pdf):
// the interest rate period ends a term after its start (modified following),
// and the observation period is the interest rate period with both ends moved 2 banking days back
//
// unlike reset::average, ymd is the start of the interest rate period (and not its end), as the averages are identified by it:
// several interest rate periods can have the same end (and the same publication date)
[[nodiscard]] inline auto Nowa_average(
	const reset::RateFixings& fix,
	const reset::rate_fixings_detail& rfd,
	const std::chrono::year_month_day& ymd,
	const reset::average_detail& detail
) -> reset::rate
{
	const auto& cal = fix.get_calendar();

	const auto end = fin_calendar::make_business_day(
		reset::advance(ymd, detail.term),
		detail.business_day_convention,
		cal
	);

	constexpr auto observation_shift = gregorian::business_days{ 2 };

	return reset::compounded(
		fix,
		rfd,
		reset::compounded_detail{ .calendar = cal },
		reset::rate_detail{
			.start = gregorian::business_day{ ymd, &cal } - observation_shift,
			.end = gregorian::business_day{ end, &cal } - observation_shift,
			.day_count = rfd.day_count,
			.round = detail.final_round
		}
	);
}
