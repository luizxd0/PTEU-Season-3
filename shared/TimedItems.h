#pragma once
// Include after packets.h, which has no include guard.

// Premium items that start or extend a timer. The client asks the game server, which grants
// the time only after the login server (the inventory owner) has removed the item.
namespace TimedItems
{
    enum { MaxSeconds = 60 * 60 * 24 * 30 };

    struct Effect
    {
        EItemTimerType type;
        DWORD seconds;
    };

    struct UsePacket : Packet
    {
        int object, character;
        EItemID item;
        int chk1, chk2;
        BOOL removed;
    };

    // ITEMTIMERTYPE_Phoenix stands for a random element, chosen by the server.
    inline Effect Find(int item)
    {
        switch (item)
        {
            case ITEMID_HONEYDAMAGE:          return {ITEMTIMERTYPE_HoneyDamage, ITEMTIMERTIME_1H};
            case ITEMID_HONEYSMART:           return {ITEMTIMERTYPE_HoneySmart, ITEMTIMERTIME_1H};
            case ITEMID_HONEYDEFENSE:         return {ITEMTIMERTYPE_HoneyDefense, ITEMTIMERTIME_1H};
            case ITEMID_HONEYFAST:            return {ITEMTIMERTYPE_HoneyFast, ITEMTIMERTIME_6H};
            case ITEMID_ExpUp1H:              return {ITEMTIMERTYPE_ExpUp, ITEMTIMERTIME_1H};
            case ITEMID_ExpUp12H:             return {ITEMTIMERTYPE_ExpUp, ITEMTIMERTIME_12H};
            case ITEMID_ExpUp24H:             return {ITEMTIMERTYPE_ExpUp, ITEMTIMERTIME_24H};
            case ITEMID_ExpUp48H:             return {ITEMTIMERTYPE_ExpUp, ITEMTIMERTIME_48H};
            case ITEMID_ExpUp72H:             return {ITEMTIMERTYPE_ExpUp, ITEMTIMERTIME_72H};
            case ITEMID_ThirdEye1H:           return {ITEMTIMERTYPE_ThirdEye, ITEMTIMERTIME_1H};
            case ITEMID_ThirdEye12H:          return {ITEMTIMERTYPE_ThirdEye, ITEMTIMERTIME_12H};
            case ITEMID_ThirdEye24H:          return {ITEMTIMERTYPE_ThirdEye, ITEMTIMERTIME_24H};
            case ITEMID_ThirdEye48H:          return {ITEMTIMERTYPE_ThirdEye, ITEMTIMERTIME_48H};
            case ITEMID_ThirdEye72H:          return {ITEMTIMERTYPE_ThirdEye, ITEMTIMERTIME_72H};
            case ITEMID_PetSystem_1H:         return {ITEMTIMERTYPE_PetSystem, ITEMTIMERTIME_1H};
            case ITEMID_PetSystem_24H:        return {ITEMTIMERTYPE_PetSystem, ITEMTIMERTIME_24H};
            case ITEMID_PetSystem_48H:        return {ITEMTIMERTYPE_PetSystem, ITEMTIMERTIME_48H};
            case ITEMID_PetSystem_72H:        return {ITEMTIMERTYPE_PetSystem, ITEMTIMERTIME_72H};
            case ITEMID_MPDown12H:            return {ITEMTIMERTYPE_MPDown, ITEMTIMERTIME_12H};
            case ITEMID_MPDown24H:            return {ITEMTIMERTYPE_MPDown, ITEMTIMERTIME_24H};
            case ITEMID_MPDown48H:            return {ITEMTIMERTYPE_MPDown, ITEMTIMERTIME_48H};
            case ITEMID_MPUp12H:              return {ITEMTIMERTYPE_MPUp, ITEMTIMERTIME_12H};
            case ITEMID_MPUp24H:              return {ITEMTIMERTYPE_MPUp, ITEMTIMERTIME_24H};
            case ITEMID_MPUp48H:              return {ITEMTIMERTYPE_MPUp, ITEMTIMERTIME_48H};
            case ITEMID_SPDown12H:            return {ITEMTIMERTYPE_SPDown, ITEMTIMERTIME_12H};
            case ITEMID_SPDown24H:            return {ITEMTIMERTYPE_SPDown, ITEMTIMERTIME_24H};
            case ITEMID_SPDown48H:            return {ITEMTIMERTYPE_SPDown, ITEMTIMERTIME_48H};
            case ITEMID_HPUp12H:              return {ITEMTIMERTYPE_HPUp, ITEMTIMERTIME_12H};
            case ITEMID_HPUp24H:              return {ITEMTIMERTYPE_HPUp, ITEMTIMERTIME_24H};
            case ITEMID_HPUp48H:              return {ITEMTIMERTYPE_HPUp, ITEMTIMERTIME_48H};
            case ITEMID_AutoPlay12H:          return {ITEMTIMERTYPE_AutoPlay, ITEMTIMERTIME_12H};
            case ITEMID_AutoPlay24H:          return {ITEMTIMERTYPE_AutoPlay, ITEMTIMERTIME_24H};
            case ITEMID_AutoPlay48H:          return {ITEMTIMERTYPE_AutoPlay, ITEMTIMERTIME_48H};
            case ITEMID_GravityStone12H:      return {ITEMTIMERTYPE_WeightStone, ITEMTIMERTIME_12H};
            case ITEMID_GravityStone24H:      return {ITEMTIMERTYPE_WeightStone, ITEMTIMERTIME_24H};
            case ITEMID_GravityStone48H:      return {ITEMTIMERTYPE_WeightStone, ITEMTIMERTIME_48H};
            case ITEMID_GravityStone72H:      return {ITEMTIMERTYPE_WeightStone, ITEMTIMERTIME_72H};
            case ITEMID_SixthSense1H:         return {ITEMTIMERTYPE_SixthSense, ITEMTIMERTIME_1H};
            case ITEMID_IceResistance:        return {ITEMTIMERTYPE_IceResistanceBuff, ITEMTIMERTIME_1H};

            case ITEMID_PhoenixEgg:           return {ITEMTIMERTYPE_Phoenix, ITEMTIMERTIME_72H};
            case ITEMID_PhoenixFire:          return {ITEMTIMERTYPE_PhoenixFire, ITEMTIMERTIME_24H};
            case ITEMID_PhoenixIce:           return {ITEMTIMERTYPE_PhoenixIce, ITEMTIMERTIME_24H};
            case ITEMID_PhoenixHealing:       return {ITEMTIMERTYPE_PhoenixHeal, ITEMTIMERTIME_24H};
            case ITEMID_PhoenixLightning:     return {ITEMTIMERTYPE_PhoenixLightning, ITEMTIMERTIME_24H};
            case ITEMID_PhoenixFireSmall:     return {ITEMTIMERTYPE_PhoenixFireSmall, ITEMTIMERTIME_24H};
            case ITEMID_PhoenixIceSmall:      return {ITEMTIMERTYPE_PhoenixIceSmall, ITEMTIMERTIME_24H};
            case ITEMID_PhoenixHealingSmall:  return {ITEMTIMERTYPE_PhoenixHealingSmall, ITEMTIMERTIME_24H};
            case ITEMID_PhoenixLightningSmall: return {ITEMTIMERTYPE_PhoenixLightningSmall, ITEMTIMERTIME_24H};

            case ITEMID_BigHeadLove:          return {ITEMTIMERTYPE_BigHeadLove, ITEMTIMERTIME_72H};
            case ITEMID_BigHeadSadness:       return {ITEMTIMERTYPE_BigHeadSadness, ITEMTIMERTIME_72H};
            case ITEMID_BigHeadHappyness:     return {ITEMTIMERTYPE_BigHeadHappiness, ITEMTIMERTIME_72H};
            case ITEMID_BigHeadShyness:       return {ITEMTIMERTYPE_BigHeadShyness, ITEMTIMERTIME_72H};
            case ITEMID_BigHeadAngry:         return {ITEMTIMERTYPE_BigHeadAngry, ITEMTIMERTIME_72H};
            case ITEMID_BigHeadSurprised:     return {ITEMTIMERTYPE_BigHeadSurprised, ITEMTIMERTIME_72H};
            case ITEMID_BigHeadSensual:       return {ITEMTIMERTYPE_BigHeadSensual, ITEMTIMERTIME_72H};
            case ITEMID_BigHeadValentine:     return {ITEMTIMERTYPE_BigHeadValentine, ITEMTIMERTIME_24H};
            case ITEMID_CartolaHat:           return {ITEMTIMERTYPE_CartolaHat, ITEMTIMERTIME_12H};
            case ITEMID_WitchHat:             return {ITEMTIMERTYPE_WitchHat, ITEMTIMERTIME_12H};
            case ITEMID_ChristmasGreenHat:    return {ITEMTIMERTYPE_ChristmasGreenHat, ITEMTIMERTIME_12H};
            case ITEMID_ChristmasRedHat:      return {ITEMTIMERTYPE_ChristmasRedHat, ITEMTIMERTIME_12H};
            case ITEMID_SheepHat:             return {ITEMTIMERTYPE_SheepHat, ITEMTIMERTIME_72H};
            case ITEMID_GiraffeHat:           return {ITEMTIMERTYPE_GiraffeHat, ITEMTIMERTIME_72H};
            case ITEMID_SoccerHat:            return {ITEMTIMERTYPE_SoccerHat, ITEMTIMERTIME_72H};
            case ITEMID_SoccerHatSpeed:       return {ITEMTIMERTYPE_SoccerHatSpeed, ITEMTIMERTIME_3H};
            case ITEMID_ChelseaSoccerTimed:   return {ITEMTIMERTYPE_ChelseaSoccer, ITEMTIMERTIME_6H};
            case ITEMID_ManchesterSoccerTimed: return {ITEMTIMERTYPE_ManchesterSoccer, ITEMTIMERTIME_6H};

            case ITEMID_SHPRegen:             return {ITEMTIMERTYPE_SHPRegen, ITEMTIMERTIME_1H};
            case ITEMID_SSPRegen:             return {ITEMTIMERTYPE_SSPRegen, ITEMTIMERTIME_1H};
            case ITEMID_SMPRegen:             return {ITEMTIMERTYPE_SMPRegen, ITEMTIMERTIME_1H};
            case ITEMID_SMPDown:              return {ITEMTIMERTYPE_SMPDown, ITEMTIMERTIME_1H};
            case ITEMID_SSPDown:              return {ITEMTIMERTYPE_SSPDown, ITEMTIMERTIME_1H};
            case ITEMID_SBonusDamage:         return {ITEMTIMERTYPE_SBonusDamage, ITEMTIMERTIME_1H};
            case ITEMID_SBonusAbsorb:         return {ITEMTIMERTYPE_SBonusAbsorb, ITEMTIMERTIME_1H};
            case ITEMID_SMoveSpeed:           return {ITEMTIMERTYPE_SMoveSpeed, ITEMTIMERTIME_1H};
            case ITEMID_SExpBuff:             return {ITEMTIMERTYPE_SExpBuff, ITEMTIMERTIME_1H};
            case ITEMID_SDropBuff:            return {ITEMTIMERTYPE_SDropBuff, ITEMTIMERTIME_1H};
        }
        return {ITEMTIMERTYPE_None, 0};
    }

    // Name of a buff that covers every player online, or null for a personal one.
    inline const char* ServerWideName(int type)
    {
        switch (type)
        {
            case ITEMTIMERTYPE_SHPRegen:     return "HP Regen";
            case ITEMTIMERTYPE_SSPRegen:     return "SP Regen";
            case ITEMTIMERTYPE_SMPRegen:     return "MP Regen";
            case ITEMTIMERTYPE_SMPDown:      return "MP Down";
            case ITEMTIMERTYPE_SSPDown:      return "SP Down";
            case ITEMTIMERTYPE_SBonusDamage: return "Damage";
            case ITEMTIMERTYPE_SBonusAbsorb: return "Absorb";
            case ITEMTIMERTYPE_SMoveSpeed:   return "Move Speed";
            case ITEMTIMERTYPE_SExpBuff:     return "Exp";
            case ITEMTIMERTYPE_SDropBuff:    return "Drop";
        }
        return nullptr;
    }

    // Seconds on the clock after one more item. Remaining time is never lost, even above the limit.
    inline DWORD Extended(DWORD left, DWORD added)
    {
        return max(left, min(left + added, DWORD(MaxSeconds)));
    }
}
