#pragma once

#include "DrumPattern.h"
#include <array>
#include <string>
#include <vector>

/**
    Ready-made drum styles, like a home keyboard's, sorted by category. Each style has five
    parts: an intro, two main grooves (A, and B a livelier variation), a fill and an ending.
    Loading a part into a pattern slot replaces that slot's pattern (undoably); loading the
    whole style fills slots 1 to 5 in that order.

    Styles not in 4/4 (waltzes, 6/8 and 12/8, 5/4, 7/4) say which time signature they need,
    and loading one offers to change the project's to match.

    The main grooves are written by hand; the other parts are made from them, in the way that
    suits the style (tom fills for rock, snare fills for funk and hip-hop, roll builds for
    trap, percussion fills for Latin and world styles).

    They are written for the factory kits' pad layout, which both kits share:
    1 kick, 2 snare, 3 closed hat, 4 open hat, 5 cross stick / rimshot, 6 rimshot / clap,
    7-9 low, mid and high toms, 10 crash, 11 ride, 12 pedal / short hat, 13 ride bell / cowbell,
    14 ghost / alt snare, 15 alt / sub kick, 16 hat splash / maracas.
    The urban and dance styles mean the clap: they sound best on the Electronic kit.
*/
namespace DrumPresets
{
    enum Part { Intro, MainA, MainB, Fill, Ending, kParts };
    inline constexpr std::array<const char*, kParts> kPartNames { "Intro", "Main A", "Main B (Variation)", "Fill", "Ending" };

    struct Style
    {
        std::string category, name;
        int beatsPerBar = 4;          // the project time signature it wants: beatsPerBar / 4
        std::string meter = "4/4";    // as musicians write it: 6/8 plays in a 3/4 bar, 12/8 in a 6/4 one
        std::array<DrumPattern, kParts> parts;
    };

    /** Every style, grouped by category in menu order. */
    const std::vector<Style>& all();

    /** The categories, in menu order. */
    std::vector<std::string> categories();

    /** What is wrong with the written styles, if anything (for the tests): bad characters,
        rows of different lengths, lengths that aren't whole bars of 16 to 64 steps, repeated
        names, empty parts. */
    std::vector<std::string> problems();
}
