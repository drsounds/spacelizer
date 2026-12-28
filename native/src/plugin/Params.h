#pragma once

#include <vector>

#include "../engine/Settings.h"
#include "IPlugPluginBase.h"

namespace spacelizer {

/**
 * Everything the host can automate. Projects store the values in this order: new ones go last,
 * and none may be taken away.
 */
enum Param {
  // Grains
  kRate,
  kDensity,
  kTimeScatter,
  kChance,
  kBurst,
  kBurstSpread,
  kLength,
  kLengthScatter,
  kVoices,
  // Notes
  kChord,
  kInterval,
  kIntervalChance,
  kFit,
  kScaleRoot,
  kScale,
  kOctavesDown,
  kOctavesUp,
  kOctaveSpread,
  kChoice,
  kLowest,
  kHighest,
  // The cloud
  kAttack,
  kRelease,
  kLevel,
  kVelocityScatter,
  kLatch,
  kSeed,
  // MIDI
  kOutputChannel,
  kInputChannel,
  kControllers,
  kNumParams
};

void defineParams(iplug::IPluginBase& plugin);
/** What a parameter is for, in a sentence or two. May be empty. */
const char* helpFor(int param);

Settings readSettings(const iplug::IPluginBase& plugin);

/** A sound to begin from. It leaves the scale, the range of notes and the MIDI channels alone. */
struct Preset {
  const char* name;
  /** What differs from the start. */
  std::vector<std::pair<int, double>> values;
};
const std::vector<Preset>& presets();
/** What the preset gives a parameter, as a normalized value, or -1 if it leaves it alone. */
double presetValue(const iplug::IPluginBase& plugin, const Preset& preset, int param);

}  // namespace spacelizer
