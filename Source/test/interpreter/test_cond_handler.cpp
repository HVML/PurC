/*
** Copyright (C) 2022 FMSoft <https://www.fmsoft.cn>
**
** This file is a part of PurC (short for Purring Cat), an HVML interpreter.
**
** This program is free software: you can redistribute it and/or modify
** it under the terms of the GNU Lesser General Public License as published by
** the Free Software Foundation, either version 3 of the License, or
** (at your option) any later version.
**
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU Lesser General Public License for more details.
**
** You should have received a copy of the GNU Lesser General Public License
** along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/


#include "purc/purc.h"
#include "../helpers.h"
#include <gtest/gtest.h>

namespace {
int handler(purc_cond_k, void *, void *) { return 0; }
}

TEST(condition_handler, no_instance)
{
    EXPECT_EQ(purc_get_cond_handler(), (purc_cond_handler)PURC_INVPTR);
    EXPECT_EQ(purc_get_last_error(), PURC_ERROR_NO_INSTANCE);
    EXPECT_EQ(purc_set_cond_handler(handler), (purc_cond_handler)PURC_INVPTR);
    EXPECT_EQ(purc_get_last_error(), PURC_ERROR_NO_INSTANCE);
}

TEST(condition_handler, without_interpreter)
{
    PurCInstance instance(static_cast<unsigned>(PURC_MODULE_VARIANT));
    ASSERT_TRUE(instance);
    EXPECT_EQ(purc_get_cond_handler(), (purc_cond_handler)PURC_INVPTR);
    EXPECT_EQ(purc_get_last_error(), PURC_ERROR_NOT_SUPPORTED);
    EXPECT_EQ(purc_set_cond_handler(handler), (purc_cond_handler)PURC_INVPTR);
    EXPECT_EQ(purc_get_last_error(), PURC_ERROR_NOT_SUPPORTED);
}

TEST(condition_handler, replace_and_clear)
{
    PurCInstance instance(static_cast<unsigned>(PURC_MODULE_HVML & ~PURC_HAVE_FETCHER));
    ASSERT_TRUE(instance);
    auto initial = purc_get_cond_handler();
    ASSERT_NE(initial, (purc_cond_handler)PURC_INVPTR);
    EXPECT_EQ(purc_set_cond_handler(handler), initial);
    EXPECT_EQ(purc_get_cond_handler(), handler);
    EXPECT_EQ(purc_set_cond_handler(nullptr), handler);
    EXPECT_EQ(purc_get_cond_handler(), nullptr);
    EXPECT_EQ(purc_set_cond_handler(initial), nullptr);
    EXPECT_EQ(purc_get_cond_handler(), initial);
}
