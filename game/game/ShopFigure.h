#pragma once
#include "../../shared/Market.h"
#include <vector>

// The characters that stand at the personal shops. They only exist on the screen: nobody can attack or trade
// with them. They are seen while the owner is offline: an owner in the game stands there in person.
namespace ShopFigure
{
    Market::Look Own();             // How this character looks now
    void Draw(const std::vector<Market::ShopRow>& shops, int selected); // With the characters. Selected gets an outline
    void DrawShadows();
    bool Find(int shop, RECT& body, int& height);   // Where the figure was drawn, and its height in the world
    void Clear();

    // Puts the own character at a place in a town. Without a height it stands on the ground.
    void Stand(int map, int x, int y, int z, int angle);
}
