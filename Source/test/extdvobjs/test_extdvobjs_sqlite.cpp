/*
** Copyright (C) 2023 FMSoft <https://www.fmsoft.cn>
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
#include "purc/purc-variant.h"
#include "TestExtDVObj.h"
#include "../helpers.h"
#include <time.h>
#include <string>

TEST(dvobjs, basic)
{
    purc_instance_extra_info info = {};
    int ret = purc_init_ex(PURC_MODULE_EJSON, "cn.fmsoft.hvml.test",
            "dvobjs", &info);
    ASSERT_EQ (ret, PURC_ERROR_OK);

    setenv(PURC_ENVV_DVOBJS_PATH, SOPATH, 1);

    purc_variant_t sqlite = purc_variant_load_dvobj_from_so("SQLITE", "SQLITE");
    ASSERT_NE(sqlite, nullptr);
    ASSERT_EQ(purc_variant_is_object(sqlite), true);

    purc_variant_unref(sqlite);
    purc_cleanup();
}

TEST(dvobjs, hee)
{
    const char *old = getenv("TZ");
    bool had_tz = old != nullptr;
    std::string saved = old ? old : "";
    ASSERT_EQ(setenv("TZ", ":UTC", 1), 0);
    tzset();
    {
        TestExtDVObj tester;
        tester.run_testcases_in_file("sqlite");
    }
    if (had_tz)
        EXPECT_EQ(setenv("TZ", saved.c_str(), 1), 0);
    else
        EXPECT_EQ(unsetenv("TZ"), 0);
    tzset();
}

