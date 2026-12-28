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
#include <string>
#include <future>
#if defined(__cpp_lib_syncstream) && __cpp_lib_syncstream >= 201803L
#include <syncstream>
#else
#include <mutex>
#endif
#include <ios>
#include <iomanip>
#include <iostream>
#include <cassert>
#include <utility>
#include <algorithm>
#include <ranges>

#include <fixings.h>
#include <index.h>
#include <average.h>

#include <business_day.h>
#include <business_days.h>



#if !(defined(__cpp_lib_syncstream) && __cpp_lib_syncstream >= 201803L)
inline auto _cout_mutex = std::mutex{};
#endif


[[nodiscard]] inline auto make_compounded_index_from_start_check_task(
	const reset::RateFixings& rfr,
	const reset::rate_fixings_detail& rfr_detail,
	const reset::IndexFixings& indx,
	const reset::index_detail& indx_detail,
	std::string indx_label
)
{
	return std::async(std::launch::async, [&rfr, &rfr_detail, &indx, &indx_detail, label = std::move(indx_label)]() {
		const auto& cal = rfr.get_calendar(); // we can assert that indx and rfr have the same calendar
		const auto dates = cal.make_business_days_schedule(indx.get_time_series().get_period());
		for (const auto& dt : dates.get_dates())
		{
			const auto& observed = indx[dt];
			assert(observed);

			const auto calculated = reset::index(rfr, rfr_detail, dt, indx_detail);

			if (*observed != calculated)
			{
#if defined(__cpp_lib_syncstream) && __cpp_lib_syncstream >= 201803L
				auto scout = std::osyncstream{ std::cout };
#else
				const auto lock = std::scoped_lock{ _cout_mutex };
				auto& scout = std::cout;
#endif
				scout
					<< std::fixed
					<< std::setprecision(indx.get_decimal_places())
					<< "For "
					<< dt
					<< " "
					<< label
					<< " is "
					<< observed->get_value()
					<< " and the same computed value is "
					<< calculated.get_value()
					<< std::endl;
			}
		}
	});
}


[[nodiscard]] inline auto make_compounded_index_from_previous_business_day_check_task(
	const reset::RateFixings& rfr,
	const reset::rate_fixings_detail& rfr_detail,
	const reset::IndexFixings& indx,
	const reset::index_detail& indx_detail,
	std::string indx_label
)
{
	return std::async(std::launch::async, [&rfr, &rfr_detail, &indx, &indx_detail, label = std::move(indx_label)]() {
		const auto& cal = rfr.get_calendar(); // we can assert that indx and rfr have the same calendar
		const auto dates = cal.make_business_days_schedule(indx.get_time_series().get_period());
#if defined(__cpp_lib_ranges_zip) && __cpp_lib_ranges_zip >= 202110L
		for (const auto& [prev_dt, dt] : dates.get_dates() | std::views::pairwise)
#else
		for (const auto& [prev_dt, dt] : std::views::zip(dates.get_dates(), dates.get_dates() | std::views::drop(1)))
#endif
		{
			const auto& observed = indx[dt];
			assert(observed);

			// build a new index_detail that uses the current date as the initial date
			// and the observed compounded index value as the initial value
			auto local_indx_detail = indx_detail;
			local_indx_detail.initial_date = prev_dt;
			local_indx_detail.initial_value = indx[prev_dt]->get_value();

			const auto calculated = reset::index(rfr, rfr_detail, dt, local_indx_detail);

			if (*observed != calculated)
			{
#if defined(__cpp_lib_syncstream) && __cpp_lib_syncstream >= 201803L
				auto scout = std::osyncstream{ std::cout };
#else
				const auto lock = std::scoped_lock{ _cout_mutex };
				auto& scout = std::cout;
#endif
				scout
					<< std::fixed
					<< std::setprecision(indx.get_decimal_places())
					<< "For "
					<< dt
					<< " "
					<< label
					<< " is "
					<< observed->get_value()
					<< " and the same computed value is "
					<< calculated.get_value()
					<< std::endl;
			}
		}
	});
}


template<auto Average = reset::average, int ShiftDays = 0> // Average is a callable used to compute the compounded average rate; ShiftDays is days to shift business days
[[nodiscard]] auto make_compounded_average_check_task(
	const reset::RateFixings& rfr,
	const reset::rate_fixings_detail& rfr_detail,
	const reset::RateFixings& avg, // might need a better name, as it is compounded average fixings, not a simple average
	const reset::average_detail& avg_detail,
	std::string avg_label
)
{
	return std::async(std::launch::async, [&rfr, &rfr_detail, &avg, &avg_detail, label = std::move(avg_label)]() {
		const auto& cal = rfr.get_calendar(); // we can assert that avg and rfr have the same calendar
		const auto dates = cal.make_business_days_schedule(avg.get_time_series().get_period());
		for (const auto& dt : dates.get_dates())
		{
			const auto& observed = avg[dt];
			assert(observed);

			const std::chrono::year_month_day dt_shifted = gregorian::business_day{ dt, &cal } + gregorian::business_days{ ShiftDays }; // other indices might have a different convention for RRF date vs avg date
			const auto calculated = Average(rfr, rfr_detail, dt_shifted, avg_detail).percent;

			if (*observed != calculated)
			{
#if defined(__cpp_lib_syncstream) && __cpp_lib_syncstream >= 201803L
				auto scout = std::osyncstream{ std::cout };
#else
				const auto lock = std::scoped_lock{ _cout_mutex };
				auto& scout = std::cout;
#endif
				scout
					<< std::fixed
					<< std::setprecision(avg.get_decimal_places())
					<< "For "
					<< dt_shifted
					<< " "
					<< label
					<< " is "
					<< observed->get_value()
					<< " and the same computed value is "
					<< calculated.get_value()
					<< std::endl;
			}
		}
	});
}
