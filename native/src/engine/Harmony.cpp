#include "Harmony.h"

#include <initializer_list>

namespace spacelizer {

PitchSet notesOf(Scale scale, int root) {
  const auto from = [root](std::initializer_list<int> steps) {
    PitchSet set = 0;
    for (int step : steps) set = static_cast<PitchSet>(set | 1 << pitchClass(root + step));
    return set;
  };
  switch (scale) {
    case Scale::Minor: return from({0, 2, 3, 5, 7, 8, 10});
    case Scale::HarmonicMinor: return from({0, 2, 3, 5, 7, 8, 11});
    case Scale::Dorian: return from({0, 2, 3, 5, 7, 9, 10});
    case Scale::Phrygian: return from({0, 1, 3, 5, 7, 8, 10});
    case Scale::Lydian: return from({0, 2, 4, 6, 7, 9, 11});
    case Scale::Mixolydian: return from({0, 2, 4, 5, 7, 9, 10});
    case Scale::MajorPentatonic: return from({0, 2, 4, 7, 9});
    case Scale::MinorPentatonic: return from({0, 3, 5, 7, 10});
    case Scale::WholeTone: return from({0, 2, 4, 6, 8, 10});
    default: return from({0, 2, 4, 5, 7, 9, 11});
  }
}

int nearestIn(PitchSet set, int note) {
  for (int away = 0; away <= 6; away++) {
    if (has(set, note - away)) return note - away;
    if (has(set, note + away)) return note + away;
  }
  return note;
}

ChordNotes notesOf(Chord chord) {
  switch (chord) {
    case Chord::Fifth: return {{0, 7}, 2};
    case Chord::Major: return {{0, 4, 7}, 3};
    case Chord::Minor: return {{0, 3, 7}, 3};
    case Chord::Sus2: return {{0, 2, 7}, 3};
    case Chord::Sus4: return {{0, 5, 7}, 3};
    case Chord::Diminished: return {{0, 3, 6}, 3};
    case Chord::Augmented: return {{0, 4, 8}, 3};
    case Chord::Major6: return {{0, 4, 7, 9}, 4};
    case Chord::Minor6: return {{0, 3, 7, 9}, 4};
    case Chord::Dominant7: return {{0, 4, 7, 10}, 4};
    case Chord::Major7: return {{0, 4, 7, 11}, 4};
    case Chord::Minor7: return {{0, 3, 7, 10}, 4};
    case Chord::Major9: return {{0, 4, 7, 11, 14}, 5};
    case Chord::Minor9: return {{0, 3, 7, 10, 14}, 5};
    default: return {};
  }
}

double beatsOf(Rate rate) {
  switch (rate) {
    case Rate::Bar: return 4;
    case Rate::Half: return 2;
    case Rate::Quarter: return 1;
    case Rate::QuarterTriplet: return 2.0 / 3;
    case Rate::Eighth: return 0.5;
    case Rate::EighthTriplet: return 1.0 / 3;
    case Rate::Sixteenth: return 0.25;
    case Rate::SixteenthTriplet: return 0.5 / 3;
    case Rate::ThirtySecond: return 0.125;
    case Rate::SixtyFourth: return 4.0 / 64;
    case Rate::Over128: return 4.0 / 128;
    case Rate::Over256: return 4.0 / 256;
    case Rate::Over512: return 4.0 / 512;
    default: return 0;
  }
}

std::string noteName(int note) {
  static constexpr const char* kNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return kNames[pitchClass(note)] + std::to_string((note - pitchClass(note)) / 12 - 1);
}

}  // namespace spacelizer
