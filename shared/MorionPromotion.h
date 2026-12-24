#pragma once

// The quest objective is the finished item. Ingredients are spent at Moriph,
// so they must never be required a second time for the NPC hand-in.
namespace MorionPromotion
{
    struct Recipe
    {
        EQuestID introduction, delivery;
        int npc, monster;
        EItemID ingredient, product;
        int amount;
        const char* ingredientName;
        const char* handIn;
        const char* directions;
    };

    constexpr int Raymon = 87;
    constexpr EQuestID Promotion = QUESTID_Rankup_2_Morion_4;
    constexpr Recipe Recipes[] = {
        { QUESTID_Rankup_2_Morion_2, QUESTID_Rankup_2_Morion_3, 71, QUESTMONSTERID_BeeDog,
          ITEMID_QuestHoneyQuest, ITEMID_QuestRoyalJelly, 9, "Honey", "Bring the Royal Jelly to Molly.",
          "Visit Molly for the Empty Bottle. Use exactly 9 Honey at Arcane Moriph." },
        { QUESTID_Rankup_2_Defrain, QUESTID_Rankup_2_HairSpray, 74, QUESTMONSTERID_DevilishTree,
          ITEMID_QuestOil, ITEMID_QuestHairGrowthSpray, 7, "Oil", "Bring the Hair Growth Spray to Defrain.",
          "Visit Blacksmith Defrain for the Empty Bottle. Use exactly 7 Oil at Arcane Moriph." }
    };

    inline bool IsStep(int id)
    {
        return id >= QUESTID_Rankup_2_Morion_2 && id <= QUESTID_Rankup_2_HairSpray;
    }

    inline const Recipe* Delivery(int id)
    {
        for (const auto& recipe : Recipes)
            if (recipe.delivery == id) return &recipe;
        return nullptr;
    }

    inline bool Matches(const Recipe& recipe, const PacketAgingItem& request)
    {
        if (request.StoneItemCode) return false;
        int count = 0;
        for (int i = 0; i < 12; ++i)
        {
            if (!request.SheltomCode[i]) continue;
            if (request.SheltomCode[i] != recipe.ingredient) return false;
            for (int j = 0; j < i; ++j)
                if (request.SheltomCode[j] && request.Head[j] == request.Head[i] &&
                    request.CheckSum[j] == request.CheckSum[i]) return false;
            ++count;
        }
        return count == recipe.amount;
    }

    constexpr int Retry = -5022;
}
