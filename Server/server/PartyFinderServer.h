#pragma once
#include "../../shared/PartyFinder.h"

namespace PartyFinder
{
    void Handle(User* user, const Request& request);
    bool IsRecruiting(User* user);
    int WantedMode(User* user); // Party mode the host chose in the listing
    void Disconnect(User* user);
}
