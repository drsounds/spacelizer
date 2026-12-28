#pragma once

namespace spacelizer {

/** When grains come: so many a second, or in steps of the host's beat. */
enum class Rate { Free, Bar, Half, Quarter, QuarterTriplet, Eighth, EighthTriplet, Sixteenth, SixteenthTriplet, ThirtySecond, SixtyFourth, Over128, Over256, Over512, Count };

/** Notes that are added to each held one. */
enum class Chord { AsPlayed, Fifth, Major, Minor, Sus2, Sus4, Diminished, Augmented, Major6, Minor6, Dominant7, Major7, Minor7, Major9, Minor9, Count };

enum class Scale { Major, Minor, HarmonicMinor, Dorian, Phrygian, Lydian, Mixolydian, MajorPentatonic, MinorPentatonic, WholeTone, Count };

/** Where notes that weren't played may land. */
enum class Fit { Anywhere, Chord, Scale, Count };

/** How a grain chooses among the notes it may have. */
enum class Choice { Any, Another, Near, Count };

/** From the start: a slow cloud of long, soft notes. */
struct Settings {
  // Grains
  Rate rate = Rate::Free;
  /** Grains a second, for Rate::Free. */
  double density = 3;
  /** Percent of the time to the next grain that one may be late. */
  double timeScatter = 85;
  double chance = 100;
  int burst = 1;
  /** Milliseconds that the grains of a burst are spread over. */
  double burstSpread = 120;
  double length = 2500;
  double lengthScatter = 60;
  int voices = 12;

  // Notes
  Chord chord = Chord::AsPlayed;
  /** Semitones, 0 for none. */
  int interval = 7;
  double intervalChance = 15;
  Fit fit = Fit::Chord;
  int scaleRoot = 0;
  Scale scale = Scale::Major;
  int octavesDown = 0, octavesUp = 2;
  double octaveSpread = 70;
  Choice choice = Choice::Another;
  int lowest = 36, highest = 96;

  // Cloud
  double attack = 2000, release = 4000;
  double level = 80;
  double velocityScatter = 45;
  bool latch = false;
  /** 0 is a new cloud each time. */
  int seed = 0;

  // MIDI
  /** 0..15, or -1 for all. */
  int outputChannel = 0;
  /** 0..15, or -1 for all. */
  int inputChannel = -1;
  bool controllers = true;
};

}  // namespace spacelizer
