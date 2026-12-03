#pragma once
#include "BandEngine.h"

namespace verge {
using ActiveEdges = std::array<bool, 3>;

inline ActiveEdges ensureTwoBands(ActiveEdges active)
{
    if (!active[0] && !active[1] && !active[2])
        active[0] = true;
    return active;
}

struct DisplayBand
{
    int slot = 0;
    int lower = -1;
    int upper = -1;
};

struct BandLayout
{
    std::array<DisplayBand, 4> bands{};
    int count = 1;

    BandLayout(BandEdges edges, ActiveEdges active)
    {
        orderEdges(edges);
        active = ensureTwoBands(active);
        for (auto edge : edges)
        {
            if (!active[edge.slot])
                continue;
            bands[count - 1].upper = edge.slot;
            bands[count++] = {edge.slot + 1, edge.slot, -1};
        }
    }

    int indexForSlot(int slot) const
    {
        for (int i = 0; i < count; ++i)
            if (bands[i].slot == slot)
                return i;
        return -1;
    }

    int edgeToDelete(int slot) const
    {
        const int index = indexForSlot(slot);
        if (count <= 2 || index < 0)
            return -1;
        return index == 0 ? bands[0].upper : bands[index].lower;
    }
};
}
