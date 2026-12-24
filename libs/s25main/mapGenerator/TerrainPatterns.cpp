// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenerator/TerrainPatterns.h"
#include "gameData/MilitaryConsts.h"
#include "mapGenerator/Algorithms.h"
#include "mapGenerator/StartRegions.h"
#include "mapGenerator/Map.h"
#include "mapGenerator/MapSettings.h"
#include "mapGenerator/RandomUtility.h"
#include "mapGenerator/TextureHelper.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace rttr::mapGenerator {
namespace {
constexpr double tau = 6.283185307179586;

// Periodic, smooth value noise. Each octave wraps at both map edges.
class Noise
{
    const unsigned width, height;
    std::vector<double> samples;

public:
    Noise(RandomUtility& rnd, unsigned width, unsigned height) : width(width), height(height), samples(width * height)
    {
        for(auto& value : samples)
            value = rnd.randomDouble(0, 2) - 1.;
    }

    double operator()(double x, double y) const
    {
        const double col = (x - std::floor(x)) * width;
        const double row = (y - std::floor(y)) * height;
        const unsigned i = static_cast<unsigned>(col), j = static_cast<unsigned>(row);
        const auto blend = [](double a, double b, double t) { return a + (b - a) * t * t * (3 - 2 * t); };
        const auto across = [&](unsigned r) {
            const unsigned start = (r % height) * width;
            return blend(samples[start + i % width], samples[start + (i + 1) % width], col - i);
        };
        return blend(across(j), across(j + 1), row - j);
    }
};

class Landform
{
    const TerrainPattern pattern;
    const double roughness;
    const unsigned cols, rows;
    const Noise east, north, regions, hills, detail;
    const double phase;
    // Separate stream keeps new inlet detail from changing other terrain seeds.
    RandomUtility inletRng;
    const Noise inlets, cliffs;

public:
    Landform(RandomUtility& rnd, const MapSettings& settings)
        : pattern(settings.pattern), roughness(std::min(100u, settings.variation) / 100.),
          cols(std::max(3u, settings.size.x / 60u)), rows(std::max(3u, settings.size.y / 60u)),
          east(rnd, cols, rows), north(rnd, cols, rows), regions(rnd, cols, rows),
          hills(rnd, 2 * cols, 2 * rows), detail(rnd, 5 * cols, 5 * rows), phase(rnd.randomDouble(0, tau)),
          inletRng(1u + static_cast<unsigned>(phase * 1000000)), inlets(inletRng, cols * 2, 3),
          cliffs(inletRng, cols * 3, 4)
    {}

    double operator()(double x, double y) const
    {
        // Warp the broad land masses first. Smaller features break up long
        // shores without turning narrow crossings into a field of tiny islands.
        const double warp = .21 + .43 * roughness;
        const double u = x + warp * east(x, y) / cols;
        const double v = y + warp * north(x, y) / rows;
        const double broad = regions(u, v);
        const double fine = (.25 + roughness) * (.66 * hills(u, v) + .28 * detail(x, y));
        switch(pattern)
        {
            case TerrainPattern::Caldera:
            {
                const double radius = std::hypot(std::sin(tau * u / 2), std::sin(tau * v / 2));
                return 1. - 3. * std::abs(radius - .87) + .28 * broad + .42 * fine;
            }
            case TerrainPattern::Rift:
                return -std::cos(tau * u + .68 * std::sin(tau * v + phase)) + .75 * broad + fine;
            case TerrainPattern::Archipelago:
                return .6 * broad + hills(u, v) + .7 * fine;
            case TerrainPattern::Highlands:
                return broad + .35 * std::sin(tau * (u - v) + phase) + .85 * fine;
            case TerrainPattern::Labyrinth:
                return -std::abs(std::sin(tau * (cols * u + v)) + .85 * std::cos(tau * (rows * v - u) + phase)
                                 + .8 * broad) + .45 * fine;
            case TerrainPattern::Delta:
            {
                // Three inland distributaries share a winding trunk and open
                // onto a broad estuary. The branches rejoin across the seam.
                const double spread = .5 - .5 * std::cos(tau * v + phase);
                const double channel = u + .07 * std::sin(tau * v + phase) + .04 * broad;
                const double branch = .32 * spread;
                const auto bank = [](double d) { return std::abs(std::sin(tau * d / 2)); };
                return std::min({bank(channel), bank(channel + branch), bank(channel - branch)})
                       - .29 * std::pow(spread, 6.) + .13 * fine;
            }
            case TerrainPattern::Fjords:
            {
                // A main sound cuts deep, uneven fingers between cliffs.
                const double bend = .55 * std::sin(tau * u + phase) + .23 * std::cos(3 * tau * u);
                const double sound = std::cos(tau * v + phase + bend);
                // Stretch the noise parallel to the inlets and vary their
                // lengths independently on the two sides of the sound.
                const double fingers = inlets(u, v) + .5 * cliffs(u, v);
                return sound + 1.24 * fingers * (1. - .55 * sound * sound) + .55 * broad + .46 * fine;
            }
            case TerrainPattern::Crown:
            {
                // A ring of water crossed by six causeways to the center.
                const double dx = std::sin(tau * std::remainder(u, 1.) / 2);
                const double dy = std::sin(tau * std::remainder(v, 1.) / 2);
                const double radius = std::hypot(dx, dy);
                const double spokes = std::cos(6. * std::atan2(dy, dx) + phase);
                const double crossings = std::max(0., spokes) * std::clamp(5. * (1. - radius), 0., 1.);
                return 3. * std::abs(radius - .71) + .78 * crossings + .18 * broad + .21 * fine;
            }
            case TerrainPattern::Classic: break;
        }
        throw std::invalid_argument("Unsupported terrain pattern");
    }
};

double seaFraction(const MapSettings& settings)
{
    double fraction = .38;
    if(settings.pattern == TerrainPattern::Highlands)
        fraction = .23;
    else if(settings.pattern == TerrainPattern::Archipelago)
        fraction = .55;
    else if(settings.pattern == TerrainPattern::Caldera || settings.pattern == TerrainPattern::Crown)
        fraction = .30;
    else if(settings.pattern == TerrainPattern::Delta)
        fraction = .28;

    if(settings.style == MapStyle::Land)
        fraction -= .16;
    else if(settings.style == MapStyle::Water)
        fraction += .18;
    // Leave room for eight starts on small boards.
    const double reserve = 100. * settings.numPlayers / (settings.size.x * settings.size.y);
    return std::min(fraction, std::max(.12, 1. - reserve));
}

template<class T>
T quantile(std::vector<T>& samples, double fraction)
{
    const auto split = samples.begin() + static_cast<size_t>(fraction * (samples.size() - 1));
    std::nth_element(samples.begin(), split, samples.end());
    return *split;
}
} // namespace

unsigned shapeTerrain(Map& map, RandomUtility& rnd, const MapSettings& settings)
{
    Landform form(rnd, settings);
    NodeMapBase<double> field;
    field.resize(map.size);
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        const double x = (pt.x + .5 * (pt.y & 1)) / map.size.x;
        const double y = double(pt.y) / map.size.y;
        field[pt] = form(x - .5, y - .5);
    }
    std::vector<double> samples(field.begin(), field.end());
    const double sea = quantile(samples, seaFraction(settings));
    const auto inland = distancesTo(map.size, [&](MapPoint pt) { return field[pt] <= sea; });

    // A distance field keeps coasts level and bounds neighboring slopes.
    // Gentle relief prevents a constant-width band of each ground texture.
    const Noise relief(rnd, std::max(3u, map.size.x / 34u), std::max(3u, map.size.y / 34u));
    // Deep interiors on giant boards otherwise clamp to one flat altitude,
    // leaving no mineable band. Compress only where the depth exceeds the cap.
    const auto deepest = *std::max_element(inland.begin(), inland.end());
    const double scale = deepest > map.height.maximum ? (map.height.maximum - 2.) / deepest : 1.;
    std::vector<uint8_t> land;
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        const auto depth = inland[pt];
        if(depth == 0)
            map.z[pt] = 0;
        else
        {
            // Vary the width of inland valleys instead of tracing each
            // coastline with parallel bands of identical terrain.
            const double local = relief(double(pt.x) / map.size.x, double(pt.y) / map.size.y);
            const double reliefScale = std::min(depth * .45, 7.);
            const int elevation = int(std::round(scale * depth + reliefScale * local)) + rnd.randomValue(0, 1);
            map.z[pt] = static_cast<uint8_t>(std::clamp(elevation, 1, int(map.height.maximum)));
            land.push_back(map.z[pt]);
        }
    }
    if(land.empty())
        throw std::runtime_error("Terrain has no dry land");
    const double plains = (settings.pattern == TerrainPattern::Highlands || settings.pattern == TerrainPattern::Fjords)
                            ? .64 : .79;
    return std::max(4u, unsigned(quantile(land, plains)) + 1);
}

void placePatternStarts(Map& map, const MapSettings& settings)
{
    const auto regions = startRegions(map);
    const auto clearance = distancesTo(map.size, [&](MapPoint pt) {
        return map.textureMap.any(pt, [](const TerrainDesc& t) { return !t.is(ETerrain::Buildable); });
    });
    const auto mines = distancesTo(map.size, [&](MapPoint pt) { return map.textureMap.any(pt, isMinableMountain); });
    std::vector<MapPoint> ports;
    for(const auto& harbor : map.harbors)
        ports.push_back(harbor.position);
    const auto portDistance = distancesTo(ports, map.size);
    const auto candidates = selectPoints(
      [&](MapPoint pt) { return regions[pt] && clearance[pt] >= 1 && portDistance[pt] >= 4; }, map.size);
    const int desired = static_cast<int>(settings.mountainDistance);
    const unsigned normal = std::max(5u, (map.size.x + map.size.y) / 8u);
    unsigned spacing = normal;
    constexpr unsigned safeGap = 2 * HQ_RADIUS + 2;
    if(settings.startDistance == StartDistance::Close)
        spacing = std::max(normal, safeGap);
    else if(settings.startDistance == StartDistance::Distant)
        spacing += normal / 3;
    else if(settings.startDistance == StartDistance::Extreme)
        spacing = map.z.calcMaxDistance();

    // Close spreads pairs across the map. With an odd player count the final
    // group is a trio. Keep checking straight-line separation even across water.
    const unsigned target = std::clamp(normal * 2 / 3, safeGap, 80u);
    NodeMapBase<unsigned> nearest;
    nearest.resize(map.size, spacing);
    for(unsigned i = 0; i < map.players; ++i)
    {
        const bool partner = settings.startDistance == StartDistance::Close && i > 0
                             && (i % 2 != 0 || i + 1 == map.players);
        NodeMapBase<unsigned> routes;
        if(partner)
            routes = startRoutes(map, regions, map.hqPositions.back(), 2 * target);

        MapPoint best = MapPoint::invalid();
        int bestScore = -100000;
        for(const auto pt : candidates)
        {
            if(nearest[pt] < 5 || clearance[pt] < 2)
                continue;
            const int error = std::abs(int(std::min(mines[pt], 100u)) - desired);
            int separation = 4 * int(nearest[pt]);
            if(partner && routes[pt] <= 2 * target && nearest[pt] >= std::max(safeGap, target / 2))
            {
                // Prefer a short land route over a deceptive gap across a fjord.
                // If no safe partner fits, retain the ordinary spread score.
                separation = 4 * int(spacing) + 200 - 4 * std::abs(int(routes[pt]) - int(target))
                             - 2 * (int(target) - int(std::min(target, nearest[pt])));
            }
            // On cramped maps prefer disjoint HQ territory, but keep a fallback
            // when no other buildable site fits.
            if(settings.startDistance == StartDistance::Close && nearest[pt] < safeGap)
                separation -= 200;
            const int score = separation + 3 * int(std::min(clearance[pt], 5u)) - error;
            if(score > bestScore)
            {
                best = pt;
                bestScore = score;
            }
        }
        // Crowded small maps may run out of flat plots. Extend an existing
        // buildable patch onto dry neighbors only, leaving waterways intact.
        if(!best.isValid())
        {
            unsigned distance = 4;
            for(const auto pt : candidates)
            {
                if(nearest[pt] <= distance)
                    continue;
                const auto neighbors = map.z.getNeighbours(pt);
                if(std::any_of(neighbors.begin(), neighbors.end(),
                               [&](MapPoint n) { return map.textureMap.any(n, isWater); }))
                    continue;
                best = pt;
                distance = nearest[pt];
            }
            if(!best.isValid())
                throw std::runtime_error("Insufficient connected space for all headquarters");
            const auto grass = map.textureMap.find(isBuildableLand);
            for(const auto neighbor : map.z.getNeighbours(best))
                map.textureMap.set(neighbor, grass);
        }
        map.hqPositions.push_back(best);
        flattenForCastleBuilding(map.z, best);
        for(const auto pt : candidates)
            nearest[pt] = std::min(nearest[pt], map.z.calcDistance(pt, best));
    }
}

} // namespace rttr::mapGenerator
