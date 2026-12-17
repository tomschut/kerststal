// Button 2: Grandma Got Run Over by a Reindeer (Reel Big Fish ska version, SD 002.mp3, 22.9 s clip)
// Black comedy: a red/green chase, then "has anybody seen Grandma?" with a searchlight going over
// the stal, a white flash when the band comes in (the crash), a ska party on the offbeat where each
// sung word hits its own part of the stal (see docs/lyrics_light_plan.md). Ends in a sad red glow.
// Music: ska ~150 bpm (beat 400 ms, first beat ~0.52 s); quiet intro, band at full level from
// ~6.5 s, level drops from ~19 s. Word times from a word-level transcription of the clip.
#ifndef GRANDMA_SCENE_HPP
#define GRANDMA_SCENE_HPP

#include "esp_log.h"
#include "show_scene.hpp"

class GrandmaScene : public ShowScene {
public:
    using ShowScene::ShowScene;

    void play() override
    {
        ESP_LOGI("GrandmaScene", "Playing Grandma got run over");
        AngelServo& angel = motors.getAngel();
        AngelServo& armL = motors.getArm(0);
        AngelServo& armR = motors.getArm(1);
        auto draw = [&](int t) { frame(t); };
        startSong(TRACK_GRANDMA);

        // Intro: red/green chase, skaters strolling, angel at the bottom. Grandma waves hello, her
        // arms half a wave apart
        angel.moveTo(0, 1500);
        iceTrackTo(30, 2000);
        armL.bob(45, 100, BEAT_MS * 4);
        runUntil(BEAT_MS * 2, draw);
        armR.bob(45, 100, BEAT_MS * 4);
        runUntil(SEEN_LINE, draw);

        // "Has anybody seen Grandma?": skaters stop, the snowman looks left and right; grandma's
        // arms sink
        armL.moveTo(0, 800);
        armR.moveTo(0, 800);
        iceTrackTo(0, 500);
        snowmanTo(35, 300);
        runUntil(SEEN_LINE + 900, draw);
        snowmanTo(-35, 400);
        runUntil(SEEN_LINE + 1900, draw);
        snowmanTo(0, 300);
        runUntil(KICK, draw);

        // Run over! The snowman spins, the angel shoots up, grandma's arms fly up and flail on the beat
        snowmanTo(70, 600);
        iceTrackTo(80, 800);
        angel.moveTo(100, 600);
        armL.moveTo(100, 300);
        armR.moveTo(100, 300);
        runUntil(KICK + 400, draw);
        armL.bob(30, 100, BEAT_MS * 2);
        runUntil(KICK + 400 + BEAT_MS, draw);
        armR.bob(30, 100, BEAT_MS * 2);
        runUntil(REINDEER, draw);

        // "...reindeer": the angel dives, grandma's arms drop, then keep flapping low on the beat
        angel.moveTo(5, 500);
        armL.moveTo(0, 400);
        armR.moveTo(0, 400);
        runUntil(REINDEER + 450, draw);
        armL.bob(0, 45, BEAT_MS * 2);
        runUntil(REINDEER + 450 + BEAT_MS, draw);
        armR.bob(0, 45, BEAT_MS * 2);
        runUntil(HOME, draw);

        // "walking home": slowly back up; grandma waves goodbye with one arm, the other swings along
        angel.moveTo(95, 900);
        armR.bob(50, 100, BEAT_MS * 3);
        armL.bob(10, 50, BEAT_MS * 3);
        runUntil(TURN, draw);

        // Everything turns around (slow enough that the skaters stay on the ice); the angel bounces
        // fast, grandma waves both arms on the beat
        snowmanTo(-70, 1200);
        iceTrackTo(-80, 2000);
        angel.bob(0, 100, BEAT_MS * 2);
        armL.bob(40, 100, BEAT_MS * 2);
        runUntil(TURN + BEAT_MS, draw);
        armR.bob(40, 100, BEAT_MS * 2);
        runUntil(SANTA, draw);

        // "Santa": up to the sky (arms up too); "Grandpa": down to him; "believe": high, floating,
        // grandma waving slowly
        angel.moveTo(100, 500);
        armL.moveTo(100, 400);
        armR.moveTo(100, 400);
        runUntil(GRANDPA, draw);
        angel.moveTo(10, 450);
        armL.moveTo(20, 450);
        armR.moveTo(20, 450);
        runUntil(BELIEVE, draw);
        angel.bob(60, 100, BEAT_MS * 4);
        armL.bob(50, 100, BEAT_MS * 4);
        runUntil(BELIEVE + BEAT_MS * 2, draw);
        armR.bob(50, 100, BEAT_MS * 4);
        runUntil(OUTRO, draw);

        // Outro: the snowman stops right away (1 s); the skaters, the angel and grandma keep going
        // and only come to rest as the music ends (last 1.5 s)
        snowmanTo(0, 1000);
        runUntil(END_MS - 1500, draw);
        iceTrackTo(0, 1000);
        angel.park(1500);
        armL.park(1500);
        armR.park(1500);
        runUntil(END_MS, draw);

        stop();
    }

private:
    static constexpr int FIRST_BEAT_MS = 520;
    static constexpr int BEAT_MS = 400;

    // Line starts and sung words (ms)
    static constexpr int SEEN_LINE = 4280, SEEN = 5740, GRANDMA_Q = 6000;
    static constexpr int KICK = 6750; // the band comes in: the crash
    static constexpr int GRANDMA = 7200, REINDEER = 8960, HOME = 10760, CHRISTMAS_EVE = 11700;
    static constexpr int TURN = 12000; // "you can say there's no such thing..."
    static constexpr int SANTA = 15340, GRANDPA = 17580, BELIEVE = 18160;
    static constexpr int OUTRO = 19500, END_MS = 22900;

    const Rgb red { 200, 0, 0 }, green { 0, 160, 20 }, white { 255, 240, 220 }, gold { 255, 150, 20 };
    const Rgb dim { 10, 4, 4 };

    // The four parts the party jumps between, and the searchlight's route over the stal
    const Zone parts[4] = { zones::ROOF, zones::TREE, zones::SNOWMAN, zones::ICE };

    // Offbeat pulse 0..1: flashes on every "and", dies away before the next beat
    float offbeat(int t) const
    {
        float p = beatPhase(t, FIRST_BEAT_MS, BEAT_MS);
        return p >= 0.5f ? 1.0f - (p - 0.5f) * 2.0f : 0.0f;
    }
    int beat(int t) const { return beatIndex(t, FIRST_BEAT_MS, BEAT_MS); }

    void frame(int t)
    {
        clear();
        if (t < SEEN_LINE)
            chase(t, 1.0f);
        else if (t < KICK)
            search(t);
        else if (t < OUTRO)
            party(t);
        else
            outro(t);

        // Nativity: the calm in the chaos, a warm glow; brighter on "Christmas Eve", gold on
        // "believe", it stays on to the end
        float eve = window(t, CHRISTMAS_EVE, TURN, 400);
        float believe = ramp(t, BELIEVE - 200, BELIEVE + 600);
        float fade = 1.0f - ramp(t, OUTRO, END_MS); // everything dies away with the music
        nativity(t, (0.35f + 0.4f * eve + 0.5f * believe) * fade, mix(Rgb(255, 110, 20), gold, std::max(eve, believe)));
        // Rainbow snakes through the nativity: one slow one all song, two faster ones racing on the
        // beat in the party
        snakes(zones::NATIVITY, t, 1, 7.0f, 4000, 0.8f * fade, 1, 0.55f);
        if (t >= KICK && t < OUTRO)
            snakes(zones::NATIVITY, t, 2, 5.0f, BEAT_MS * 4, 0.8f, t >= TURN ? -1 : 1, 0.1f);
        // Jesus: calm glow, brighter on "Christmas Eve"; the kings shine on "believe"
        jesus(t, (0.4f + 0.3f * eve + 0.3f * believe) * fade);
        if (t >= KICK && t < BELIEVE) {
            kingsDance(t, 1.0f);
        } else {
            kings(t, (0.15f + 0.25f * eve + 0.6f * believe) * fade);
            // a slow colour snake through the kings in the intro and after "believe"
            snakes(zones::KINGS, t, 1, 6.0f, BEAT_MS * 8, 0.6f * fade, 1, 0.3f);
        }
        oma(t);
    }

    // Oma, the printed grandma at the left front: she keeps the scene's own colours (chase, party,
    // candy cane, the story on the row), only lifted so she is never dark: every LED at least at
    // 70 % brightness, in whatever colour the scene gave it (warm white where it gave none). She
    // fades with the music.
    void oma(int t)
    {
        const float FLOOR = 180.0f; // brightest channel at least this
        float fade = ramp(t, 0, 800) * (1.0f - ramp(t, OUTRO, END_MS));
        zeach(zones::GRANDMA, [&](int i, float) {
            Rgb c = strip.getColor(i);
            float m = std::max({ (float)std::get<0>(c), (float)std::get<1>(c), (float)std::get<2>(c) });
            if (m < 8.0f) { // nothing drawn here: a warm white glow
                px(i, Rgb(255, 200, 150), FLOOR / 255.0f * fade);
                return;
            }
            float k = std::max(1.0f, FLOOR / m);
            float lifted = 1.0f + (k - 1.0f) * fade; // lift fades in and out with the song
            px(i, c, lifted);
        });
        // Spotlight: when her arms go up she lights up warm white, as far as her arms are up
        float spot = 0.8f * omaArmsUp() * fade;
        if (spot > 0.01f)
            zeach(zones::GRANDMA, [&](int i, float) { px(i, mix(strip.getColor(i), Rgb(255, 235, 210), spot), 1.0f); });
    }

    // Blocks of red and green that swap on every half-time beat
    void chase(int t, float k)
    {
        int step = beatIndex(t, FIRST_BEAT_MS, BEAT_MS * 2) + 1;
        for (const Zone& z : parts)
            zeach(z, [&](int i, float) { px(i, ((i / 6 + step) % 2) ? red : green, 0.6f * k); });
        frameFill(green, 0.2f * k);
        bottom(t, k, false);
    }

    // The bottom row: front + right front (154-178) as one stage of 25 LEDs, position 0 = left (154).
    // The ground snowman gets a candy-cane band turning round it on the beat.
    static constexpr Zone ROW { zones::FRONT.from, zones::RIGHT_FRONT.to };
    static constexpr float ROW_LEN = (float)ROW.len();

    // Light a soft figure at position p (in LEDs along the row) of the given width
    void blob(float p, float width, const Rgb& c, float k)
    {
        for (int j = 0; j < (int)ROW_LEN; ++j) {
            float d = fabsf(j - p);
            if (d < width)
                add(ROW.from + j, c, k * (1.0f - d / width));
        }
    }
    // Back and forth over the row: x grows forever, the result bounces between 0 and the end
    static float bounce(float x)
    {
        float m = fmodf(x, 2.0f * (ROW_LEN - 1));
        return m < ROW_LEN - 1 ? m : 2.0f * (ROW_LEN - 1) - m;
    }

    void bottom(int t, float k, bool wild)
    {
        int step = beatIndex(t, FIRST_BEAT_MS, wild ? BEAT_MS : BEAT_MS * 2) + 1;
        int dir = (wild && t >= TURN) ? -1 : 1;

        // Stage background: candy-cane stripes on the row, dark green ice, one step per beat
        const Rgb cane[] = { red, white, green };
        zeach(ROW, [&](int i, float) {
            int s = ((i + dir * step) % 9 + 9) % 9 / 3;
            px(i, cane[s], (wild ? 0.3f : 0.25f) * k);
        });
        // Ice: colour snakes skating round the rink, faster when the band is in, the other way
        // round after the turn
        zfill(zones::ICE, Rgb(0, 30, 20), 0.3f * k);
        snakes(zones::ICE, t, 2, 7.0f, wild ? BEAT_MS * 8 : BEAT_MS * 16, 0.8f * k, dir);

        story(t);
        fastRise(ROW);

        // Ground snowman: red and white bands turning round it like a candy cane
        zeach(zones::GROUND_SNOWMAN, [&](int i, float) {
            bool r = (((i + dir * step) / 4) % 2 + 2) % 2 == 0;
            px(i, r ? red : white, (wild ? 0.55f : 0.35f) * k);
        });
    }

    // The song's story on the bottom row
    void story(int t)
    {
        const Rgb granny { 255, 150, 190 }, ghost { 120, 170, 255 }, deer { 140, 60, 10 }, nose { 255, 0, 0 };
        const float hitAt = 16.0f; // where grandma is run over

        // Grandma walks in from the right along the row; stops when they look for her
        if (t < KICK) {
            float gp = ROW_LEN - 1 - (ROW_LEN - 1 - hitAt) * std::min(1.0f, (float)t / SEEN_LINE);
            float sway = 0.85f + 0.15f * sinf((float)t / 300.0f); // little steps
            blob(gp, 2.0f, granny, sway);
        }

        // The reindeer charges in from the left and runs her over on the band's first hit
        const int CHARGE_MS = 900;
        if (t >= KICK - CHARGE_MS && t < KICK + 300) {
            float rp = hitAt * std::min(1.0f, (float)(t - (KICK - CHARGE_MS)) / CHARGE_MS);
            blob(rp - 2.0f, 3.0f, deer, 0.9f);
            blob(rp, 1.2f, nose, 1.0f);
        }

        // Splash: three red rings rippling out from where she was
        for (int r = 0; r < 3; ++r) {
            float age = (float)(t - KICK - 250 - r * 300) / 900.0f;
            if (age > 0.0f && age < 1.0f) {
                float radius = age * 14.0f;
                blob(hitAt - radius, 1.5f, r == 1 ? white : red, 1.0f - age);
                blob(hitAt + radius, 1.5f, r == 1 ? white : red, 1.0f - age);
            }
        }

        // Then the reindeer gallops back and forth: a hop of 3 LEDs on every beat, landing in the
        // first third of the beat. Hoof prints stay behind and fade. Turns round at the turn.
        if (t >= KICK + 600 && t < OUTRO) {
            int b = beatIndex(t, FIRST_BEAT_MS, BEAT_MS);
            float ph = std::min(1.0f, beatPhase(t, FIRST_BEAT_MS, BEAT_MS) / 0.3f);
            auto at = [&](float hops) { return bounce(hitAt + 3.0f * hops); };
            float x = b + ph;
            float rp = at(t >= TURN ? 2.0f * beatIndex(TURN, FIRST_BEAT_MS, BEAT_MS) - x : x);
            float prev = at(t >= TURN ? 2.0f * beatIndex(TURN, FIRST_BEAT_MS, BEAT_MS) - x + 0.1f : x - 0.1f);
            float facing = rp >= prev ? 1.0f : -1.0f;
            for (int h = 1; h <= 4; ++h) { // hoof prints of the last hops
                float hx = (float)(b - h + 1);
                float hp = at(t >= TURN ? 2.0f * beatIndex(TURN, FIRST_BEAT_MS, BEAT_MS) - hx : hx);
                blob(hp, 1.0f, Rgb(255, 90, 0), 0.5f * (1.0f - h / 5.0f));
            }
            float flare = window(t, REINDEER, REINDEER + 600, 200); // "...reindeer": the nose flares
            blob(rp - 2.0f * facing, 2.5f, deer, 0.8f);
            blob(rp, 1.2f + 2.0f * flare, nose, 1.0f);
        }

        // "Walking home": grandma's ghost drifts back home, off to the right
        float g = window(t, HOME - 300, CHRISTMAS_EVE + 800, 400);
        if (g > 0.0f) {
            float gp = hitAt + (ROW_LEN - 1 - hitAt) * ramp(t, HOME - 300, CHRISTMAS_EVE + 800);
            blob(gp, 2.0f, ghost, 0.5f * g);
        }

        // "Santa": a red sleigh with a gold trail flies across, right to left
        if (t >= SANTA - 200 && t < SANTA + 2200) {
            float sp = ROW_LEN + 4.0f - (ROW_LEN + 12.0f) * (float)(t - (SANTA - 200)) / 2400.0f;
            for (int k = 1; k <= 6; ++k)
                blob(sp + k * 1.2f, 1.2f, gold, 0.6f * (1.0f - k / 7.0f));
            blob(sp, 1.8f, red, 1.0f);
        }

        // "believe": gold rolls in from both ends and meets in the middle
        float bw = (float)(t - BELIEVE) / 800.0f;
        if (bw > 0.0f && bw < 2.0f) {
            float edge = std::min(bw, 1.0f) * ROW_LEN / 2.0f;
            float k = bw < 1.0f ? 1.0f : 2.0f - bw;
            for (int j = 0; j < (int)ROW_LEN; ++j)
                if (j < edge || j > ROW_LEN - 1 - edge)
                    add(ROW.from + j, gold, 0.8f * k);
        }
    }

    // The kings: colour snakes chasing through them on the beat, each king's own colour shining through
    void kingsDance(int t, float k)
    {
        kings(t, 0.25f * k);
        snakes(zones::KINGS, t, 2, 6.0f, BEAT_MS * 4, k, t >= TURN ? -1 : 1, 0.3f);
    }

    // "Has anybody seen Grandma?": the stal dims, one white spot searches roof, tree, snowman, ice
    void search(int t)
    {
        float k = 1.0f - ramp(t, SEEN_LINE, SEEN_LINE + 500);
        chase(t, std::max(k, 0.08f));
        int total = 0;
        for (const Zone& z : parts)
            total += z.len();
        float u = (float)(t - SEEN_LINE) / (KICK - SEEN_LINE); // 0..1 along the route
        float spot = u * total;
        int pos = 0;
        for (const Zone& z : parts) {
            zeach(z, [&](int i, float) {
                float d = fabsf((pos + i - z.from) - spot);
                if (d < 4.0f)
                    px(i, white, 1.0f - d / 4.0f);
            });
            pos += z.len();
        }
        // "...Grandma?": the ground snowman (Grandpa) is the one left asking
        zadd(zones::GROUND_SNOWMAN, white, 0.5f * window(t, SEEN, KICK, 200));
    }

    void party(int t)
    {
        float off = offbeat(t);
        int b = beat(t);

        // Background: everything dim, the edges pulse along
        for (const Zone& z : parts)
            zfill(z, dim);
        frameFill((b % 2) ? red : green, 0.25f + 0.1f * off);

        if (t < TURN) {
            // Roof: the ska party in red and green
            zeach(zones::ROOF, [&](int i, float u) {
                bool lit = (((int)(u * 6) + b) % 2) == 0;
                px(i, (((int)(u * 6) + b / 2) % 2) ? red : green, lit ? 0.45f + 0.35f * off : 0.05f);
            });
            // Tree: from "home" it blinks red/green on the offbeat; "Christmas Eve" lights it up fully
            float eve = window(t, CHRISTMAS_EVE, TURN, 300);
            if (t >= HOME - 100)
                zeach(zones::TREE, [&](int i, float) {
                    px(i, ((i + b) % 2) ? red : green, std::max(0.45f + 0.35f * off, eve));
                });
            // Snowman: white on "Grandma"
            zadd(zones::SNOWMAN, white, hit(t, GRANDMA, 700));
        } else {
            // "You can say there's no such thing...": the parts take turns on the offbeat
            const Rgb palette[] = { red, green, gold, white };
            const Zone& z = parts[(b % 4 + 4) % 4];
            zfill(z, palette[(b / 4) % 4], 0.4f + 0.4f * off);
            // "Santa" -> roof red, "Grandpa" -> the ground snowman, "believe" -> everything gold
            float santa = window(t, SANTA, GRANDPA, 200);
            if (santa > 0.01f)
                zeach(zones::ROOF, [&](int i, float) { px(i, mix(strip.getColor(i), red, santa), 1.0f); });
            float believe = hit(t, BELIEVE, 900);
            if (believe > 0.01f)
                for (const Zone& p : parts)
                    zadd(p, gold, believe);
        }

        bottom(t, 1.0f, true);

        // The crash: white flash over everything
        float crash = 1.0f - (float)(t - KICK) / 250.0f;
        if (crash > 0.0f)
            fill(white, crash);

        float grandpa = window(t, GRANDPA, OUTRO, 300);
        if (grandpa > 0.0f)
            zeach(zones::GROUND_SNOWMAN, [&](int i, float) { px(i, mix(strip.getColor(i), white, grandpa), 1.0f); });
    }

    // Slow down; a sad red glow on the snowman, fading out
    void outro(int t)
    {
        float k = 1.0f - ramp(t, OUTRO, END_MS);
        float pulse = 0.6f + 0.4f * cosf(2.0f * (float)M_PI * beatPhase(t, FIRST_BEAT_MS, BEAT_MS * 4));
        float rest = 1.0f - ramp(t, OUTRO, OUTRO + 1200);
        for (const Zone& z : parts)
            zfill(z, gold, 0.3f * rest);
        zfill(zones::SNOWMAN, red, 0.7f * k * pulse);
        zfill(zones::GROUND_SNOWMAN, red, 0.3f * k * pulse);
    }
};

#endif // GRANDMA_SCENE_HPP
