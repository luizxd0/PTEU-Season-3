#pragma once
#include "../../shared/LoginDigest.h"

namespace LoginProtocol
{
    // The game connection needs both parts of the same successful login.
    // Never carry a grant over to a new attempt or a second connection.
    class WorldLogin
    {
        char token[65] = {};
        char grant[65] = {};
    public:
        void Reset()
        {
            std::memset(token, 0, sizeof token);
            std::memset(grant, 0, sizeof grant);
        }

        void Begin(const char* account, const char* mac, const char* loginDigest)
        {
            Reset();
            WriteWorldToken(token, account, mac, loginDigest);
        }

        bool Receive(const char (&issued)[65])
        {
            if (!token[0] || grant[0] || std::memchr(issued, 0, sizeof issued) != issued + 64)
                return false;
            std::memcpy(grant, issued, sizeof grant);
            return true;
        }

        bool Take(char (&outToken)[65], char (&outGrant)[65])
        {
            if (!token[0] || !grant[0]) return false;
            std::memcpy(outToken, token, sizeof token);
            std::memcpy(outGrant, grant, sizeof grant);
            Reset();
            return true;
        }
    };
}
