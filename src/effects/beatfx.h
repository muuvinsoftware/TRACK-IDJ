#pragma once

#include <QString>
#include <QVector>

namespace mixxx {

/// The Beat FX of a club mixer (Pioneer style): BEAT FX SELECT goes through
/// this list, BEAT ◀ ▶ picks the beat value of the effect. Each entry names
/// the effect, its parameter that the beat value sets and the values from
/// the shortest to the longest beat. The TRACK IDJ skin shows the same names
/// and labels, in this order (BeatFxDisplay.qml).
struct BeatFxStep {
    const char* label;
    double knob; // value of the parameter (0..1)
};

struct BeatFxPreset {
    const char* parameterId;
    double value;
};

struct BeatFxEntry {
    const char* name;
    const char* effectId;
    const char* parameterId;
    QVector<BeatFxStep> steps;
    int defaultStep;
    QVector<BeatFxPreset> presets; // the sound of the Beat FX
};

namespace beatfx {

/// The value of a knob that picks the step of a table with n entries
constexpr double stepKnob(int step, int n) {
    return (step + 0.5) / n;
}

// Echo times, the 7 steps 1/8 .. 4 beats (Delay, Ping Pong, Spiral, Helix)
inline QVector<BeatFxStep> echoSteps(bool reversed = false) {
    static const char* const kLabels[] = {"1/8", "1/4", "1/2", "3/4", "1", "2", "4"};
    QVector<BeatFxStep> steps;
    for (int i = 0; i < 7; ++i) {
        const double knob = stepKnob(i, 7);
        steps.append({kLabels[i], reversed ? 1.0 - knob : knob});
    }
    return steps;
}

// LFO periods of the flanger, phaser and filter: the table of the effects
// runs 16 bars .. 1/16 bar (64 .. 1/4 beats) over 11 steps
inline QVector<BeatFxStep> lfoSteps() {
    static const char* const kLabels[] = {
            "1/4", "1/2", "1", "3/2", "2", "3", "4", "8", "16", "32", "64"};
    QVector<BeatFxStep> steps;
    for (int i = 0; i < 11; ++i) {
        steps.append({kLabels[i], stepKnob(10 - i, 11)});
    }
    return steps;
}

inline QVector<BeatFxStep> percentSteps() {
    return {{"20%", 0.2}, {"40%", 0.4}, {"60%", 0.6}, {"80%", 0.8}, {"100%", 1.0}};
}

} // namespace beatfx

inline const QVector<BeatFxEntry>& beatFxList() {
    using namespace beatfx;
    static const QVector<BeatFxEntry> kList = {
            {"Delay",
                    "org.mixxx.djpro.delay",
                    "rate",
                    echoSteps(),
                    3,
                    {{"feedback", 0.0}, {"filter", 0.0}, {"freeze", 0.0}, {"switch", 0.0}}},
            {"Echo",
                    "org.mixxx.djpro.delay_t3",
                    "rate",
                    echoSteps(true),
                    2,
                    {{"feedback", 0.62}, {"filter", 0.6}, {"freeze", 0.0}, {"switch", 0.0}}},
            {"Ping Pong",
                    "org.mixxx.djpro.ping_pong",
                    "beats",
                    echoSteps(),
                    3,
                    {{"feedback", 0.55}, {"filter", 0.25}}},
            {"Spiral",
                    "org.mixxx.djpro.spiral",
                    "beats",
                    echoSteps(),
                    2,
                    {{"feedback", 0.7}, {"filter", 0.3}}},
            {"Helix",
                    "org.mixxx.djpro.helix",
                    "beats",
                    echoSteps(),
                    2,
                    {{"pitch", 0.75}}},
            {"Reverb",
                    "org.mixxx.djpro.reverb",
                    "size",
                    percentSteps(),
                    2,
                    {{"first", 0.12}, {"second", 0.9}, {"freeze", 0.0}}},
            {"Shimmer",
                    "org.mixxx.djpro.shimmer",
                    "size",
                    percentSteps(),
                    3,
                    {{"shimmer", 0.5}, {"tone", 0.7}}},
            {"Flanger",
                    "org.mixxx.djpro.flanger",
                    "rate",
                    lfoSteps(),
                    8,
                    {{"feedback", 0.6}, {"spread", 0.0}, {"free", 0.0}}},
            {"Phaser",
                    "org.mixxx.djpro.phaser",
                    "rate",
                    lfoSteps(),
                    7,
                    {{"feedback", 0.5}, {"spread", 0.0}, {"free", 0.0}}},
            {"Filter",
                    "org.mixxx.djpro.filter_lfo",
                    "rate",
                    lfoSteps(),
                    7,
                    {{"free", 0.0}}},
            // Gate rates of the effect: Off, 1, 1/2, 1/4, 1/8 beats
            {"Trans",
                    "org.mixxx.djpro.gater",
                    "rate",
                    {{"1/8", stepKnob(4, 5)},
                            {"1/4", stepKnob(3, 5)},
                            {"1/2", stepKnob(2, 5)},
                            {"1", stepKnob(1, 5)}},
                    2,
                    {{"stutter", 0.0}}},
            // Loop lengths of the effect: 4 .. 1/32 beats over 8 steps
            {"Roll",
                    "org.mixxx.djpro.beatmasher2",
                    "length",
                    {{"1/32", stepKnob(7, 8)},
                            {"1/16", stepKnob(6, 8)},
                            {"1/8", stepKnob(5, 8)},
                            {"1/4", stepKnob(4, 8)},
                            {"1/2", stepKnob(3, 8)},
                            {"1", stepKnob(2, 8)},
                            {"2", stepKnob(1, 8)},
                            {"4", stepKnob(0, 8)}},
                    4,
                    {}},
            // Key of the effect: one octave down (0) to one up (1)
            {"Pitch",
                    "org.mixxx.djpro.transpose",
                    "key",
                    {{"-12", 0.0},
                            {"-7", 5.0 / 24},
                            {"-5", 7.0 / 24},
                            {"-3", 9.0 / 24},
                            {"-2", 10.0 / 24},
                            {"-1", 11.0 / 24},
                            {"+1", 13.0 / 24},
                            {"+2", 14.0 / 24},
                            {"+3", 15.0 / 24},
                            {"+5", 17.0 / 24},
                            {"+7", 19.0 / 24},
                            {"+12", 1.0}},
                    9,
                    {{"fine", 0.0}}},
            {"Vinyl Brake",
                    "org.mixxx.djpro.vinyl_brake",
                    "beats",
                    {{"1/4", stepKnob(0, 7)},
                            {"1/2", stepKnob(1, 7)},
                            {"1", stepKnob(2, 7)},
                            {"2", stepKnob(3, 7)},
                            {"4", stepKnob(4, 7)},
                            {"8", stepKnob(5, 7)},
                            {"16", stepKnob(6, 7)}},
                    3,
                    {}},
    };
    return kList;
}

} // namespace mixxx
