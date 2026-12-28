#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "Settings.h"

namespace spacelizer {

/** A set of the twelve notes of an octave, one bit each, C first. */
using PitchSet = uint16_t;

inline int pitchClass(int note) { return (note % 12 + 12) % 12; }
inline bool has(PitchSet set, int note) { return set >> pitchClass(note) & 1; }

PitchSet notesOf(Scale scale, int root);
/** The note of the set that is closest, the lower of two. An empty set changes nothing. */
int nearestIn(PitchSet set, int note);

/** Semitones over the note a chord is built on, which comes first. */
struct ChordNotes {
  std::array<int, 5> notes{};
  int count = 1;
};
ChordNotes notesOf(Chord chord);

/** Beats from one grain to the next. 0 for Rate::Free. */
double beatsOf(Rate rate);

/** Middle C, note 60, is C4. */
std::string noteName(int note);

}  // namespace spacelizer
