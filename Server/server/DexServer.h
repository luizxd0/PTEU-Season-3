#pragma once
#include "../../shared/Dex.h"

namespace Dex
{
    void Handle(User* user, const Request& request);
    void Tick();                 // Every second
    void Killed(User* killer, UnitData* unit);
    void Disconnect(User* user);
}
