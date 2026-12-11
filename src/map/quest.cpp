#include "quest.hpp"
//    quest.cpp - Quest Log.
//
//    Copyright © 2015 Ed Pasek <pasekei@gmail.com>
//
//    This file is part of The Mana World (Athena server)
//
//    This program is free software: you can redistribute it and/or modify
//    it under the terms of the GNU General Public License as published by
//    the Free Software Foundation, either version 3 of the License, or
//    (at your option) any later version.
//
//    This program is distributed in the hope that it will be useful,
//    but WITHOUT ANY WARRANTY; without even the implied warranty of
//    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//    GNU General Public License for more details.
//
//    You should have received a copy of the GNU General Public License
//    along with this program.  If not, see <http://www.gnu.org/licenses/>.

#include <cassert>
#include <set>

#include "../strings/astring.hpp"
#include "../strings/zstring.hpp"
#include "../strings/xstring.hpp"

#include "../generic/db.hpp"

#include "../io/cxxstdio.hpp"
#include "../io/extract.hpp"
#include "../io/line.hpp"

#include "../mmo/config_parse.hpp"
#include "../mmo/extract_enums.hpp"

#include "../ast/quest.hpp"

#include "../poison.hpp"
#include "globals.hpp"
#include "script-parse.hpp"

namespace tmwa
{
namespace map
{
int quest_data::get(int packed) const
{
    const int shift = quest_shift * quest_mask;
    const int mask = ((1 << quest_mask) - 1) << shift;
    return (packed & mask) >> shift;
}

int quest_data::set(int packed, int value) const
{
    const int shift = quest_shift * quest_mask;
    const int max_value = (1 << quest_mask) - 1;
    assert(max_value >= value);
    return (packed & ~(max_value << shift)) | (value << shift);
}

Option<Borrowed<quest_data>> questdb_searchname(VarName name)
{
    return quest_db.search(name);
}

bool quest_readdb(ZString filename)
{
    io::LineCharReader in(filename);

    if (!in.is_open())
    {
        PRINTF("can't read %s\n"_fmt, filename);
        return false;
    }

    std::set<QuestId> public_ids;
    for (const auto& pair : quest_db)
    {
        if (pair.second.questid)
            public_ids.insert(pair.second.questid);
    }

    int ln = 0;

    while (true)
    {
        auto res = TRY_UNWRAP(ast::quest::parse_quest(in),
                {
                    PRINTF("read %s done (count=%d)\n"_fmt, filename, ln);
                    return true;
                });
        if (res.get_failure())
            PRINTF("%s\n"_fmt, res.get_failure());
        ast::quest::QuestOrComment ioc = TRY_UNWRAP(std::move(res.get_success()), return false);

        MATCH_BEGIN (ioc)
        {
            MATCH_CASE (const ast::quest::Comment&, c)
            {
                (void)c;
            }
            MATCH_CASE (const ast::quest::Quest&, quest)
            {
                ln++;

                quest_data qdv {};
                qdv.questid = quest.questid.data;
                qdv.quest_vr = quest.quest_vr.data;
                qdv.quest_shift = quest.quest_shift.data;
                qdv.quest_mask = quest.quest_mask.data;

                VarName name = quest.quest_var.data;
                if (quest_db.search(name).is_some())
                {
                    PRINTF("%s: duplicate quest CommonVar %s\n"_fmt, filename, name);
                    return false;
                }
                if (qdv.questid && !public_ids.insert(qdv.questid).second)
                {
                    PRINTF("%s: duplicate public quest ID %u\n"_fmt, filename, unwrap<QuestId>(qdv.questid));
                    return false;
                }
                quest_db.insert(name, std::move(qdv));
            }
        }
        MATCH_END ();
    }
}
} // namespace map
} // namespace tmwa
