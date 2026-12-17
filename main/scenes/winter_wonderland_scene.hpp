// Button 3: André van Duin - Walking in a Winter Wonderland (De Derde Kerstdag Medley, SD 003.mp3, 33.5 s clip)
// The joyful one (Snowman is the mellow, cosy one): a fair in all the candy colours (pink, orange,
// yellow, mint, sky blue, lilac) with lots of movement on the beat. Balloons rise up the verticals,
// a rainbow ribbon glides along the bottom, the tree's lights move on through the colours, the
// rink turns like a carousel. Its signature: a sleigh with bells rides round the whole stal along
// the strip, faster in the build-up. Coloured waves roll over the roof on the beat, frost creeps
// over it on "ijs op de ruiten", all parts turn pink together on "samen" and fireworks go off on
// "winterwonderland" (see docs/lyrics_light_plan.md).
// Music: ~132 bpm (beat 453 ms, first beat ~0.09 s); level builds to its loudest at 28.5-32 s.
// Word times from a word-level transcription.
#ifndef WINTER_WONDERLAND_SCENE_HPP
#define WINTER_WONDERLAND_SCENE_HPP

#include "esp_log.h"
#include "show_scene.hpp"

class WinterWonderlandScene : public ShowScene {
public:
    using ShowScene::ShowScene;

    void play() override
    {
        ESP_LOGI("WinterWonderlandScene", "Playing Winter Wonderland");
        AngelServo& angel = motors.getAngel();
        AngelServo& armL = motors.getArm(0);
        AngelServo& armR = motors.getArm(1);
        auto draw = [&](int t) { frame(t); };
        startSong(TRACK_WINTER_WONDERLAND, 1.2f); // 20 % louder than the other songs

        // "De kinderen...": slow and dreamy
        snowmanTo(15, 2000);
        iceTrackTo(40, 2500);
        angel.moveTo(30, 2500);
        // Grandma puts her hands up and sways along like at a ballad, all song: slowly, one sway
        // per 8 beats, both arms leaning the same way (the right arm half a sway behind the left,
        // so when one goes up the other goes down)
        armL.bob(SWAY_LO, SWAY_HI, BEAT_MS * 8);
        runUntil(BEAT_MS * 4, draw);
        armR.bob(SWAY_LO, SWAY_HI, BEAT_MS * 8);
        runUntil(BELLS_LINE, draw);

        // The winter: the angel floats
        angel.bob(5, 95, BEAT_MS * 8);
        runUntil(OUTSIDE_LINE, draw);

        // "Kom mee naar buiten": livelier
        snowmanTo(35, 1500);
        iceTrackTo(55, 1500);
        runUntil(BUILD_LINE, draw);

        // "Kleed je goed aan, dan kunnen we gaan": build-up, the angel rises
        angel.moveTo(85, 3000);
        iceTrackTo(70, 2500);
        runUntil(SAMEN, draw);

        // "Samen door het winterwonderland": everything at its liveliest
        snowmanTo(70, 800);
        angel.bob(0, 100, BEAT_MS * 8);
        runUntil(SKATERS_STOP, draw);
        iceTrackTo(0, 1000); // the skaters stop about 4 s before the end
        runUntil(FADE_MS, draw);

        // Fade out with the song
        snowmanTo(0, END_MS - FADE_MS);
        angel.park(2500);
        armL.park(2500);
        armR.park(2500);
        runUntil(END_MS, draw);

        stop();
    }

private:
    static constexpr int FIRST_BEAT_MS = 90;
    static constexpr int BEAT_MS = 453;
    static constexpr float SWAY_LO = 65, SWAY_HI = 95; // grandma's arms: up, swaying between these

    // Line starts and sung words (ms)
    static constexpr int KINDEREN = 720, OGEN = 5220;
    static constexpr int BELLS_LINE = 7620, WINTER = 11520, GOED = 13900;
    static constexpr int OUTSIDE_LINE = 14360, BUITEN = 16980, IJS = 18940, RUITEN = 20600;
    static constexpr int BUILD_LINE = 21520, GAAN = 24820;
    static constexpr int SAMEN = 25620, WONDERLAND = 27740;
    static constexpr int FADE_MS = 32500, END_MS = 33500;
    static constexpr int SKATERS_STOP = 29500;

    // "Bim bam" in the backing vocals (found by transcribing short pieces of the song). Every time it
    // is one set, bim-bam-bim-bam: BIM_TO_BAM_MS from a bim to its bam, BAM_TO_BIM_MS from that bam to
    // the next bim (a little more room). The set starts (first bim) were measured. Bim rings the left
    // side of the stal, bam the right.
    static constexpr int BIM_TO_BAM_MS = 680, BAM_TO_BIM_MS = 1000;
    static constexpr int BIM[] = { 11000, 12680, 15240, 16920, 18700, 20380, 21520, 23200, 29140, 30820, 31620, 33300 };
    static constexpr int BAM[] = { 11680, 13360, 15920, 17600, 19380, 21060, 22200, 23880, 29820, 31500, 32300, 33980 };
    static constexpr int BAM_DELAY_MS = 120; // the bam lights up this much after its measured time

    const Rgb night { 25, 0, 45 }, pink { 255, 30, 140 }, rose { 255, 110, 180 }, mint { 0, 255, 160 };
    const Rgb silver { 200, 215, 255 }, lilac { 150, 60, 255 }, frost { 170, 220, 255 };
    const Rgb orange { 255, 110, 0 }, yellow { 255, 200, 0 }, sky { 0, 150, 255 };

    // The candy palette: this song's own identity, all the colours of a fair (Snowman stays mellow
    // and wintry). candy(x): smooth loop through the six colours, x grows forever (1 = once round).
    const Rgb candyColours[6] = { pink, orange, yellow, mint, sky, lilac };
    Rgb candy(float x) const
    {
        float h = (x - floorf(x)) * 6.0f;
        int a = (int)h;
        float f = h - a;
        f = f * f * (3.0f - 2.0f * f);
        return mix(candyColours[a % 6], candyColours[(a + 1) % 6], f);
    }
    float beats(int t) const { return (float)(t - FIRST_BEAT_MS) / BEAT_MS; } // song time in beats

    // The sleigh's route: the strip from the bottom of the right vertical (43) up, over the roof,
    // down the left vertical, behind the tree, along the bottom, through the tree and the ice rink to 217
    static constexpr int ROUTE_FROM = 43, ROUTE_TO = zones::ICE.to;
    static constexpr float ROUTE_LEN = ROUTE_TO - ROUTE_FROM + 1;

    const Zone parts[4] = { zones::ROOF, zones::TREE, zones::SNOWMAN, zones::ICE };

    float onBeat(int t) const { return expf(-4.0f * beatPhase(t, FIRST_BEAT_MS, BEAT_MS)); }

    // Sleigh position along the route (LEDs from ROUTE_FROM): a lap per 16 beats, per 8 in the build-up
    float sleighPos(int t) const
    {
        float slow = ROUTE_LEN / (BEAT_MS * 16.0f), fast = ROUTE_LEN / (BEAT_MS * 8.0f);
        float d = slow * (std::min(t, BUILD_LINE) - WINTER) + fast * std::max(0, t - BUILD_LINE);
        return fmodf(d + ROUTE_LEN * 10.0f, ROUTE_LEN);
    }

    void frame(int t)
    {
        clear();
        float out = 1.0f - ramp(t, FADE_MS, END_MS);
        float together = ramp(t, SAMEN - 100, SAMEN + 300); // "samen": all parts pink together
        float build = window(t, BUILD_LINE, SAMEN, 300) * ramp(t, BUILD_LINE, SAMEN);
        float pulse = 0.25f * build * onBeat(t); // gentle beat pulse in the build-up
        float in = ramp(t, 0, 2000);

        // Verticals and behind the tree: candy-coloured balloons rising up, a new one on every beat
        balloons(t, (0.8f + pulse) * in * out);

        // Front and right front: a rainbow ribbon gliding along the bottom, one colour step per beat
        Zone row { zones::FRONT.from, zones::RIGHT_FRONT.to };
        zeach(row, [&](int i, float u) {
            px(i, candy(u * 1.5f - beats(t) / 6.0f), (0.45f + pulse + 0.2f * together) * in * out);
        });

        // Tree: lights in all six candy colours, every light moving on one colour every two beats
        // (every beat in the build-up), softly crossing over
        float tree = 0.85f * ramp(t, 0, KINDEREN + 2500);
        float step = t < BUILD_LINE ? beats(t) / 2.0f : beats(BUILD_LINE) / 2.0f + beats(t) - beats(BUILD_LINE);
        zeach(zones::TREE, [&](int i, float) {
            px(i, candy((i + step) / 6.0f), (tree * 0.8f + pulse) * out);
        });

        // Snowman: a band of silver, mint and lilac turning round him (faster as the song builds);
        // two mint "eyes" on "ogen"; he rings along with every bim and bam
        float eyes = hit(t, OGEN, 1800);
        float lap = 3000.0f - 1500.0f * ramp(t, BUILD_LINE, SAMEN);
        zeach(zones::SNOWMAN, [&](int i, float u) {
            float d = fmodf(u - (float)t / lap + 10.0f, 1.0f); // 0 at the head of the band
            float band = d < 0.4f ? 1.0f - d / 0.4f : 0.0f;
            Rgb c = candy(u + (float)t / 8000.0f); // the whole rainbow round him, drifting
            bool eye = (i == zones::SNOWMAN.from + zones::SNOWMAN.len() / 3) || (i == zones::SNOWMAN.from + 2 * zones::SNOWMAN.len() / 3);
            if (eye)
                c = mix(c, mint, eyes);
            float k = (0.4f + 0.5f * band) * ramp(t, 0, 2500) + (eye ? eyes : 0.0f) + pulse;
            px(i, c, std::min(1.0f, k) * out);
        });
        nudge(zones::SNOWMAN, std::min(1.0f, bellGlow(t, BIM) + bellGlow(t - BAM_DELAY_MS, BAM))); // he rings along: brighter on every bim and bam
        fastRise(zones::SNOWMAN);
        // Ground snowman: changing colour along the candy palette, once round in 12 beats
        zeach(zones::GROUND_SNOWMAN, [&](int i, float u) {
            px(i, candy(beats(t) / 12.0f + u * 0.3f), (0.45f + 0.5f * pulse + 0.3f * together) * in * out);
        });

        // Roof: from the winter line pink waves roll over it, one per two beats; from "ijs" frost
        // creeps in from both edges to the middle
        float waves = ramp(t, BELLS_LINE - 300, BELLS_LINE + 1000);
        float frozen = ramp(t, IJS - 100, RUITEN);
        float ph = beatPhase(t, FIRST_BEAT_MS, BEAT_MS * 2);
        zeach(zones::ROOF, [&](int i, float u) {
            float d = fabsf(u - ph);
            float w = d < 0.15f ? 0.5f + 0.5f * cosf((float)M_PI * d / 0.15f) : 0.0f;
            // every wave in the next candy colour, on a soft rainbow
            Rgb waveColour = candy(floorf(beats(t) / 2.0f) / 6.0f);
            Rgb c = mix(mix(night, candy(u - (float)t / 20000.0f), 0.6f), waveColour, w);
            c = mix(night, c, 0.4f + 0.6f * waves);
            float k = 0.3f + 0.6f * waves * w;
            float edge = std::min(u, 1.0f - u) * 2.0f; // 0 at the edges, 1 in the middle
            if (edge < frozen) {
                c = mix(frost, rose, 0.25f + 0.25f * w);
                k = 0.55f + 0.3f * w;
            }
            px(i, c, (k + pulse) * out);
        });

        // Ice: a carousel, unlike the dark rink with two skaters of the Snowman song: the whole rink
        // filled with soft pink, lilac and mint that turn slowly round it (once per 8 beats); from
        // "buiten" it turns twice as fast and gets brighter
        float outside = ramp(t, BUITEN - 200, BUITEN + 800);
        float turn = (float)(t - FIRST_BEAT_MS + std::max(0, t - BUITEN)) / (BEAT_MS * 8);
        zeach(zones::ICE, [&](int i, float u) {
            float h = fmodf(u - turn + 10.0f, 1.0f) * 3.0f; // 0..3: pink -> lilac -> mint -> pink
            Rgb c = h < 1.0f ? mix(pink, lilac, h) : (h < 2.0f ? mix(lilac, mint, h - 1.0f) : mix(mint, pink, h - 2.0f));
            px(i, c, (0.3f + 0.35f * outside + pulse) * in * out);
        });
        // The rink rings along with the bell: brighter on every bim and bam
        nudge(zones::ICE, std::min(1.0f, bellGlow(t, BIM) + bellGlow(t - BAM_DELAY_MS, BAM)));

        // Nativity: pink and lilac drifting slowly through it, brighter on "samen"
        zeach(zones::NATIVITY, [&](int i, float u) {
            float w = 0.5f + 0.5f * sinf(2.0f * (float)M_PI * (u - (float)t / 5000.0f));
            px(i, candy(u * 0.5f + (float)t / 10000.0f), (0.4f + 0.15f * w + 0.2f * ramp(t, BUILD_LINE, SAMEN) + 0.3f * together) * in * out);
        });

        // The sleigh with bells: from "winter" it rides round the whole stal
        if (t >= WINTER - 200)
            sleigh(t, ramp(t, WINTER - 200, WINTER + 600) * out);

        // Bim bam: a bell swinging. Bim rings the left side (left vertical and the left end of the
        // roof), bam the right side (right vertical and the right end of the roof). The roof runs
        // from right (50) to left (135).
        // Just a nudge in brightness: the colours stay, they light up to full brightness on the bell.
        float bim = bellGlow(t, BIM), bam = bellGlow(t - BAM_DELAY_MS, BAM);
        nudge(zones::LEFT, bim);
        nudge(zones::ROOF_BACK, bim);
        nudge(zones::RIGHT, bam);
        nudge(zones::ROOF_DIAGONAL, bam);

        // "...dan kunnen we gaan": a pink sweep from the roof down to the ice
        if (t >= GAAN - 60 && t < GAAN + 900) {
            float head = (float)(t - GAAN) / 700.0f * 4.0f;
            for (int p = 0; p < 4; ++p) {
                float d = head - p;
                if (d >= 0.0f && d < 1.0f)
                    zadd(parts[p], rose, 1.0f - d);
            }
        }

        // "Samen": all four parts pink at once, settling to a soft glow
        if (together > 0.0f) {
            float k = together * (0.4f + 0.4f * hit(t, SAMEN, 1200)) * out;
            for (const Zone& z : parts)
                zadd(z, mix(lilac, silver, 0.4f), k);
        }

        // "Winterwonderland": pink, mint, lilac and silver fireworks, a burst on every beat
        if (t >= WONDERLAND - 100)
            fireworks(t, ramp(t, WONDERLAND - 100, WONDERLAND + 200) * out);

        // Jesus glows all song; the kings join on "samen"
        jesus(t, (0.35f + 0.4f * together) * out);
        kings(t, (0.15f + 0.2f * ramp(t, BUILD_LINE, SAMEN) + 0.55f * together) * out);

        // Oma (grandma, swaying along): soft pink-white, bright all song; a spotlight that follows
        // her arms: the higher they are, the brighter and whiter
        float spot = omaArmsUp();
        zfill(zones::GRANDMA, mix(mix(rose, Rgb(255, 240, 230), 0.5f), Rgb(255, 245, 240), spot), (0.75f + 0.25f * spot) * in * out);
        keepColour(zones::GRANDMA);
    }

    // How much a bell rings now (0..1) for a list of strike times: quick strike, dies away in ~0.9 s
    template <size_t N> static float bell(int t, const int (&at)[N])
    {
        float b = 0.0f;
        for (int a : at)
            b = std::max(b, hit(t, a, 450));
        return b;
    }
    // The same strikes as a glow for the brightness nudge: up in 150 ms, held 100 ms, then dying
    // away over ~800 ms. Slow enough to get through the 500 ms fade limiter and be seen.
    template <size_t N> static float bellGlow(int t, const int (&at)[N])
    {
        float b = 0.0f;
        for (int a : at) {
            int d = t - a;
            if (d < -150 || d > 1200)
                continue;
            float g = d < 0 ? 1.0f + d / 150.0f : (d < 100 ? 1.0f : expf(-(d - 100) / 300.0f));
            b = std::max(b, g);
        }
        return b;
    }

    // A pink sleigh: bright head, a trail fading from pink to lilac with silver bells in it
    void sleigh(int t, float k)
    {
        float head = sleighPos(t);
        const float len = 14.0f;
        for (int j = 0; j < (int)ROUTE_LEN; ++j) {
            float d = head - j;
            if (d < 0)
                d += ROUTE_LEN;
            if (d >= len)
                continue;
            float fade = 1.0f - d / len;
            bool bell = d > 1.5f && fmodf(d, 3.0f) < 0.8f;
            Rgb c = d < 1.5f ? Rgb(255, 200, 230) : (bell ? silver : mix(lilac, pink, fade));
            add(ROUTE_FROM + j, c, k * (bell ? 0.9f : 1.0f) * fade);
        }
        fastRise(Zone { ROUTE_FROM, ROUTE_TO });
    }

    // Bell nudge: every LED of the zone goes towards its own colour at full brightness (brightest
    // channel 255), all the way for k = 1. Only brightness changes, never the colour; dim LEDs get
    // the biggest jump. Dark LEDs (nothing drawn) get a soft white.
    void nudge(const Zone& z, float k)
    {
        if (k <= 0.01f)
            return;
        zeach(z, [&](int i, float) {
            Rgb c = strip.getColor(i);
            float m = std::max({ (float)std::get<0>(c), (float)std::get<1>(c), (float)std::get<2>(c) });
            if (m < 8.0f) {
                add(i, Rgb(255, 240, 230), 0.6f * k);
                return;
            }
            px(i, c, 1.0f + (255.0f / m - 1.0f) * k);
        });
    }

    // Balloons rising up the verticals and behind the tree: a new one on every beat, each in the next
    // candy colour, taking 4 beats to rise; a soft rainbow glow behind them
    void balloons(int t, float k)
    {
        auto draw = [&](const Zone& z, bool topIsFrom, float offset) {
            zeach(z, [&](int i, float u) {
                float h = topIsFrom ? 1.0f - u : u; // 0 at the bottom .. 1 at the top
                float b = beats(t) + offset;
                Rgb c = mix(night, candy(h * 0.5f + b / 24.0f), 0.5f);
                float level = 0.3f;
                for (int n = 0; n < 4; ++n) { // the balloons now on their way up
                    float launched = floorf(b) - n;
                    float pos = (b - launched) / 4.0f; // 0..1 up the zone
                    float d = fabsf(h - pos * 1.2f + 0.1f) / 0.22f;
                    if (d < 1.0f) {
                        float w = 0.5f + 0.5f * cosf((float)M_PI * d);
                        c = mix(c, candyColours[((int)launched % 6 + 6) % 6], w);
                        level = std::max(level, 0.3f + 0.7f * w);
                    }
                }
                px(i, c, level * k);
            });
            fastRise(z);
        };
        draw(zones::LEFT, true, 0.0f);   // 136 at the top
        draw(zones::RIGHT, false, 0.5f); // 49 at the top; half a beat later
        draw(zones::BEHIND_TREE, false, 0.25f);
    }

    // A burst on every beat at a random spot in one of the parts, expanding and fading over three beats
    void fireworks(int t, float k)
    {
        const Rgb palette[] = { pink, mint, yellow, sky, orange };
        int beat = beatIndex(t, FIRST_BEAT_MS, BEAT_MS);
        for (int b = beat - 2; b <= beat; ++b) {
            if (b < 0)
                continue;
            float age = (float)(t - (FIRST_BEAT_MS + b * BEAT_MS)) / BEAT_MS; // 0..3
            const Zone& z = parts[hash(b, 76) % 4];
            int centre = z.from + (int)(hash(b, 77) % (uint32_t)z.len());
            float radius = 1.0f + age * (z.len() > 40 ? 6.0f : 3.0f);
            float level = (1.0f - age / 3.0f) * k;
            const Rgb& c = palette[hash(b, 78) % 5];
            for (int d = -(int)radius; d <= (int)radius; ++d) {
                int i = centre + d;
                if (i >= z.from && i <= z.to)
                    add(i, c, level * (1.0f - fabsf((float)d) / (radius + 1.0f)));
            }
            fastRise(z);
        }
    }
};

#endif // WINTER_WONDERLAND_SCENE_HPP
