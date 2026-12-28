#include "Params.h"

#include "../engine/Harmony.h"

namespace spacelizer {

using iplug::IParam;
using iplug::IPluginBase;

namespace {

/** Where the two ends of the range begin; the parameters count from there. */
constexpr int kFirstNote = 0, kLastNote = 127;

/** The intervals to choose from, in semitones. */
constexpr int kIntervals[] = {0, 3, 4, 5, 7, 8, 9, 10, 11, 12, 14, 19, -5, -7, -12};

/** The settings that make up a preset. */
bool isSound(int param) {
  return param <= kLatch && param != kFit && param != kScaleRoot && param != kScale && param != kLowest && param != kHighest && param != kLevel;
}

}  // namespace

void defineParams(IPluginBase& plugin) {
  const Settings s;

  const char* group = "";
  const auto percent = [&](int param, const char* name, double value) {
    plugin.GetParam(param)->InitDouble(name, value, 0, 100, 1, "%", 0, group);
  };
  // Small values are as easy to set as large ones.
  const auto time = [&](int param, const char* name, double value, double low, double high) {
    plugin.GetParam(param)->InitDouble(name, value, low, high, 1, "ms", 0, group, IParam::ShapePowCurve(3));
  };
  const auto whole = [&](int param, const char* name, int value, int low, int high) {
    plugin.GetParam(param)->InitInt(name, value, low, high, "", 0, group);
  };
  const auto toggle = [&](int param, const char* name, bool value) { plugin.GetParam(param)->InitBool(name, value, "", 0, group); };
  const auto choice = [&](int param, const char* name, auto value, std::initializer_list<const char*> options) {
    plugin.GetParam(param)->InitEnum(name, static_cast<int>(value), options, 0, group);
  };
  // A choice among named notes, so hosts can read the names back.
  const auto note = [&](int param, const char* name, int value) {
    IParam* made = plugin.GetParam(param);
    made->InitEnum(name, value - kFirstNote, kLastNote - kFirstNote + 1, "", 0, group);
    for (int n = kFirstNote; n <= kLastNote; n++) made->SetDisplayText(n - kFirstNote, noteName(n).c_str());
  };

  group = "Grains";
  choice(kRate, "Rate", s.rate,
         {"free", "1/1", "1/2", "1/4", "1/4 triplet", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32", "1/64", "1/128", "1/256", "1/512"});
  plugin.GetParam(kDensity)->InitDouble("Density", s.density, 0.1, 500, 0.1, "/s", 0, group, IParam::ShapePowCurve(4));
  percent(kTimeScatter, "Time scatter", s.timeScatter);
  percent(kChance, "Chance", s.chance);
  whole(kBurst, "Grains at a time", s.burst, 1, 8);
  time(kBurstSpread, "Spread over", s.burstSpread, 0, 2000);
  time(kLength, "Grain length", s.length, 1, 15000);
  percent(kLengthScatter, "Length scatter", s.lengthScatter);
  whole(kVoices, "Most at once", s.voices, 1, 64);

  group = "Notes";
  choice(kChord, "Chord on each note", s.chord,
         {"as played", "fifth", "major", "minor", "sus2", "sus4", "diminished", "augmented", "major 6", "minor 6", "dominant 7",
          "major 7", "minor 7", "major 9", "minor 9"});
  choice(kInterval, "Harmonic interval", 4,
         {"none", "minor third", "major third", "fourth", "fifth", "minor sixth", "major sixth", "minor seventh", "major seventh",
          "octave", "ninth", "twelfth", "fourth below", "fifth below", "octave below"});
  percent(kIntervalChance, "Interval chance", s.intervalChance);
  choice(kFit, "Added notes fit", s.fit, {"as they are", "the chord", "the scale"});
  choice(kScaleRoot, "Key", s.scaleRoot, {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"});
  choice(kScale, "Scale", s.scale,
         {"major", "minor", "harmonic minor", "Dorian", "Phrygian", "Lydian", "Mixolydian", "major pentatonic", "minor pentatonic",
          "whole tone"});
  whole(kOctavesDown, "Octaves down", s.octavesDown, 0, 4);
  whole(kOctavesUp, "Octaves up", s.octavesUp, 0, 4);
  percent(kOctaveSpread, "Octave scatter", s.octaveSpread);
  choice(kChoice, "Next note", s.choice, {"any", "another", "close by"});
  note(kLowest, "Lowest note", s.lowest);
  note(kHighest, "Highest note", s.highest);

  group = "Cloud";
  time(kAttack, "Fade in", s.attack, 0, 30000);
  time(kRelease, "Fade out", s.release, 0, 30000);
  percent(kLevel, "Velocity", s.level);
  percent(kVelocityScatter, "Velocity scatter", s.velocityScatter);
  toggle(kLatch, "Latch", s.latch);
  whole(kSeed, "Repeatable", s.seed, 0, 999);
  plugin.GetParam(kSeed)->SetDisplayText(0, "off");

  group = "MIDI";
  whole(kOutputChannel, "Output channel", s.outputChannel + 1, 0, 16);
  plugin.GetParam(kOutputChannel)->SetDisplayText(0, "all");
  whole(kInputChannel, "Input channel", s.inputChannel + 1, 0, 16);
  plugin.GetParam(kInputChannel)->SetDisplayText(0, "all");
  toggle(kControllers, "Pass controllers on", s.controllers);
}

const char* helpFor(int param) {
  switch (param) {
    case kRate: return "Free: as many grains a second as Density says. Otherwise one step for each beat, or part of a beat, of the host.";
    case kDensity: return "Grains a second, when Rate is free. A few make an ambient bed, a hundred or more melt together like grains of sound.";
    case kTimeScatter: return "How far a grain may stray from its step. At 0 % they come evenly, like an arpeggiator.";
    case kChance: return "How many of the grains are played. The rest are silence.";
    case kBurst: return "How many grains each step throws out.";
    case kBurstSpread: return "The time that grains of the same step are spread over.";
    case kLength: return "How long each note is held. Longer than the time between grains, and they overlap into a pad.";
    case kLengthScatter: return "Makes some grains shorter than Grain length.";
    case kVoices: return "How many grains may sound together. Set it to what the synthesizer can play. The one nearest its end makes room.";
    case kChord: return "Builds this chord on every note you hold, so one key is enough.";
    case kInterval: return "Some grains are moved by this interval from the chord.";
    case kIntervalChance: return "How many of the grains are moved by the interval.";
    case kFit: return "Moves intervals to the nearest note of the chord or the scale, and an added chord to the scale. The notes you hold are never changed.";
    case kScaleRoot:
    case kScale: return "The scale that added notes fit, when Added notes fit is set to the scale.";
    case kOctavesDown:
    case kOctavesUp: return "How many octaves from the notes you hold the grains may land.";
    case kOctaveSpread: return "How many of the grains leave the octave you play in.";
    case kChoice: return "Any: pure chance. Another: not the same note twice in a row. Close by: the cloud wanders in small steps.";
    case kLowest:
    case kHighest: return "Notes outside this range are moved by octaves until they fit.";
    case kAttack: return "The time the cloud takes to reach full velocity after the first note.";
    case kRelease: return "The time the last chord goes on, softer and softer, after you let go. A new chord takes over from it.";
    case kLevel: return "How hard grains are struck, of the velocity you play with.";
    case kVelocityScatter: return "Makes some grains softer than the rest.";
    case kLatch: return "The chord goes on after you let go, until you play another. It ends when the host stops.";
    case kSeed: return "Off: a new cloud each time. Any number: the same cloud each time that place in the song is played. Try some numbers and keep the best.";
    case kOutputChannel: return "The MIDI channel all grains are sent on. 0 sends each on all 16, for several instruments at once. One that listens to all channels itself would play each grain 16 times, so give it a single channel.";
    case kInputChannel: return "The MIDI channel that is listened to.";
    case kControllers: return "Sends pitch bend, mod wheel and other controllers on, to the output channel. The sustain pedal holds the chord instead.";
    default: return "";
  }
}

Settings readSettings(const IPluginBase& plugin) {
  const auto value = [&](int param) { return plugin.GetParam(param)->Value(); };
  const auto on = [&](int param) { return plugin.GetParam(param)->Bool(); };
  const auto whole = [&](int param) { return plugin.GetParam(param)->Int(); };
  const auto choose = [&](int param, auto& out) { out = static_cast<std::decay_t<decltype(out)>>(whole(param)); };

  Settings s;
  choose(kRate, s.rate);
  s.density = value(kDensity);
  s.timeScatter = value(kTimeScatter);
  s.chance = value(kChance);
  s.burst = whole(kBurst);
  s.burstSpread = value(kBurstSpread);
  s.length = value(kLength);
  s.lengthScatter = value(kLengthScatter);
  s.voices = whole(kVoices);

  choose(kChord, s.chord);
  s.interval = kIntervals[whole(kInterval)];
  s.intervalChance = value(kIntervalChance);
  choose(kFit, s.fit);
  s.scaleRoot = whole(kScaleRoot);
  choose(kScale, s.scale);
  s.octavesDown = whole(kOctavesDown);
  s.octavesUp = whole(kOctavesUp);
  s.octaveSpread = value(kOctaveSpread);
  choose(kChoice, s.choice);
  s.lowest = kFirstNote + whole(kLowest);
  s.highest = kFirstNote + whole(kHighest);

  s.attack = value(kAttack);
  s.release = value(kRelease);
  s.level = value(kLevel);
  s.velocityScatter = value(kVelocityScatter);
  s.latch = on(kLatch);
  s.seed = whole(kSeed);

  s.outputChannel = whole(kOutputChannel) - 1;
  s.inputChannel = whole(kInputChannel) - 1;
  s.controllers = on(kControllers);
  return s;
}

const std::vector<Preset>& presets() {
  constexpr int kNear = static_cast<int>(Choice::Near), kAny = static_cast<int>(Choice::Any);
  static const std::vector<Preset> all = {
      {"Drifting bed", {}},
      {"Slow tide",
       {{kDensity, 1.2}, {kLength, 7000}, {kLengthScatter, 40}, {kOctavesDown, 1}, {kOctavesUp, 1}, {kChoice, kNear}, {kAttack, 6000},
        {kRelease, 9000}, {kVelocityScatter, 60}}},
      {"Snowfall",
       {{kDensity, 6}, {kTimeScatter, 100}, {kLength, 350}, {kLengthScatter, 70}, {kOctavesUp, 3}, {kOctaveSpread, 100},
        {kIntervalChance, 25}, {kVelocityScatter, 75}, {kVoices, 16}}},
      {"Shimmer",
       {{kDensity, 14}, {kTimeScatter, 100}, {kLength, 900}, {kOctavesUp, 3}, {kInterval, 9}, {kIntervalChance, 50}, {kVoices, 24},
        {kAttack, 3000}, {kRelease, 6000}, {kVelocityScatter, 70}}},
      {"Night bells",
       {{kDensity, 0.6}, {kTimeScatter, 100}, {kBurst, 4}, {kBurstSpread, 900}, {kLength, 5000}, {kLengthScatter, 30}, {kOctavesUp, 2},
        {kAttack, 0}, {kRelease, 6000}, {kVoices, 16}}},
      {"Deep breath",
       {{kDensity, 2}, {kLength, 5000}, {kOctavesDown, 2}, {kOctavesUp, 0}, {kIntervalChance, 10}, {kAttack, 5000}, {kRelease, 7000}}},
      {"Dust",
       {{kDensity, 45}, {kTimeScatter, 100}, {kChance, 70}, {kLength, 45}, {kLengthScatter, 60}, {kOctavesDown, 1}, {kOctavesUp, 2},
        {kOctaveSpread, 100}, {kChoice, kAny}, {kVelocityScatter, 90}, {kVoices, 16}, {kAttack, 800}, {kRelease, 1500}}},
      {"Granular mist",
       {{kRate, static_cast<int>(Rate::Over256)}, {kTimeScatter, 100}, {kLength, 40}, {kLengthScatter, 70}, {kOctavesUp, 2},
        {kOctaveSpread, 60}, {kChoice, kAny}, {kVelocityScatter, 80}, {kVoices, 24}, {kAttack, 2500}, {kRelease, 5000}}},
      {"Granular freeze",
       {{kRate, static_cast<int>(Rate::Over512)}, {kTimeScatter, 60}, {kLength, 20}, {kLengthScatter, 40}, {kOctavesUp, 1},
        {kOctaveSpread, 25}, {kIntervalChance, 5}, {kChoice, kAny}, {kVelocityScatter, 60}, {kVoices, 16}, {kAttack, 1500}, {kRelease, 3500}}},
      {"Pulsing fog",
       {{kRate, static_cast<int>(Rate::Eighth)}, {kTimeScatter, 12}, {kBurst, 2}, {kBurstSpread, 60}, {kLength, 700}, {kOctavesUp, 1},
        {kVelocityScatter, 60}, {kAttack, 1000}, {kRelease, 3000}}},
  };
  return all;
}

double presetValue(const IPluginBase& plugin, const Preset& preset, int param) {
  if (!isSound(param)) return -1;
  const IParam* at = plugin.GetParam(param);
  for (const auto& [changed, value] : preset.values)
    if (changed == param) return at->ToNormalized(value);
  return at->GetDefault(true);
}

}  // namespace spacelizer
