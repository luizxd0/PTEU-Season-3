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

    inline void WriteWorldToken(char (&field)[65], const char* account, const char* mac, const char* loginDigest)
    {
        WriteDigest(field, Uppercase(account) + ":" + Uppercase(mac) + ":", loginDigest);
    }
}
