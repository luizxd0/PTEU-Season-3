#pragma once
#include "../../shared/PartyFinder.h"

namespace PartyFinder
{
    void Handle(User* user, const Request& request);
    bool IsRecruiting(User* user);
    void Disconnect(User* user);
}
