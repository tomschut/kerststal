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
        auto draw = [&](int t) { frame(t); };
        startSong(TRACK_SNOWMAN, 25);

        // "I want you to know...": the snowman starts turning right away
        angel.moveTo(30, 2500);
        snowmanTo(15, 2000);
        iceTrackTo(35, 3000);
        runUntil(HOME_LINE, draw);

        // "my home for all seasons": the angel rises
        angel.moveTo(60, 2500);
        runUntil(ZERO_LINE, draw);

        // Chorus "below zero": livelier
        snowmanTo(30, 1500);
        iceTrackTo(55, 2000);
        angel.bob(50, 100, SWAY_MS * 2);
        runUntil(CRY_LINE, draw);

        // "please don't cry": slowing down
        snowmanTo(12, 2500);
        runUntil(SNOWMAN_LINE, draw);

        // "my snowman and me": everything comes to rest
        snowmanTo(0, 2500);
        iceTrackTo(0, END_MS - SNOWMAN_LINE);
        angel.moveTo(0, 4000);
        runUntil(END_MS, draw);

        stop();
    }

private:
    static constexpr int FIRST_BEAT_MS = 720;
    static constexpr int BEAT_MS = 859;
    static constexpr int SWAY_MS = BEAT_MS * 2; // one sway = two beats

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
        float rest = hush * (1.0f - 0.8f * alone) * out;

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

        // Nativity: a soft candle glow; warmer on each "home", golden and bright on "Christmas",
        // and it stays on (gently) next to the snowman at the end
        float home = 0.15f * ramp(t, HOME1 - 100, HOME1 + 500) + 0.15f * ramp(t, HOME2 - 100, HOME2 + 500);
        float xmas = ramp(t, CHRISTMAS - 200, CHRISTMAS + 800);
        nativity(t, (0.3f + home + 0.4f * xmas) * in * out, mix(Rgb(255, 120, 25), gold, xmas));
        // Jesus glows softly all song, brightest on "Christmas"; the kings come to him on "Christmas"
        jesus(t, (0.35f + 0.5f * xmas) * in * out);
        kings(t, (0.12f + 0.7f * xmas) * in * out);

        // Snow falling down the two verticals from "snow", faster in the chorus
        float snowing = ramp(t, SNOW - 500, SNOW + 1500);
        if (snowing > 0.0f)
            snowfall(t, mix(white, cyan, chorus), mix(frameColour, night, snowing), (0.5f + 0.5f * snowing) * in * rest,
                chorus > 0.5f ? 1600 : 2600);

        roof(t, chorus, north, swayPos, in * rest);
        tree(t, sway, out);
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

    // The turning snowman, the star: a slow band of colour (ice blue -> lilac -> pink) runs round
    // it all song; warmer from "home"; bright pure white on "my snowman"
    void snowman(int t, float sway, float swayPos, float chorus, float out)
    {
        float spotlight = ramp(t, SNOWMAN_WORD - 200, SNOWMAN_WORD + 500);
        zeach(zones::SNOWMAN, [&](int i, float u) {
            float p = 0.5f + 0.5f * sinf(2.0f * (float)M_PI * (u - t / 4000.0f));
            Rgb c = mix(ice, lilac, p);
            c = mix(c, pink, 0.4f * window(t, HOME1, GO_LINE, 600) * p);
            c = mix(c, cyan, chorus * 0.7f);
            c = mix(c, white, 0.3f + 0.7f * spotlight);
            float level = 0.65f + 0.35f * sway;
            px(i, c, std::max(level, spotlight) * ramp(t, 0, 1200) * out);
        });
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
