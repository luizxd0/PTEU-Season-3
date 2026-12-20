#pragma once
namespace Tier4Trial {
    bool surrender(User* player, const unsigned* command);
    void killed(User* player, UnitData* monster, int killer);
}
