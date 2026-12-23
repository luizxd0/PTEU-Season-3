#pragma once

#include <cstring>
#include <string>
#include "picosha2.h"

namespace LoginProtocol
{
    inline std::string Uppercase(std::string text)
    {
        for (char& c : text)
            if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        return text;
    }

    inline void WriteDigest(char (&field)[65], const std::string& prefix, const char* value)
    {
        picosha2::hash256_one_by_one hash;
        hash.process(prefix.begin(), prefix.end());
        hash.process(value, value + std::strlen(value));
        hash.finish();

        picosha2::byte_t digest[picosha2::k_digest_size];
        hash.get_hash_bytes(digest, digest + sizeof digest);
        constexpr char hex[] = "0123456789ABCDEF";
        for (size_t i = 0; i < sizeof digest; ++i)
        {
            field[2 * i] = hex[digest[i] >> 4];
            field[2 * i + 1] = hex[digest[i] & 15];
        }
        field[64] = '\0';
    }

    // Keep the original spelling in the login packet's account field.
    inline void WritePassword(char (&field)[65], const char* account, const char* password)
    {
        WriteDigest(field, Uppercase(account) + ":", password);
    }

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
            WriteDigest(token, Uppercase(account) + ":" + Uppercase(mac) + ":", loginDigest);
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
