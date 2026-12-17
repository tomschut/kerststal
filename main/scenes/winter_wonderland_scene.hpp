// Button 3: André van Duin - Walking in a Winter Wonderland (De Derde Kerstdag Medley, SD 003.mp3, 33.5 s clip)
// A pink "candyfloss" winter: pink, mint, silver and lilac on a purple night. Its own signature:
// a sleigh with bells rides round the whole stal along the strip (up the right side, over the
// roof, down the left side, along the bottom), faster in the build-up. Pink waves roll over the
// roof on the beat, frost creeps over it on "ijs op de ruiten", all parts turn pink together on
// "samen" and pink/mint fireworks go off on "winterwonderland" (see docs/lyrics_light_plan.md).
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

    const Rgb night { 25, 0, 45 }, pink { 255, 30, 140 }, rose { 255, 110, 180 }, mint { 0, 255, 160 };
    const Rgb silver { 200, 215, 255 }, lilac { 150, 60, 255 }, frost { 170, 220, 255 };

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

        // Frame: purple night, pinker as the song builds
        frameFill(mix(night, lilac, 0.35f * ramp(t, BUILD_LINE, SAMEN) + 0.3f * together), (0.45f + pulse) * in * out);
        // Front: soft silver-ice, gently breathing
        zeach(zones::FRONT, [&](int i, float u) {
            float w = 0.5f + 0.5f * sinf(2.0f * (float)M_PI * (u - (float)t / 6000.0f));
            px(i, mix(silver, frost, w), (0.3f + 0.15f * w + pulse) * in * out);
        });

        // Snow on the two verticals: pink-white flakes, frosty from "ijs"
        Rgb flake = mix(mix(rose, silver, 0.5f), frost, ramp(t, IJS, RUITEN));
        snowfall(t, flake, night, (0.5f + 0.5f * in) * out, t < BUILD_LINE ? 2600 : 1600);

        // Tree: mint and silver lights with a pink one now and then, moving on every 4 beats
        float tree = 0.85f * ramp(t, 0, KINDEREN + 2500);
        int swap = beatIndex(t, FIRST_BEAT_MS, BEAT_MS * 4);
        zeach(zones::TREE, [&](int i, float) {
            int k = ((i + swap) % 3 + 3) % 3;
            const Rgb& c = k == 0 ? mint : (k == 1 ? silver : pink);
            px(i, c, (tree * (k == 2 ? 0.8f : 0.7f) + pulse) * out);
        });

        // Snowman: a band of silver, mint and lilac turning round him (faster as the song builds);
        // two mint "eyes" on "ogen"; he rings along with every bim and bam
        float eyes = hit(t, OGEN, 1800);
        float ring = bell(t, BIM) + bell(t, BAM);
        float lap = 3000.0f - 1500.0f * ramp(t, BUILD_LINE, SAMEN);
        zeach(zones::SNOWMAN, [&](int i, float u) {
            float d = fmodf(u - (float)t / lap + 10.0f, 1.0f); // 0 at the head of the band
            float band = d < 0.4f ? 1.0f - d / 0.4f : 0.0f;
            Rgb c = mix(lilac, mix(mint, silver, band), band);
            bool eye = (i == zones::SNOWMAN.from + zones::SNOWMAN.len() / 3) || (i == zones::SNOWMAN.from + 2 * zones::SNOWMAN.len() / 3);
            if (eye)
                c = mix(c, mint, eyes);
            c = mix(c, silver, std::min(1.0f, ring));
            float k = (0.25f + 0.6f * band) * ramp(t, 0, 2500) + (eye ? eyes : 0.0f) + 0.6f * ring + pulse;
            px(i, c, std::min(1.0f, k) * out);
        });
        fastRise(zones::SNOWMAN);
        zfill(zones::GROUND_SNOWMAN, silver, (0.3f + 0.5f * pulse + 0.3f * together) * in * out);

        // Roof: from the winter line pink waves roll over it, one per two beats; from "ijs" frost
        // creeps in from both edges to the middle
        float waves = ramp(t, BELLS_LINE - 300, BELLS_LINE + 1000);
        float frozen = ramp(t, IJS - 100, RUITEN);
        float ph = beatPhase(t, FIRST_BEAT_MS, BEAT_MS * 2);
        zeach(zones::ROOF, [&](int i, float u) {
            float d = fabsf(u - ph);
            float w = d < 0.15f ? 0.5f + 0.5f * cosf((float)M_PI * d / 0.15f) : 0.0f;
            Rgb c = mix(night, mix(lilac, w > 0.7f ? pink : frost, w), 0.4f + 0.6f * waves);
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
        // The rink rings along with the bell: pink on bim, mint on bam
        zadd(zones::ICE, pink, 0.8f * bell(t, BIM));
        zadd(zones::ICE, mint, 0.8f * bell(t, BAM));
        fastRise(zones::ICE);

        // Nativity: pink and lilac drifting slowly through it, brighter on "samen"
        zeach(zones::NATIVITY, [&](int i, float u) {
            float w = 0.5f + 0.5f * sinf(2.0f * (float)M_PI * (u - (float)t / 5000.0f));
            px(i, mix(lilac, frost, w), (0.4f + 0.2f * ramp(t, BUILD_LINE, SAMEN) + 0.3f * together) * in * out);
        });

        // The sleigh with bells: from "winter" it rides round the whole stal
        if (t >= WINTER - 200)
            sleigh(t, ramp(t, WINTER - 200, WINTER + 600) * out);

        // Bim bam: a bell swinging. Bim rings the left side (left vertical and the left end of the
        // roof), bam the right side (right vertical and the right end of the roof). The roof runs
        // from right (50) to left (135).
        float bim = bell(t, BIM), bam = bell(t, BAM);
        if (bim > 0.01f) {
            zadd(zones::LEFT, silver, bim);
            zadd(zones::ROOF_BACK, silver, 0.8f * bim);
            fastRise(zones::LEFT);
            fastRise(zones::ROOF_BACK);
        }
        if (bam > 0.01f) {
            zadd(zones::RIGHT, Rgb(255, 170, 40), bam);
            zadd(zones::ROOF_DIAGONAL, Rgb(255, 170, 40), 0.8f * bam);
            fastRise(zones::RIGHT);
            fastRise(zones::ROOF_DIAGONAL);
        }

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

        // Oma (grandma, swaying along): lit soft pink-white at full brightness all song
        zfill(zones::GRANDMA, mix(rose, Rgb(255, 240, 230), 0.6f), in * out);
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

    // A burst on every beat at a random spot in one of the parts, expanding and fading over three beats
    void fireworks(int t, float k)
    {
        const Rgb palette[] = { pink, mint, lilac, silver, rose };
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
