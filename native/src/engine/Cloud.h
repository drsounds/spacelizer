#pragma once

#include <array>
#include <atomic>
#include <cstdint>

#include "Harmony.h"
#include "Midi.h"
#include "Random.h"
#include "Settings.h"

namespace spacelizer {

/** What the host's song is doing at the start of a block. */
struct Transport {
  bool playing = false;
  double tempo = 120;
  /** In quarter notes. */
  double position = 0;
};

/** One note that was sent, for the interface. */
struct Grain {
  int note = 0, velocity = 0;
  /** Milliseconds. */
  int length = 0;
};

/** For the interface: written by the audio thread, read by any other. */
class Display {
public:
  static constexpr uint32_t kGrains = 512;

  void add(const Grain& grain) {
    const uint32_t at = mWritten.load(std::memory_order_relaxed);
    mGrains[at % kGrains] = static_cast<uint32_t>(grain.length) << 14 | grain.velocity << 7 | grain.note;
    mWritten.store(at + 1, std::memory_order_release);
  }
  /** How many there have been. The last kGrains of them can be read. */
  uint32_t written() const { return mWritten.load(std::memory_order_acquire); }
  Grain grain(uint32_t at) const {
    const uint32_t bits = mGrains[at % kGrains];
    return {static_cast<int>(bits & 127), static_cast<int>(bits >> 7 & 127), static_cast<int>(bits >> 14)};
  }

  /** The notes the cloud is made of, 64 to a number. */
  std::array<std::atomic<uint64_t>, 2> source{};
  /** Grains that sound now. */
  std::atomic<int> voices{0};
  /** How far the cloud has faded in, 0..1. */
  std::atomic<float> level{0};

private:
  std::array<std::atomic<uint32_t>, kGrains> mGrains{};
  std::atomic<uint32_t> mWritten{0};
};

/**
 * Turns held notes into a cloud of short ones, scattered over time, chord and octaves. Where the
 * host cuts its blocks makes no difference to what is played.
 */
class Cloud {
public:
  /** What the host sends, in any order, before the block it is in. */
  void receive(const MidiEvent& e);
  void process(int frames, double sampleRate, const Settings& settings, const Transport& transport, MidiSink& out);

  /** Ends everything at once. */
  void stop(MidiSink& out, int offset = 0);
  /** Does so with the next block. From any thread. */
  void askToStop() { mStopAsked = true; }

  const Display& display() const { return mDisplay; }

private:
  struct Key {
    /** `held` is by the pedal or the latch, after the key itself was let go. */
    bool down = false, held = false;
    int velocity = 0;
    /** When it was let go, if the cloud fades out with it. */
    int64_t released = -1;
    bool sounds() const { return down || held; }
  };
  static constexpr int64_t kNever = INT64_MAX;
  static constexpr int kWaiting = 8192, kInput = 512;

  void handle(const MidiEvent& e, MidiSink& out);
  void press(int note, int velocity);
  void letGo(int note);
  void letGoOfHeld();
  void begin();
  void advance(int64_t to);
  /** Puts the next step on the host's beat again, after a jump or a change of rate. */
  void findStep();
  void step();
  void play(MidiSink& out);
  void endVoice(int note, MidiSink& out);
  bool anySounding() const { return mSounding > 0; }
  /** What the cloud is made of now, each note once for each key it comes from. */
  void findSource();
  int chooseNote(int from);
  void show();

  int64_t samples(double milliseconds) const { return static_cast<int64_t>(milliseconds * mSampleRate / 1000); }
  int offset() const { return static_cast<int>(mNow - mBlock); }
  double stepLength() const;

  Settings mSettings;
  double mSampleRate = 48000, mTempo = 120;
  bool mPlaying = false;

  /** Samples since the plugin was made: now, and the start of this block. */
  int64_t mNow = 0, mBlock = 0;
  /** The beat at the start of this block. */
  double mBeat = 0;

  std::array<MidiEvent, kInput> mInput;
  int mInputs = 0;

  std::array<Key, 128> mKeys;
  /** Keys down or held. */
  int mSounding = 0;
  int64_t mLastRelease = -1;
  bool mPedal = false;

  bool mActive = false;
  double mLevel = 0;
  /** When the next step is, in samples, and in beats if it follows them. */
  double mStep = 0, mStepBeat = 0;
  bool mFirstStep = false;

  /** When grains are due that a step has already made: a heap, the first one in front. */
  std::array<int64_t, kWaiting> mWaiting;
  int mWaits = 0;

  std::array<int64_t, 128> mEnds = [] {
    std::array<int64_t, 128> ends;
    ends.fill(kNever);
    return ends;
  }();
  int mVoices = 0;
  int mVoiceChannel = 0;

  struct Source {
    int note, velocity;
  };
  std::array<Source, 128 * 5> mSource;
  int mSources = 0;
  PitchSet mSourceSet = 0;
  bool mSourceKnown = false;

  Random mRandom{0x5ace1e55};
  int mLast = -1;

  Display mDisplay;
  std::atomic<bool> mStopAsked{false};
};

}  // namespace spacelizer
