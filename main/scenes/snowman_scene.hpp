// Button 1: Sia - Snowman (SD 001.mp3, 32.0 s clip)
// A love song to a snowman. The turning snowman is the star: it is lit in colour the whole song.
// Everything moves smoothly (no random twinkles): snow drifts down the roof, skaters glide over
// the ice, the chorus sends waves over the stal. Each sung word lights its own part
// (see docs/lyrics_light_plan.md).
// Music: ~70 bpm in the swaying feel (beat 859 ms, first beat ~0.72 s). Word times from a
// word-level transcription of the clip.
#ifndef SNOWMAN_SCENE_HPP
#define SNOWMAN_SCENE_HPP

#include "esp_log.h"
#include "show_scene.hpp"

class SnowmanScene : public ShowScene {
public:
    using ShowScene::ShowScene;

    void play() override
    {
        ESP_LOGI("SnowmanScene", "Playing Snowman");
        AngelServo& angel = motors.getAngel();
        AngelServo& armL = motors.getArm(0);
        AngelServo& armR = motors.getArm(1);
        auto draw = [&](int t) { frame(t); };
        startSong(TRACK_SNOWMAN);

        // "I want you to know...": the snowman starts turning right away
        angel.moveTo(30, 2500);
        snowmanTo(15, 2000);
        runUntil(HOME_LINE, draw);

        // "my home for all seasons": the angel rises
        angel.moveTo(60, 2500);
        runUntil(ZERO_LINE, draw);

        // Chorus "let's go below zero": livelier; the skaters set off and grandma puts her hands up
        // and sways along, like at a ballad, on the song's sway: one left-right per two sways, both
        // arms leaning the same way (the right arm half a cycle behind the left)
        snowmanTo(30, 1500);
        iceTrackTo(55, 2000);
        angel.bob(50, 100, SWAY_MS * 2);
        armL.bob(ARM_SWAY_LO, ARM_SWAY_HI, SWAY_MS * 2);
        runUntil(ZERO_LINE + SWAY_MS, draw);
        armR.bob(ARM_SWAY_LO, ARM_SWAY_HI, SWAY_MS * 2);
        runUntil(CRY_LINE, draw);

        // "please don't cry": calmer, but the snowman and the skaters keep going
        snowmanTo(22, 2500);
        iceTrackTo(40, 2500);
        runUntil(SNOWMAN_LINE, draw);

        // "my snowman and me": the angel and grandma come to rest; the snowman and the skaters
        // keep turning to the very end and only stop as the music fades
        angel.moveTo(0, 4000);
        armL.park(4000);
        armR.park(4000);
        runUntil(FADE_MS, draw);
        snowmanTo(0, END_MS - FADE_MS);
        iceTrackTo(0, END_MS - FADE_MS);
        runUntil(END_MS, draw);

        stop();
    }

private:
    static constexpr int FIRST_BEAT_MS = 720;
    static constexpr int BEAT_MS = 859;
    static constexpr int SWAY_MS = BEAT_MS * 2; // one sway = two beats
    static constexpr float ARM_SWAY_LO = 65, ARM_SWAY_HI = 95; // grandma's arms: up, swaying between these

    // Line starts and sung words (ms)
    static constexpr int SNOW = 5240;
    static constexpr int HOME_LINE = 7240, HOME1 = 8760, HOME2 = 9520, SEASONS = 10360;
    static constexpr int GO_LINE = 10740, GO = 13880;
    static constexpr int ZERO_LINE = 14240, ZERO = 15320, SUN = 17260;
    static constexpr int FOREVER = 18720, FUN = 20660;
    static constexpr int NORTH = 22360;
    static constexpr int CRY_LINE = 24480, CRY = 25140, CHRISTMAS = 26680;
    static constexpr int SNOWMAN_LINE = 27740, SNOWMAN_WORD = 28380, ME = 30040;
    static constexpr int FADE_MS = 30800, END_MS = 32050;

    static constexpr float BACKGROUND = 0.6f; // level of everything but the snowman

    const Rgb night { 10, 25, 90 }, deep { 30, 0, 90 }, white { 220, 230, 255 }, ice { 0, 120, 255 };
    const Rgb cyan { 0, 200, 220 }, lilac { 150, 60, 255 }, pink { 255, 60, 160 };
    const Rgb warm { 255, 120, 30 }, gold { 255, 170, 50 }, pine { 0, 140, 40 };
    const Rgb aurora1 { 0, 220, 100 }, aurora2 { 120, 0, 255 };

    // Soft bump 0..1 around 0 with the given width (u units)
    static float bump(float d, float width)
    {
        d = fabsf(d) / width;
        return d >= 1.0f ? 0.0f : 0.5f + 0.5f * cosf((float)M_PI * d);
    }
    // Distance on a loop of length 1
    static float loopDist(float a, float b)
    {
        float d = fabsf(fmodf(a - b + 10.0f, 1.0f));
        return std::min(d, 1.0f - d);
    }

    void frame(int t)
    {
        clear();
        float out = 1.0f - ramp(t, FADE_MS, END_MS);
        float in = 0.3f + 0.7f * ramp(t, 0, 1500);
        float chorus = window(t, ZERO, SUN, 400);  // "below zero ... from the sun"
        float north = window(t, NORTH - 400, CRY, 800);
        float sway = 0.5f + 0.5f * cosf(2.0f * (float)M_PI * beatPhase(t, FIRST_BEAT_MS, SWAY_MS));
        float swayPos = (float)(t - FIRST_BEAT_MS) / (SWAY_MS * 2); // one wave per two sways
        // From "don't cry" everything but the tree and the snowman steps back
        float hush = 1.0f - 0.6f * ramp(t, CRY, CHRISTMAS);
        float alone = ramp(t, SNOWMAN_WORD - 200, SNOWMAN_WORD + 800); // "my snowman": the rest fades
        // The rest of the stal stays a step back all song, so the snowman and his ring stand out
        float rest = BACKGROUND * hush * (1.0f - 0.8f * alone) * out;

        // Frame: a slow colour wave night blue -> lilac; cyan in the chorus
        float wave = 0.5f + 0.5f * sinf((float)t / 2500.0f);
        Rgb frameColour = mix(mix(night, lilac, wave * 0.5f), cyan, chorus);
        frameColour = mix(frameColour, warm, 0.6f * window(t, SEASONS, GO_LINE, 500));
        frameFill(frameColour, (0.45f + 0.35f * sway * ramp(t, ZERO_LINE, ZERO)) * in * rest);

        // Front (bottom): always white, only the brightness moves: a slow soft wave along it,
        // breathing with the sway in the chorus, brighter on "Christmas" and for "my snowman and me"
        float frontLevel = 0.10f + 0.04f * sway * ramp(t, ZERO_LINE, ZERO) + 0.05f * ramp(t, CHRISTMAS - 200, CHRISTMAS + 800);
        zeach(zones::FRONT, [&](int i, float u) {
            float w = 0.5f + 0.5f * sinf(2.0f * (float)M_PI * (u - (float)t / 5000.0f));
            px(i, Rgb(255, 240, 220), (frontLevel + 0.06f * w) * in * hush * out);
        });
        keepColour(zones::FRONT);

        // Nativity (left back): colours drifting slowly through it, candle amber -> rose -> lilac
        // -> ice blue and back, once round in 12 s, a little ahead at one end than the other;
        // brighter on each "home", golden and bright on "Christmas", and it stays on (gently) next
        // to the snowman at the end
        float home = 0.15f * ramp(t, HOME1 - 100, HOME1 + 500) + 0.15f * ramp(t, HOME2 - 100, HOME2 + 500);
        float xmas = ramp(t, CHRISTMAS - 200, CHRISTMAS + 800);
        const Rgb drift[4] = { Rgb(255, 120, 25), pink, lilac, ice };
        float level = (0.3f + home + 0.4f * xmas) * in * out;
        zeach(zones::NATIVITY, [&](int i, float u) {
            float h = fmodf((float)t / 12000.0f + 0.25f * u, 1.0f) * 4.0f; // 0..4 round the 4 colours
            int a = (int)h;
            float f = h - a;
            f = f * f * (3.0f - 2.0f * f); // ease between colours
            Rgb c = mix(mix(drift[a % 4], drift[(a + 1) % 4], f), gold, xmas);
            float breathe = 0.85f + 0.15f * sinf(2.0f * (float)M_PI * ((float)t / 3500.0f + u * 0.5f));
            px(i, c, level * breathe);
        });
        // Jesus glows softly all song, brightest on "Christmas"; the kings come to him on "Christmas"
        jesus(t, (0.35f + 0.5f * xmas) * in * out);
        kings(t, (0.12f + 0.7f * xmas) * in * out);

        // Snow falling down the two verticals from "snow", faster in the chorus
        float snowing = ramp(t, SNOW - 500, SNOW + 1500);
        if (snowing > 0.0f)
            snowfall(t, mix(white, cyan, chorus), mix(frameColour, night, snowing), (0.5f + 0.5f * snowing) * in * rest,
                chorus > 0.5f ? 1600 : 2600);

        roof(t, chorus, north, swayPos, in * rest);
        tree(t, sway, BACKGROUND * out);
        snowman(t, sway, swayPos, chorus, out);
        iceRink(t, chorus, sway, in * rest);

        // Snowman on the ground: "me", warm next to the cold snowman
        float me = ramp(t, ME - 200, ME + 700);
        zfill(zones::GROUND_SNOWMAN, mix(mix(lilac, white, 0.4f), warm, me), (0.3f * in * hush + 0.7f * me) * out);

        // "fun": a bright wave of white that runs once over the whole stal
        float fun = (float)(t - FUN) / 1200.0f; // 0..1
        if (fun > 0.0f && fun < 1.0f)
            for (int i = 0; i < n(); ++i)
                add(i, white, 0.8f * bump((float)i / n() - fun, 0.15f) * out);

        // Oma (grandma, swaying along): warm white, bright all song; a spotlight that follows her
        // arms: the higher they are, the brighter and whiter
        float spot = omaArmsUp();
        zfill(zones::GRANDMA, mix(Rgb(255, 200, 150), Rgb(255, 245, 235), spot), (0.75f + 0.25f * spot) * in * out);
        keepColour(zones::GRANDMA);
    }

    // Roof: snow drifts down the diagonal and along front and back; ice blue on "zero";
    // a northern light on "North Pole"
    void roof(int t, float chorus, float north, float swayPos, float k)
    {
        float snowing = ramp(t, SNOW - 500, SNOW + 1500);
        zeach(zones::ROOF, [&](int i, float u) {
            // Flakes: soft white blobs travelling along the roof, 6 of them, drifting slowly
            float flakes = 0.0f;
            for (int f = 0; f < 6; ++f)
                flakes = std::max(flakes, bump(loopDist(u, f / 6.0f + t / 9000.0f), 0.035f));
            Rgb c = mix(night, white, flakes * snowing);
            // Chorus: ice blue with a cyan wave rolling over the roof on the sway
            float w = bump(loopDist(u, swayPos), 0.18f);
            c = mix(c, mix(ice, cyan, w), chorus);
            // North Pole: green/purple bands slowly moving
            float a = 0.5f + 0.5f * sinf(2.0f * (float)M_PI * (u * 2.0f - (t - NORTH) / 3000.0f));
            c = mix(c, mix(aurora1, aurora2, a), north);
            float level = 0.45f + 0.5f * flakes * snowing + 0.4f * chorus * (0.6f + 0.4f * w) + 0.4f * north;
            px(i, c, std::min(level, 1.0f) * k);
        });
    }

    // Tree: green with gold lights that warm up on each "home", breathe with the sway,
    // all gold on "Christmas"
    void tree(int t, float sway, float out)
    {
        float lights = 0.25f + 0.3f * ramp(t, HOME1 - 100, HOME1 + 400) + 0.3f * ramp(t, HOME2 - 100, HOME2 + 400);
        float xmas = ramp(t, CHRISTMAS - 200, CHRISTMAS + 600);
        float dim = 1.0f - 0.7f * ramp(t, SNOWMAN_WORD - 200, SNOWMAN_WORD + 800);
        zeach(zones::TREE, [&](int i, float) {
            bool bulb = (i % 3) == 0;
            Rgb c = bulb ? gold : pine;
            c = mix(c, gold, xmas);
            float level = bulb ? lights * (0.7f + 0.3f * sway) : 0.5f;
            px(i, c, std::max(level, xmas) * dim * out);
        });
    }

    // The turning snowman, the centrepiece: a bright band of light running round his ring on a
    // dim base, and every part of the song has its own colours:
    //   intro: ice blue | "my home for all seasons": warm amber and rose | chorus "below zero":
    //   cyan and white, two bands, faster | "forever": pink and lilac | "North Pole": aurora green
    //   and purple | "don't cry": soft gold | "my snowman": the whole ring pure white
    void snowman(int t, float sway, float swayPos, float chorus, float out)
    {
        struct Part { int from; Rgb base, head; };
        const Part parts[] = {
            { 0, Rgb(0, 30, 120), ice },
            { HOME_LINE, Rgb(120, 40, 10), Rgb(255, 150, 60) },
            { ZERO_LINE, Rgb(0, 60, 110), Rgb(200, 255, 255) },
            { FOREVER, Rgb(90, 20, 120), pink },
            { NORTH, Rgb(60, 0, 120), aurora1 },
            { CRY_LINE, Rgb(110, 60, 10), gold },
        };
        Rgb base = parts[0].base, head = parts[0].head;
        for (const Part& p : parts) { // cross-fade into each part over 0.8 s
            float k = ramp(t, p.from - 400, p.from + 400);
            base = mix(base, p.base, k);
            head = mix(head, p.head, k);
        }
        float spotlight = ramp(t, SNOWMAN_WORD - 200, SNOWMAN_WORD + 500);
        float lapMs = 4000.0f - 1500.0f * chorus; // faster in the chorus
        static float pos = 0.0f; // band position, advanced per frame so speed changes stay smooth
        static int lastT = 0;
        if (t < lastT || t - lastT > 500)
            lastT = t;
        pos += (t - lastT) / lapMs;
        lastT = t;
        zeach(zones::SNOWMAN, [&](int i, float u) {
            float band = bump(loopDist(u, pos), 0.25f);
            band = std::max(band, chorus * bump(loopDist(u, pos + 0.5f), 0.25f)); // second band
            Rgb c = mix(base, head, band);
            c = mix(c, white, spotlight);
            float level = 0.3f + 0.7f * band + 0.1f * sway;
            px(i, c, std::min(1.0f, std::max(level, spotlight)) * ramp(t, 0, 1200) * out);
        });
        fastRise(zones::SNOWMAN);
    }

    // Ice: blue, with two white skaters gliding round on the sway; builds up to "let's go"
    void iceRink(int t, float chorus, float sway, float k)
    {
        float build = ramp(t, GO_LINE, GO);
        float glide = window(t, GO_LINE, CRY_LINE, 800);
        zeach(zones::ICE, [&](int i, float u) {
            float pos = (float)t / 6000.0f; // once round in 6 s
            float sk = std::max(bump(loopDist(u, pos), 0.12f), bump(loopDist(u, pos + 0.5f), 0.12f));
            Rgb c = mix(mix(night, ice, 0.4f + 0.6f * build), cyan, chorus * 0.5f);
            c = mix(c, white, sk * (0.4f + 0.6f * glide));
            px(i, c, (0.4f + 0.3f * build + 0.3f * sk + 0.1f * sway * glide) * k);
        });
    }
};

#endif // SNOWMAN_SCENE_HPP
