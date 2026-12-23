#pragma once
#include "../../shared/AutoPlayTime.h"

namespace AutoPlay
{
    // Count down locally between replies. Only a current Hunt reply grants play.
    struct Allowance
    {
        using Time = AutoPlayTimePacket;
        unsigned sequence = 0, sent = 0, sampled = 0;
        int balance = Time::Unavailable, reset = 0, mode = Time::Query;
        bool granted = false, pending = false;

        int Remaining(unsigned now) const
        {
            if (!granted || balance <= 0) return balance;
            return now - sampled >= unsigned(balance) ? 0 : balance - int(now - sampled);
        }

        bool Active(unsigned now) const
        {
            return granted && now - sampled < Time::LeaseMs && Remaining(now) != 0;
        }

        Time Request(int action, unsigned now, unsigned serial)
        {
            if (action != Time::Hunt)
            {
                balance = Remaining(now);
                granted = false;
            }
            Time packet;
            packet.mode = mode = action;
            packet.sequence = sequence = serial;
            sent = now;
            pending = true;
            return packet;
        }

        bool Receive(const Time& reply, unsigned now)
        {
            if (!pending || !reply.Valid() || sequence != reply.sequence || reply.mode != mode)
                return false;
            pending = false;
            sampled = sent;
            reset = reply.reset;
            balance = (reply.remaining >= Time::Busy && reply.remaining <= Time::DailyMs &&
                       reset > 0 && reset <= 86400000 && now - sent < Time::LeaseMs)
                       ? reply.remaining : Time::Unavailable;
            granted = mode == Time::Hunt && (balance > 0 || balance == Time::Unlimited);
            return true;
        }

        bool RefreshIdle(unsigned now) const
        {
            if (pending) return now - sent >= Time::LeaseMs;
            return !sequence || (reset > 0 && now - sampled >= unsigned(reset)) ||
                   now - sent >= (balance < Time::Unlimited ? 10000u : 60000u);
        }
    };
}
