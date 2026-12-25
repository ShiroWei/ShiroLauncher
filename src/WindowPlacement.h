#pragma once

#include <windows.h>
#include <algorithm>
#include <cstdlib>

struct LauncherPlacement
{
    static constexpr int Default = -2;
    static constexpr int Free = -1;
    static constexpr int DefaultWidth = 640;
    static constexpr int MinWidth = 360;
    static constexpr int MaxWidth = 1200;

    int anchor = Default;
    POINT origin{};
    int width = DefaultWidth;
};

inline RECT PlaceLauncher(const RECT& work, SIZE size, int barHeight, int gap, const LauncherPlacement& placement)
{
    const LONG right = work.right - size.cx;
    const LONG bottom = work.bottom - size.cy;
    const LONG minX = work.left + std::min<LONG>(gap, (right - work.left) / 2);
    const LONG maxX = right - (minX - work.left);
    const LONG minY = work.top + std::min<LONG>(gap, (bottom - work.top) / 2);
    const LONG maxY = bottom - (minY - work.top);
    LONG x = (work.left + right) / 2;
    LONG y = work.top + (work.bottom - work.top - barHeight) / 4;
    if (placement.anchor >= 0)
    {
        const LONG columns[]{ minX, x, maxX };
        const LONG rows[]{ minY, work.top + (work.bottom - work.top - barHeight) / 2, maxY };
        x = columns[placement.anchor % 3];
        y = rows[placement.anchor / 3];
    }
    else if (placement.anchor == LauncherPlacement::Free)
    {
        x = placement.origin.x;
        y = placement.origin.y;
    }
    x = std::clamp(x, work.left, right);
    y = std::clamp(y, work.top, bottom);
    return { x, y, x + size.cx, y + size.cy };
}

inline int NearestLauncherAnchor(const RECT& work, const RECT& proposed, int barHeight, int gap, int range)
{
    int best = LauncherPlacement::Free;
    int distance = 2 * range + 1;
    const SIZE size{ std::min(work.right - work.left, proposed.right - proposed.left),
        std::min(work.bottom - work.top, proposed.bottom - proposed.top) };
    for (int anchor = 0; anchor < 9; ++anchor)
    {
        const auto target = PlaceLauncher(work, size, barHeight, gap, { anchor });
        const int dx = std::abs(proposed.left - target.left);
        const int dy = std::abs(proposed.top - target.top);
        if (dx <= range && dy <= range && dx + dy < distance)
        {
            best = anchor;
            distance = dx + dy;
        }
    }
    return best;
}

LauncherPlacement LoadLauncherPlacement();
void SaveLauncherPlacement(const LauncherPlacement& placement);
