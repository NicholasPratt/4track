#include "DrumPresets.h"

#include <algorithm>
#include <optional>
#include <set>

namespace DrumPresets
{
namespace
{
    // The factory kits' pads (see DrumPresets.h).
    enum Pad : int { K, S, CH, OH, XS, CL, LT, MT, HT, CR, RD, PH, BL, GS, K2, SH };

    /** How a style's fills, intro, ending and variation are made from its main groove. */
    enum class Feel
    {
        Toms,    // pop, rock, country: tom fills, and a chorus on the ride with a crash
        Snare,   // funk, soul, hip-hop, jazz: snare fills with ghost notes
        Roll,    // trap and its relatives: snare rolls that swell, hat rolls
        Build,   // dance and club: a snare build into the next bar
        Perc     // Latin, reggae and world: fills on the hand drums (toms)
    };

    struct Row { int pad; const char* steps; };

    /** The meter of the style being built, in quarter-note beats a bar. Set by add() while it
        makes one style's parts; the parts are only made once, inside all()'s static. */
    int meterBeats = 4;

    /** Steps in one bar of the current meter (a pattern's stepsPerBar counts 4 beats). */
    int barSteps(const DrumPattern& p) { return p.stepsPerBar * meterBeats / 4; }
    int barSixteenths() { return 4 * meterBeats; }

    std::vector<std::string>& problemList()
    {
        static std::vector<std::string> list;
        return list;
    }

    /** One row as written: '.' rest, 'x' hit, 'X' accent, 'o' ghost, 'f' flam, '2' '3' '4' '6' '8'
        a roll of that many hits. Spaces are for reading and are ignored. */
    std::optional<std::vector<DrumPattern::Step>> parseRow(const std::string& where, const char* text)
    {
        std::vector<DrumPattern::Step> steps;
        for (const char* c = text; *c != 0; ++c)
        {
            DrumPattern::Step s;
            switch (*c)
            {
                case ' ': continue;
                case '.': break;
                case 'x': s.on = true; break;
                case 'X': s.on = true; s.hit = DrumPattern::Hit::Accent; break;
                case 'o': s.on = true; s.hit = DrumPattern::Hit::Ghost; break;
                case 'f': s.on = true; s.hit = DrumPattern::Hit::Flam; break;
                case '2': case '3': case '4': case '6': case '8':
                {
                    s.on = true;
                    const auto& hits = DrumPattern::kRollHits;
                    s.roll = static_cast<int>(std::find(hits.begin(), hits.end(), *c - '0') - hits.begin());
                    break;
                }
                default:
                    problemList().push_back(where + ": unknown step character '" + std::string(1, *c) + "'");
                    return std::nullopt;
            }
            steps.push_back(s);
        }
        return steps;
    }

    DrumPattern parse(const std::string& where, int stepsPerBar, int swing, std::initializer_list<Row> rows)
    {
        DrumPattern p;
        p.stepsPerBar = stepsPerBar;
        p.swing = swing;
        p.steps = 0;
        for (const auto& row : rows)
        {
            const auto steps = parseRow(where, row.steps);
            if (!steps)
                continue;
            const int n = static_cast<int>(steps->size());
            if (p.steps == 0)
                p.steps = n;
            if (n != p.steps)
            {
                problemList().push_back(where + ": pad " + std::to_string(row.pad + 1) + " has " + std::to_string(n)
                                        + " steps, not " + std::to_string(p.steps));
                continue;
            }
            for (int i = 0; i < n && i < DrumPattern::kMaxSteps; ++i)
                if ((*steps)[static_cast<size_t>(i)].on)
                    p.setStep(row.pad, i, (*steps)[static_cast<size_t>(i)]);
        }
        if (p.steps < DrumPattern::kMinSteps || p.steps > DrumPattern::kMaxSteps || p.steps % barSteps(p) != 0)
        {
            problemList().push_back(where + ": " + std::to_string(p.steps) + " steps is not whole bars of 16 to 64 steps");
            p.steps = std::clamp(p.steps, DrumPattern::kMinSteps, DrumPattern::kMaxSteps);
        }
        return p;
    }

    //==============================================================================
    // Making the other parts. Places are given in sixteenths of a bar, so they work at 8 or
    // 16 steps a bar; a sixteenth that falls between eighth-note steps is skipped. Fills and
    // pickups are placed from the bar's end (`end - 16 + n`), so they fit any meter.

    int bars(const DrumPattern& p) { return p.steps / barSteps(p); }

    std::optional<int> stepAt(const DrumPattern& p, int bar, int sixteenth)
    {
        if (sixteenth < 0 || sixteenth >= barSixteenths() || (sixteenth * p.stepsPerBar) % 16 != 0)
            return std::nullopt;
        const int step = bar * barSteps(p) + sixteenth * p.stepsPerBar / 16;
        return step < p.steps ? std::optional<int>(step) : std::nullopt;
    }

    DrumPattern::Step hit(DrumPattern::Hit type = DrumPattern::Hit::Hit, int roll = 0, DrumPattern::Ramp ramp = DrumPattern::Ramp::Even)
    {
        return { true, type, roll, ramp };
    }

    int rollIndex(int hits)
    {
        const auto& all = DrumPattern::kRollHits;
        return static_cast<int>(std::find(all.begin(), all.end(), hits) - all.begin());
    }

    void put(DrumPattern& p, int pad, int bar, int sixteenth, DrumPattern::Step s)
    {
        if (const auto step = stepAt(p, bar, sixteenth))
            p.setStep(pad, *step, s);
    }

    bool has(const DrumPattern& p, int pad, int bar, int sixteenth)
    {
        const auto step = stepAt(p, bar, sixteenth);
        return step && p.hasHit(pad, *step);
    }

    bool rowHasHits(const DrumPattern& p, int pad)
    {
        for (int i = 0; i < p.steps; ++i)
            if (p.hasHit(pad, i))
                return true;
        return false;
    }

    /** Clears these pads from a sixteenth of a bar to the bar's end. */
    void clearFrom(DrumPattern& p, int bar, int sixteenth, std::initializer_list<int> pads)
    {
        const int from = bar * barSteps(p) + (std::max(0, sixteenth) * p.stepsPerBar + 15) / 16;
        for (int pad : pads)
            for (int step = from; step < (bar + 1) * barSteps(p) && step < p.steps; ++step)
                p.setStep(pad, step, {});
    }

    /** The groove repeated to fill this many bars. */
    DrumPattern repeated(const DrumPattern& main, int count)
    {
        DrumPattern p = main;
        p.steps = std::min(DrumPattern::kMaxSteps, count * barSteps(main));
        p.clear();
        for (int step = 0; step < p.steps; ++step)
            for (int pad = 0; pad < DrumPattern::kPads; ++pad)
                p.setStep(pad, step, main.getStep(pad, step % main.steps));
        return p;
    }

    /** At least two bars of the groove: one-bar grooves repeat. */
    DrumPattern twoBars(const DrumPattern& main) { return bars(main) >= 2 ? main : repeated(main, 2); }

    /** Replaces the second half of the last bar with a fill. */
    void addFill(DrumPattern& p, Feel feel)
    {
        using H = DrumPattern::Hit;
        const int bar = bars(p) - 1;
        const int e = barSixteenths() - 16;   // the last 16 sixteenths of the bar: fills go in e + 8 to e + 15
        switch (feel)
        {
            case Feel::Toms:
                clearFrom(p, bar, e + 8, { K, S, CH, OH, XS, CL, LT, MT, HT, RD, PH, BL, GS, SH });
                put(p, S, bar, e + 8, hit(H::Accent));
                put(p, S, bar, e + 9, hit());
                put(p, HT, bar, e + 10, hit());
                put(p, HT, bar, e + 11, hit());
                put(p, MT, bar, e + 12, hit());
                put(p, MT, bar, e + 13, hit());
                put(p, LT, bar, e + 14, hit());
                put(p, LT, bar, e + 15, hit(H::Accent));
                put(p, K, bar, e + 8, hit());
                put(p, K, bar, e + 14, hit());
                break;

            case Feel::Snare:
                clearFrom(p, bar, e + 8, { S, CH, OH, XS, CL, RD, GS });
                put(p, S, bar, e + 8, hit(H::Accent));
                put(p, S, bar, e + 10, hit(H::Ghost));
                put(p, S, bar, e + 11, hit());
                put(p, S, bar, e + 12, hit(H::Accent));
                put(p, S, bar, e + 13, hit(H::Ghost));
                put(p, S, bar, e + 14, hit());
                put(p, S, bar, e + 15, hit(H::Flam));
                put(p, HT, bar, e + 13, hit());
                put(p, LT, bar, e + 15, hit());
                break;

            case Feel::Roll:
                clearFrom(p, bar, e + 9, { S, CL, GS, XS });
                put(p, S, bar, e + 12, hit(H::Hit, rollIndex(3), DrumPattern::Ramp::Swell));
                put(p, S, bar, e + 13, hit(H::Hit, rollIndex(4), DrumPattern::Ramp::Swell));
                put(p, S, bar, e + 14, hit(H::Hit, rollIndex(6), DrumPattern::Ramp::Swell));
                put(p, S, bar, e + 15, hit(H::Accent, rollIndex(8), DrumPattern::Ramp::Swell));
                break;

            case Feel::Build:
                clearFrom(p, bar, e + 8, { S, CL, GS, XS, OH });
                for (int i = 8; i < 16; ++i)
                    put(p, S, bar, e + i, hit(i < 12 ? H::Ghost : i < 15 ? H::Hit : H::Accent));
                put(p, CL, bar, e + 12, hit());
                put(p, CL, bar, e + 14, hit());
                break;

            case Feel::Perc:
                clearFrom(p, bar, e + 8, { S, XS, CL, LT, MT, HT, GS });
                put(p, HT, bar, e + 8, hit(H::Accent));
                put(p, HT, bar, e + 9, hit());
                put(p, HT, bar, e + 11, hit());
                put(p, MT, bar, e + 12, hit());
                put(p, MT, bar, e + 13, hit());
                put(p, LT, bar, e + 14, hit());
                put(p, LT, bar, e + 15, hit(H::Accent));
                break;
        }
    }

    DrumPattern makeFill(const DrumPattern& main, Feel feel)
    {
        auto p = main;
        addFill(p, feel);
        return p;
    }

    /** Two bars of the groove without its backbeat, the second ending in a fill into Main A. */
    DrumPattern makeIntro(const DrumPattern& main, Feel feel)
    {
        auto p = twoBars(main);
        for (int pad : { S, CL, GS })
            for (int step = 0; step < p.steps; ++step)
                p.setStep(pad, step, {});
        addFill(p, feel);
        return p;
    }

    /** The groove ending in a fill, then a last bar of one crash. */
    DrumPattern makeEnding(const DrumPattern& main, Feel feel)
    {
        auto p = makeFill(main, feel);
        const int last = bars(p);
        p.steps = std::min(DrumPattern::kMaxSteps, p.steps + barSteps(p));
        put(p, K, last, 0, hit(DrumPattern::Hit::Accent));
        put(p, CR, last, 0, hit(DrumPattern::Hit::Accent));
        if (feel == Feel::Perc)
            put(p, LT, last, 0, hit(DrumPattern::Hit::Accent));
        return p;
    }

    /** Main B: two bars, livelier, the way the style would lift for a chorus. */
    DrumPattern makeVariation(const DrumPattern& main, Feel feel)
    {
        using H = DrumPattern::Hit;
        auto p = twoBars(main);
        const int last = bars(p) - 1;
        const bool hats = rowHasHits(p, CH);
        const int n = barSixteenths(), e = n - 16;
        switch (feel)
        {
            case Feel::Toms:
                // Closed hat to ride, a crash to start, an extra push on the kick.
                if (hats && !rowHasHits(p, RD))
                    for (int step = 0; step < p.steps; ++step)
                    {
                        p.setStep(RD, step, p.getStep(CH, step));
                        p.setStep(CH, step, {});
                    }
                put(p, CR, 0, 0, hit(H::Accent));
                if (!has(p, K, last, e + 10) && !has(p, S, last, e + 10))
                    put(p, K, last, e + 10, hit());
                if (!has(p, K, last, e + 14))
                    put(p, K, last, e + 14, hit());
                break;

            case Feel::Snare:
                // Ghost notes, an open hat lift, and a kick pickup.
                for (int bar = 0; bar <= last; ++bar)
                    for (int s : { n - 9, n - 1 })
                        if (rowHasHits(p, S) && !has(p, S, bar, s) && !has(p, S, bar, s - 1) && !has(p, S, bar, (s + 1) % n))
                            put(p, S, bar, s, hit(H::Ghost));
                if (hats)
                {
                    put(p, CH, last, n - 2, {});
                    put(p, OH, last, n - 2, hit());
                }
                if (!has(p, K, last, n - 3))
                    put(p, K, last, n - 3, hit());
                break;

            case Feel::Roll:
                // Hat rolls and an extra kick.
                if (hats)
                {
                    put(p, CH, 0, n - 2, hit(H::Hit, rollIndex(3)));
                    put(p, CH, last, e + 6, hit(H::Hit, rollIndex(3)));
                    put(p, CH, last, n - 4, hit(H::Hit, rollIndex(4)));
                    put(p, CH, last, n - 2, hit(H::Hit, rollIndex(6), DrumPattern::Ramp::Swell));
                    put(p, CH, last, n - 1, {});
                }
                if (!has(p, K, last, 3) && !has(p, CL, last, 3) && !has(p, S, last, 3))
                    put(p, K, last, 3, hit());
                break;

            case Feel::Build:
                // Open hats on the off-beats, the clap doubled, a crash to start.
                for (int bar = 0; bar <= last; ++bar)
                    for (int s = 2; s < n; s += 4)
                        if (!has(p, OH, bar, s))
                        {
                            put(p, CH, bar, s, {});
                            put(p, OH, bar, s, hit());
                        }
                put(p, CL, last, n - 1, hit(H::Ghost));
                put(p, CR, 0, 0, hit());
                break;

            case Feel::Perc:
                // The hand drums answer at the end of each bar, and the shaker comes in.
                for (int bar = 0; bar <= last; ++bar)
                {
                    put(p, HT, bar, n - 3, hit());
                    put(p, HT, bar, n - 2, hit());
                    put(p, MT, bar, n - 1, hit());
                }
                if (!rowHasHits(p, SH))
                    for (int bar = 0; bar <= last; ++bar)
                        for (int s = 0; s < n; s += 2)
                            put(p, SH, bar, s, hit(s % 4 == 0 ? H::Accent : H::Hit));
                break;
        }
        return p;
    }

    //==============================================================================
    /** Adds a style in 4/4. */
    void add(std::vector<Style>& list, const char* category, const char* name, Feel feel, int stepsPerBar, int swing,
             std::initializer_list<Row> rows);

    /** Adds a style in another meter: `beats` quarter-note beats a bar (the project's n/4), shown
        as `meter`, which can differ: 6/8 has a 3/4 bar, 12/8 a 6/4 one. */
    void addInMeter(std::vector<Style>& list, const char* category, const char* name, int beats, const char* meter, Feel feel,
                    int stepsPerBar, int swing, std::initializer_list<Row> rows)
    {
        meterBeats = beats;
        add(list, category, name, feel, stepsPerBar, swing, rows);
        list.back().beatsPerBar = beats;
        list.back().meter = meter;
        meterBeats = 4;
    }

    void add(std::vector<Style>& list, const char* category, const char* name, Feel feel, int stepsPerBar, int swing,
             std::initializer_list<Row> rows)
    {
        Style s;
        s.category = category;
        s.name = name;
        s.beatsPerBar = meterBeats;
        const auto main = parse(std::string(category) + " / " + name, stepsPerBar, swing, rows);
        s.parts[MainA] = main;
        s.parts[MainB] = makeVariation(main, feel);
        s.parts[Intro] = makeIntro(main, feel);
        s.parts[Fill] = makeFill(main, feel);
        s.parts[Ending] = makeEnding(main, feel);
        list.push_back(std::move(s));
    }

    std::vector<Style> build()
    {
        std::vector<Style> v;
        using F = Feel;

        //==========================================================================
        const char* pop = "Pop";
        add(v, pop, "Pop 8 Beat", F::Toms, 16, 0, {
            { K,  "x... .... x.x. ...." },
            { S,  ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, pop, "Pop 16 Beat", F::Toms, 16, 0, {
            { K,  "x... ...x ..x. ...." },
            { S,  ".... x... .... x..." },
            { CH, "xoxo xoxo xoxo xoxo" } });
        add(v, pop, "Pop Ballad", F::Toms, 16, 0, {
            { K,  "x... .... x.x. ...." },
            { XS, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, pop, "Pop Half-Time", F::Toms, 16, 0, {
            { K,  "x... .... .... ..x. x... ..x. .... ...." },
            { S,  ".... .... x... .... .... .... x... ...." },
            { CH, "x.x. x.x. x.x. x.x. x.x. x.x. x.x. x.x." } });
        add(v, pop, "Dance Pop", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { CL, ".... x... .... x..." },
            { CH, "xx.x xx.x xx.x xx.x" },
            { OH, "..x. ..x. ..x. ..x." } });
        add(v, pop, "80s Synth Pop", F::Toms, 16, 0, {
            { K,  "x... .... x... ...." },
            { S,  ".... X... .... X..." },
            { CL, ".... x... .... x..." },
            { CH, "xxxx xxxx xxxx xxxx" } });
        add(v, pop, "Motown", F::Snare, 16, 0, {
            { K,  "x... ..x. x... ..x." },
            { S,  "x... X... x... X..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, pop, "Pop Shuffle", F::Toms, 16, 66, {
            { K,  "x... ..x. x... ...." },
            { S,  ".... x... .... x..." },
            { CH, "x.xx x.xx x.xx x.xx" } });
        add(v, pop, "Tropical Pop", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { CL, ".... x... .... x..." },
            { XS, "...x ..x. .... ..x." },
            { SH, "x.xx x.xx x.xx x.xx" } });
        add(v, pop, "Indie Pop", F::Toms, 16, 0, {
            { K,  "x... x... x... x..." },
            { S,  ".... x... .... x..." },
            { CH, "x... x... x... x..." },
            { OH, "..x. ..x. ..x. ..x." } });

        //==========================================================================
        const char* rock = "Rock";
        add(v, rock, "Rock 8 Beat", F::Toms, 16, 0, {
            { K,  "x... .... x... ...." },
            { S,  ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, rock, "Rock Drive", F::Toms, 16, 0, {
            { K,  "x... ..x. x.x. ...." },
            { S,  ".... X... .... X..." },
            { OH, "x.x. x.x. x.x. x.x." } });
        add(v, rock, "Rock 16 Beat", F::Toms, 16, 0, {
            { K,  "x... ...x ..x. ...." },
            { S,  ".... x... .... x..o" },
            { CH, "xxxx xxxx xxxx xxxx" } });
        add(v, rock, "Hard Rock", F::Toms, 16, 0, {
            { K,  "x... ..x. x... ..x. x... ..x. x.x. ...." },
            { S,  ".... X... .... X... .... X... .... X..." },
            { CR, "X... .... .... .... .... .... .... ...." },
            { OH, "..x. x.x. x.x. x.x. x.x. x.x. x.x. x.x." } });
        add(v, rock, "Rock Half-Time", F::Toms, 16, 0, {
            { K,  "x... .... .... ..x. x... ..x. .... ...." },
            { S,  ".... .... X... .... .... .... X... ...." },
            { OH, "x.x. x.x. x.x. x.x. x.x. x.x. x.x. x.x." } });
        add(v, rock, "Rock Shuffle", F::Toms, 8, 67, {
            { K,  "x...x.x. x...x..." },
            { S,  "..x...x. ..x...x." },
            { CH, "xxxxxxxx xxxxxxxx" } });
        add(v, rock, "Punk", F::Toms, 16, 0, {
            { K,  "x... x... x... x..." },
            { S,  "..x. ..x. ..x. ..x." },
            { OH, "x.x. x.x. x.x. x.x." } });
        add(v, rock, "Pop Punk", F::Toms, 16, 0, {
            { K,  "x... ..x. x.x. ..x." },
            { S,  ".... X... .... X..." },
            { OH, "x.x. x.x. x.x. x.x." } });
        add(v, rock, "Metal Double Kick", F::Toms, 16, 0, {
            { K,  "xxxx xxxx xxxx xxxx" },
            { S,  ".... X... .... X..." },
            { RD, "x... x... x... x..." } });
        add(v, rock, "Rock Toms", F::Toms, 16, 0, {
            { K,  "x... ..x. x... ..x." },
            { S,  ".... x... .... x..." },
            { LT, "..x. x..x ..x. x..x" } });
        add(v, rock, "Rock Ballad", F::Toms, 16, 0, {
            { K,  "x... ...x x... ...." },
            { S,  ".... X... .... X..." },
            { CH, "x.x. x.x. x.x. x.x." } });

        addInMeter(v, rock, "6/8 Rock Ballad", 3, "6/8", F::Toms, 8, 0, {
            { K,  "x..... x..x.. x..... x..x.." },
            { S,  "...X.. ...X.. ...X.. ...X.." },
            { CH, "x.xx.x x.xx.x x.xx.x x.xx.x" } });
        addInMeter(v, rock, "Prog Rock 7/4", 7, "7/4", F::Toms, 16, 0, {
            { K,  "x... ..x. x... .... x... ..x. ...." },
            { S,  ".... x... .... x... .... x... x..." },
            { CH, "x.x. x.x. x.x. x.x. x.x. x.x. x.x." } });

        //==========================================================================
        const char* rnb = "R&B & Soul";
        add(v, rnb, "Classic Soul", F::Snare, 16, 0, {
            { K,  "x... ..x. x... ...." },
            { S,  ".... x..o ..o. x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, rnb, "Neo Soul", F::Snare, 16, 58, {
            { K,  "x... ...x ..x. ...." },
            { XS, ".... x... .... x..." },
            { S,  "...o .... .o.. ...o" },
            { CH, "x.xo x.xo x.xo x.xo" } });
        add(v, rnb, "Modern R&B", F::Roll, 16, 0, {
            { K,  "x... ...x ..x. ...." },
            { CL, ".... x... .... x..." },
            { XS, "...x .... .... ..x." },
            { CH, "x.x. x.x. x.3. x.x." } });
        add(v, rnb, "New Jack Swing", F::Snare, 16, 62, {
            { K,  "x..x ..x. x..x ..x." },
            { S,  ".... x... .... x..." },
            { CL, ".... x... .... x..." },
            { CH, "xxxx xxxx xxxx xxxx" } });
        add(v, rnb, "Slow Jam", F::Snare, 16, 0, {
            { K,  "x... ...x .... ..x." },
            { S,  ".... x... .... x..." },
            { CH, "x.x. x.x. x.xx x.x." } });
        add(v, rnb, "Gospel Shuffle", F::Snare, 16, 66, {
            { K,  "x... ..x. x... ..x." },
            { S,  ".... X... .... X..o" },
            { CH, "x.xx x.xx x.xx x.xx" } });
        add(v, rnb, "90s R&B", F::Snare, 16, 56, {
            { K,  "x... ..x. ..x. ...." },
            { S,  ".... x... .... x..." },
            { XS, "...x .... .x.. ...." },
            { CH, "x.x. x.x. x.x. x.x." },
            { SH, "..x. ..x. ..x. ..x." } });

        addInMeter(v, rnb, "6/8 Soul Ballad", 3, "6/8", F::Snare, 8, 0, {
            { K,  "x..... x..x.. x..... x....." },
            { S,  "...x.. ...x.. ...x.. ...x.." },
            { CH, "xxxxxx xxxxxx xxxxxx xxxxxx" } });

        //==========================================================================
        const char* hiphop = "Hip-Hop";
        add(v, hiphop, "Boom Bap", F::Snare, 16, 55, {
            { K,  "x... ...x ..x. ...." },
            { S,  ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, hiphop, "Boom Bap Laid Back", F::Snare, 16, 62, {
            { K,  "x..x .... ..x. ..x." },
            { S,  ".... x... .... x..." },
            { CH, "x.xo x.xo x.xo x.xo" } });
        add(v, hiphop, "East Coast 90s", F::Snare, 16, 56, {
            { K,  "x..x ..x. .... .... x... ..x. ..x. ...." },
            { S,  ".... x... .... x... .... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x. x.x. x.x. x.x. x.xx" } });
        add(v, hiphop, "Old School 808", F::Snare, 16, 0, {
            { K,  "x... .... x.x. ...." },
            { CL, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, hiphop, "West Coast G-Funk", F::Snare, 16, 58, {
            { K,  "x... ..x. x.x. ...." },
            { S,  ".... x... .... x..." },
            { CL, ".... x... .... x..." },
            { CH, "xxxx xxxx xxxx xx.x" },
            { OH, ".... .... .... ..x." } });
        add(v, hiphop, "Lo-Fi", F::Snare, 16, 60, {
            { K,  "x... ...x .x.. ...." },
            { XS, ".... x... .... x..." },
            { CH, "x.xo x.xo x.xo x.xo" } });
        add(v, hiphop, "Crunk", F::Roll, 16, 0, {
            { K,  "x... .... x.x. ...x" },
            { CL, ".... x... .... x..." },
            { S,  ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, hiphop, "Hyphy", F::Roll, 16, 0, {
            { K,  "x... ..x. x.x. ..x." },
            { CL, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." },
            { SH, "..x. ..x. ..x. ..x." } });
        add(v, hiphop, "Memphis", F::Roll, 16, 0, {
            { K,  "x... ..x. ..x. ...." },
            { CL, ".... x... .... x..." },
            { BL, "x..x ..x. x..x ..x." },
            { CH, "xxxx xxxx xxxx xxxx" } });
        add(v, hiphop, "Jerk", F::Snare, 16, 0, {
            { K,  "x... .... x... ..x." },
            { CL, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, hiphop, "New Orleans Bounce", F::Build, 16, 0, {
            { K,  "x... ..x. ..x. ...." },
            { CL, ".... x... .x.. x..." },
            { S,  ".... .... .... ...x" },
            { CH, "x.x. x.x. x.x. x.x." } });

        //==========================================================================
        // Half time at 130-150 BPM: the clap lands on step 9 of each bar.
        const char* trap = "Trap & Drill";
        add(v, trap, "Trap", F::Roll, 16, 0, {
            { K,  "x... .... ..x. .... x..x .... ..x. ...." },
            { CL, ".... .... x... .... .... .... x... ...." },
            { CH, "x.x. x.x3 x.x. x.x. x.x. x.x. x.x. 4.6." } });
        add(v, trap, "Trap Rolls", F::Roll, 16, 0, {
            { K,  "x... .... ..x. ...." },
            { CL, ".... .... x... ...." },
            { CH, "x.3. x.x. 4.x. 6.8." } });
        add(v, trap, "Trap Soul", F::Roll, 16, 0, {
            { K,  "x... ...x .... ..x." },
            { CL, ".... .... x... ...." },
            { XS, ".... .... .... ..x." },
            { CH, "x.x. x.x3 x.x. x.x." } });
        add(v, trap, "Plugg", F::Roll, 16, 0, {
            { K,  "x... .... ..x. ...." },
            { CL, ".... .... x... ...." },
            { CH, "x.x. x.x. x.x. x.x." },
            { SH, "..x. ..x. ..x. ..x." } });
        add(v, trap, "Rage", F::Roll, 16, 0, {
            { K,  "x... .... ..x. ..x." },
            { CL, ".... .... x... ...." },
            { S,  ".... .... x... ...." },
            { CH, "x.x. x.3. x.x. x.6." },
            { OH, ".... .... .... x..." } });
        add(v, trap, "Detroit Trap", F::Roll, 16, 0, {
            { K,  "x.x. ..x. ..x. ...." },
            { CL, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, trap, "UK Drill", F::Roll, 16, 0, {
            { K,  "x... .... ..x. .... .... ..x. .... ...." },
            { S,  ".... .... x... .... .... .... ...x ..x." },
            { CL, ".... .... x... .... .... .... ...x ...." },
            { CH, "x..x ..x. x..x ..x. x..x ..x. x.3. .x.." } });
        add(v, trap, "Brooklyn Drill", F::Roll, 16, 0, {
            { K,  "x... ...x ..x. .... ..x. .... x... ...." },
            { S,  ".... .... x... .... .... .... ...x ..x." },
            { CL, ".... .... x... .... .... .... ...x ...." },
            { CH, "x..x ..x. x.3. ..x. x..x ..x. x..x .3.." } });
        add(v, trap, "Phonk", F::Roll, 16, 0, {
            { K,  "x... .... ..x. ...." },
            { CL, ".... .... x... ...." },
            { BL, "x..x ..x. ..x. x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, trap, "Drift Phonk", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { CL, ".... x... .... x..." },
            { BL, "x.xx .x.x x.xx .x.x" },
            { CH, "x.x. x.x. x.x. x.x." } });

        //==========================================================================
        const char* club = "Club & Bass";
        add(v, club, "Jersey Club", F::Build, 16, 0, {
            { K,  "x..x ..x. x... x.x." },
            { CL, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, club, "Baltimore Club", F::Build, 16, 0, {
            { K,  "x... x... x... x..x" },
            { S,  ".... x..x .x.. x..." },
            { CL, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, club, "Footwork / Juke", F::Roll, 16, 0, {
            { K,  "x..x ..x. .x.. x..." },
            { CL, ".... .... x... ...." },
            { CH, "x.x. x.3. x.x. x.3." } });
        add(v, club, "Miami Bass", F::Build, 16, 0, {
            { K,  "x... ..x. ..x. ...." },
            { CL, ".... x... .... x..." },
            { BL, "..x. .... ..x. ...." },
            { CH, "xxxx xxxx xxxx xxxx" } });
        add(v, club, "Ghettotech", F::Build, 16, 0, {
            { K,  "x... x... x... x.xx" },
            { CL, ".... x... .... x..." },
            { CH, "xxxx xxxx xxxx xxxx" },
            { OH, "..x. ..x. ..x. ..x." } });
        add(v, club, "Baile Funk", F::Perc, 16, 0, {
            { K,  "x..x ..x. ..x. ...." },
            { CL, "...x .... ..x. x..." },
            { LT, "..x. ..x. .... ..x." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, club, "Gqom", F::Perc, 16, 0, {
            { K,  "x... ..x. ..x. ...." },
            { LT, "...x ..x. ...x ..x." },
            { XS, "x... x... x... x..." },
            { SH, "xxxx xxxx xxxx xxxx" } });
        add(v, club, "Kuduro", F::Build, 16, 0, {
            { K,  "x..x ..x. x..x ..x." },
            { CL, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." },
            { HT, "..x. .... ..x. .x.." } });

        //==========================================================================
        const char* uk = "UK Urban";
        add(v, uk, "Grime", F::Roll, 16, 0, {
            { K,  "x... ..x. .... .x.." },
            { S,  ".... .... x... ...." },
            { CH, "x... x... x... x..." },
            { BL, ".... .... .... ..x." } });
        add(v, uk, "UK Garage (2-Step)", F::Build, 16, 62, {
            { K,  "x... .... ..x. ...." },
            { S,  ".... x... .... x..." },
            { CH, "xo.o xo.o xo.o xo.o" },
            { OH, "..x. ..x. ..x. ..x." } });
        add(v, uk, "UK Funky", F::Perc, 16, 0, {
            { K,  "x... x... x... x..." },
            { XS, "..x. .x.. ...x .x.." },
            { CL, ".... x... .... x..." },
            { SH, "xxxx xxxx xxxx xxxx" } });
        add(v, uk, "Bassline", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { CL, ".... x... .... x..." },
            { CH, "x.xx x.xx x.xx x.xx" },
            { OH, "..x. ..x. ..x. ..x." } });
        add(v, uk, "Afroswing", F::Roll, 16, 0, {
            { K,  "x... ..x. ..x. ...." },
            { XS, "...x ..x. ...x ..x." },
            { CL, ".... .... x... ...." },
            { SH, "xxxx xxxx xxxx xxxx" } });

        //==========================================================================
        const char* funk = "Funk";
        add(v, funk, "Funk 16", F::Snare, 16, 0, {
            { K,  "x.x. ...x ..x. .x.." },
            { S,  ".... x..o .o.. x..o" },
            { CH, "xxxx xxxx xxxx xxxx" } });
        add(v, funk, "Funk Groove", F::Snare, 16, 0, {
            { K,  "x... ..x. ..x. ...x" },
            { S,  ".... x..o ..o. x..." },
            { CH, "x.x. x.x. x.x. x..." },
            { OH, ".... .... .... ..x." } });
        add(v, funk, "Go-Go", F::Perc, 16, 60, {
            { K,  "x..x ..x. ..x. ...." },
            { S,  ".... x... .... x..." },
            { BL, "x..x ..x. ..x. x..." },
            { HT, "..x. x... ..x. .x.." },
            { LT, "x... ..x. x... ..x." },
            { CH, "x.x. x.x. x.x. x.x." } });

        //==========================================================================
        const char* dance = "Dance & Electronic";
        add(v, dance, "House", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { CL, ".... x... .... x..." },
            { OH, "..x. ..x. ..x. ..x." },
            { CH, "x..o x..o x..o x..o" } });
        add(v, dance, "Deep House", F::Build, 16, 56, {
            { K,  "x... x... x... x..." },
            { CL, ".... x... .... x..." },
            { OH, "..x. ..x. ..x. ..x." },
            { XS, "...x .... ..x. ..x." },
            { SH, "xxxx xxxx xxxx xxxx" } });
        add(v, dance, "Disco", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { S,  ".... x... .... x..." },
            { CH, "xx.x xx.x xx.x xx.x" },
            { OH, "..x. ..x. ..x. ..x." } });
        add(v, dance, "Techno", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { CL, ".... x... .... x..." },
            { CH, "oo.o oo.o oo.o oo.o" },
            { OH, "..x. ..x. ..x. ..x." },
            { XS, "..x. .... .x.. ...x" } });
        add(v, dance, "Drum & Bass", F::Snare, 16, 0, {
            { K,  "x... .... ..x. ...." },
            { S,  ".... x..o .o.. x..o" },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, dance, "Breakbeat", F::Snare, 16, 0, {
            { K,  "x... ..x. ..x. ...." },
            { S,  ".... x..x .x.. x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, dance, "Dubstep", F::Roll, 16, 0, {
            { K,  "x... .... .... ..x." },
            { S,  ".... .... x... ...." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, dance, "Amapiano", F::Perc, 16, 0, {
            { K,  "x... x... x... x..." },
            { XS, "...x ..x. ...x .x.." },
            { CL, ".... .... x... ...." },
            { SH, "xxxx xxxx xxxx xxxx" } });

        //==========================================================================
        const char* latin = "Latin";
        add(v, latin, "Reggaeton", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { S,  "...x ..x. ...x ..x." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, latin, "Dembow", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { S,  "...x ..x. ...x ..x." },
            { CL, "...x ..x. ...x ..x." },
            { CH, "xxxx xxxx xxxx xxxx" } });
        add(v, latin, "Moombahton", F::Build, 16, 0, {
            { K,  "x... x... x... x..." },
            { S,  "...x ..x. ...x ..x." },
            { OH, "..x. ..x. ..x. ..x." },
            { HT, ".... ..x. .... .x.." } });
        add(v, latin, "Bossa Nova", F::Perc, 16, 0, {
            { K,  "x..x x..x x..x x..x x..x x..x x..x x..x" },
            { XS, "x..x ..x. ..x. .x.. ..x. .x.. x... ...." },
            { CH, "x.x. x.x. x.x. x.x. x.x. x.x. x.x. x.x." } });
        add(v, latin, "Samba", F::Perc, 16, 0, {
            { K,  "x..x x..X x..x x..X" },
            { XS, "x.xx .x.x x.xx .x.x" },
            { CH, "Xxxx Xxxx Xxxx Xxxx" } });
        add(v, latin, "Salsa (3-2 Clave)", F::Perc, 16, 0, {
            { XS, "x... ..x. .... x... .... x... x... ...." },
            { BL, "X.x. X.x. X.x. X.x. X.x. X.x. X.x. X.x." },
            { MT, ".... x... .... .... .... x... .... ...." },
            { HT, ".... .... .... ..xx .... .... .... ..xx" },
            { K,  ".... ..x. .... .... .... ..x. .... ...." } });
        add(v, latin, "Cha-Cha", F::Perc, 16, 0, {
            { K,  "x... .... x... ...." },
            { BL, "x... x... x... x..." },
            { HT, ".... .... .... x.x." },
            { MT, "x... .... x... ...." },
            { SH, "x.xx x.xx x.xx x.xx" } });
        add(v, latin, "Cumbia", F::Perc, 16, 0, {
            { K,  "x... .... x... ...." },
            { XS, "..x. ..x. ..x. ..x." },
            { SH, "x.xx x.xx x.xx x.xx" } });
        add(v, latin, "Merengue", F::Perc, 16, 0, {
            { K,  "x... x... x... x..." },
            { HT, "x... ..xx x... x.x." },
            { SH, "xxxx xxxx xxxx xxxx" } });
        add(v, latin, "Bachata", F::Perc, 16, 0, {
            { K,  "x... .... x... ...." },
            { HT, "..xx x... ..xx x..." },
            { SH, "x.xx x.x. x.xx x.x." } });

        //==========================================================================
        const char* carib = "Reggae & Caribbean";
        add(v, carib, "One Drop", F::Perc, 16, 60, {
            { K,  ".... .... x... ...." },
            { XS, ".... .... x... ...." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, carib, "Rockers", F::Perc, 16, 55, {
            { K,  "x... x... x... x..." },
            { XS, ".... x... .... x..." },
            { CH, "x.xx x.xx x.xx x.xx" } });
        add(v, carib, "Ska", F::Toms, 16, 0, {
            { K,  "x... .... x... ...." },
            { S,  ".... x... .... x..." },
            { CH, "..x. ..x. ..x. ..x." } });
        add(v, carib, "Dancehall", F::Roll, 16, 0, {
            { K,  "x... ..x. x... ..x." },
            { CL, ".... x... .... x..." },
            { S,  "...x .... ...x ...." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, carib, "Soca", F::Perc, 16, 0, {
            { K,  "x... x... x... x..." },
            { S,  "..x. ..x. ..x. ..x." },
            { BL, "x.x. x.x. x.x. x.x." } });

        //==========================================================================
        const char* africa = "African";
        add(v, africa, "Afrobeats", F::Perc, 16, 0, {
            { K,  "x... ..x. ..x. ...." },
            { XS, "...x ..x. ..x. x..." },
            { SH, "xxxx xxxx xxxx xxxx" } });
        add(v, africa, "Afrobeat", F::Perc, 16, 0, {
            { K,  "x... ..x. x... ..x." },
            { S,  "..o. o.x. ..o. o..x" },
            { CH, "x.x. x.x. x.x. x.x." },
            { BL, "x.x. .x.x .x.. x.x." } });
        add(v, africa, "Highlife", F::Perc, 16, 0, {
            { K,  "x... .... x... ...." },
            { BL, "x.x. x.xx .x.x .x.x" },
            { HT, "..x. ..x. ..x. ..x." },
            { SH, "xxxx xxxx xxxx xxxx" } });

        addInMeter(v, africa, "Afro 12/8 (Bembe)", 6, "12/8", F::Perc, 8, 0, {
            { BL, "x.x.xx.x.x.x x.x.xx.x.x.x" },
            { K,  "x.....x..... x.....x....." },
            { HT, "..x..x..x..x ..x..x..x..x" },
            { SH, "xxxxxxxxxxxx xxxxxxxxxxxx" } });

        //==========================================================================
        const char* world = "World";
        add(v, world, "Bhangra", F::Perc, 16, 0, {
            { K,  "x... .... x... ...." },
            { LT, "x..x ..x. x..x ..x." },
            { HT, "..x. x... ..x. x..." } });
        add(v, world, "Keherwa (Tabla)", F::Perc, 16, 0, {
            { K,  "x.x. .... .... x..." },
            { HT, "x... x.x. x... x.x." },
            { XS, ".... .... ..x. ...." } });
        add(v, world, "Maqsum", F::Perc, 16, 0, {
            { K,  "x... .... x... ...." },
            { XS, "..x. ..x. .... x..." } });
        add(v, world, "Baladi", F::Perc, 16, 0, {
            { K,  "x.x. .... x... ...." },
            { XS, ".... ..x. .... x..." } });
        add(v, world, "Saidi", F::Perc, 16, 0, {
            { K,  "x... ..x. x... ...." },
            { XS, "..x. .... .... x..." } });
        add(v, world, "Habanera / Tango", F::Perc, 16, 0, {
            { K,  "x..x x.x. x..x x.x." },
            { XS, ".... x... .... x..." } });
        add(v, world, "Rumba Flamenca", F::Perc, 16, 0, {
            { K,  "x... ..x. x... ..x." },
            { CL, "x..x ..x. x..x ..x." },
            { XS, ".... x... .... x..." } });

        addInMeter(v, world, "Irish Jig", 3, "6/8", F::Perc, 8, 0, {
            { LT, "X.xX.x X.xX.x X.xX.x X.xxxx" },
            { K,  "x..x.. x..x.. x..x.. x..x.." } });

        //==========================================================================
        const char* country = "Country & Folk";
        add(v, country, "Country Two-Step", F::Toms, 16, 0, {
            { K,  "x... .... x... ...." },
            { XS, ".... x... .... x..." },
            { CH, "x.x. x.x. x.x. x.x." } });
        add(v, country, "Train Beat", F::Snare, 16, 0, {
            { K,  "x... .... x... ...." },
            { S,  "oooo Xooo oooo Xooo" } });
        add(v, country, "Polka", F::Toms, 16, 0, {
            { K,  "x... .... x... ...." },
            { S,  ".... x... .... x..." },
            { CH, "..x. ..x. ..x. ..x." } });
        add(v, country, "Folk Stomp", F::Toms, 16, 0, {
            { K,  "x... x... x... x..." },
            { CL, ".... x... .... x..." },
            { SH, "x.x. x.x. x.x. x.x." } });

        addInMeter(v, country, "Country Waltz", 3, "3/4", F::Toms, 16, 0, {
            { K,  "x... .... .... x... .... ...." },
            { XS, ".... x... x... .... x... x..." },
            { CH, "x.x. x.x. x.x. x.x. x.x. x.x." } });
        addInMeter(v, country, "Viennese Waltz", 3, "3/4", F::Toms, 16, 0, {
            { K,  "X... .... .... X... .... ...." },
            { S,  ".... x... x... .... x... x..." },
            { RD, "x... x... x... x... x... x..." } });

        //==========================================================================
        // Eight steps a bar, swung to triplets.
        const char* jazz = "Jazz & Blues";
        add(v, jazz, "Jazz Swing", F::Snare, 8, 67, {
            { RD, "x.xxx.xx x.xxx.xx" },
            { PH, "..x...x. ..x...x." },
            { K,  "o.o.o.o. o.o.o.o." },
            { S,  "......o. ...o...." } });
        add(v, jazz, "Blues Shuffle", F::Toms, 8, 67, {
            { K,  "x.x.x.x. x.x.x.x." },
            { S,  "..x...x. ..x...x." },
            { RD, "xxxxxxxx xxxxxxxx" } });
        addInMeter(v, jazz, "Jazz Waltz", 3, "3/4", F::Snare, 8, 67, {
            { RD, "x.xxx. x.xxx. x.xxx. x.xxx." },
            { PH, "..x... ..x... ..x... ..x..." },
            { K,  "o..... o..... o..... o....." },
            { S,  "....o. ...... ...o.. ......" } });
        addInMeter(v, jazz, "Jazz in 5", 5, "5/4", F::Snare, 8, 67, {
            { RD, "x.xxx.xxx. x.xxx.xxx." },
            { PH, "..x...x... ..x...x..." },
            { K,  "o.....o.o. o.....o.o." },
            { S,  "....o....o ....o....o" } });
        addInMeter(v, jazz, "12/8 Slow Blues", 6, "12/8", F::Toms, 8, 0, {
            { K,  "x.....x..x.. x.....x..x.." },
            { S,  "...x.....x.. ...x.....x.." },
            { RD, "xxxxxxxxxxxx xxxxxxxxxxxx" } });

        return v;
    }
}

const std::vector<Style>& all()
{
    static const std::vector<Style> styles = build();
    return styles;
}

std::vector<std::string> categories()
{
    std::vector<std::string> list;
    for (const auto& s : all())
        if (std::find(list.begin(), list.end(), s.category) == list.end())
            list.push_back(s.category);
    return list;
}

std::vector<std::string> problems()
{
    auto list = problemList();
    std::set<std::string> names;
    for (const auto& s : all())
    {
        if (!names.insert(s.name).second)
            list.push_back("two styles are called " + s.name);
        for (int part = 0; part < kParts; ++part)
        {
            const auto& p = s.parts[static_cast<size_t>(part)];
            if (!p.hasHits())
                list.push_back(s.name + " / " + kPartNames[static_cast<size_t>(part)] + " is empty");
            const int bar = p.stepsPerBar * s.beatsPerBar / 4;
            if (p.steps < DrumPattern::kMinSteps || p.steps > DrumPattern::kMaxSteps || p.steps % bar != 0)
                list.push_back(s.name + " / " + kPartNames[static_cast<size_t>(part)] + " is " + std::to_string(p.steps) + " steps");
        }
    }
    return list;
}
}
