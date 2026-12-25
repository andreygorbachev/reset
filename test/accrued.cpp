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
#include <cmath>

#include <fin_calendar/static_data.h>

#include <day_count.h>
#include <actual_365_fixed.h>
#include <calculation_252.h>

#include <accrued.h>

#include <boost/decimal.hpp>

#include <gtest/gtest.h>

using namespace std;
using namespace std::chrono;
using namespace boost::decimal;
using namespace boost::decimal::literals;
using namespace fin_calendar;
using namespace gregorian;


namespace reset
{

	TEST(simple_annualized, interest)
	{
		const auto r = simple_annualized{ 6.0 };

		const auto i = r.interest(
			year_month_day{ 2025y / January / 1d },
			year_month_day{ 2025y / January / 31d },
			actual_365_fixed{}
		);

		const auto expected = 6.0 / 100.0 * 30.0 / 365.0;
		EXPECT_EQ(expected, i);
	}

	TEST(compound_annualized, interest)
	{
		const auto& c = fin_calendar::static_data::locate_calendar("BRBD", 2025y / January / 1d);

		const auto r = compound_annualized{ 6.0 };

		const auto i = r.interest(
			year_month_day{ 2025y / January / 1d },
			year_month_day{ 2025y / January / 31d },
			calculation_252{ c }
		);

		const auto expected = pow(1.0 + 6.0 / 100.0, 21.0 / 252.0) - 1.0; // we have 21 business days in that period
		EXPECT_EQ(expected, i);
	}

	TEST(accrued, accrued)
	{
		const auto& c = fin_calendar::static_data::locate_calendar("BRBD", 2023y / January / 1d);

		const auto a1 = accrued<decimal128_t>{ simple_annualized{ 5_dl } };
		const auto dc1 = actual_365_fixed<decimal128_t>{};
		const auto i1 = interest(
			year_month_day{ 2023y / January / 1d },
			year_month_day{ 2023y / January / 2d },
			day_count<decimal128_t>{ dc1 },
			a1
		);

		const auto a2 = accrued<decimal128_t>{ compound_annualized{ 5_dl } };
		const auto dc2 = calculation_252<decimal128_t>{ c };
		const auto i2 = interest(
			year_month_day{ 2023y / January / 1d },
			year_month_day{ 2023y / January / 2d },
			day_count<decimal128_t>{ dc2 },
			a2
		);
	}

}
