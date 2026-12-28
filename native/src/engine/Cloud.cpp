#include "Cloud.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>

namespace spacelizer {

namespace {

/** The notes of a chord are rarely let go of at once. Those of the last moment fade out together. */
constexpr double kTogether = 60;
/** Where a cloud that fades in starts, so its first grains are heard. */
constexpr double kFirstLevel = 0.2;
/** Beats that a note may come after a step and still be on it: positions are rounded to samples. */
constexpr double kSlack = 1e-3;
constexpr double kShortest = 1;

}  // namespace

void Cloud::receive(const MidiEvent& e) {
  if (mInputs == kInput) return askToStop();
  // Hosts may send notes and controllers one after the other.
  int at = mInputs++;
  for (; at > 0 && mInput[at - 1].offset > e.offset; at--) mInput[at] = mInput[at - 1];
  mInput[at] = e;
}

double Cloud::stepLength() const {
  const double beats = beatsOf(mSettings.rate);
  return beats > 0 ? beats * mSampleRate * 60 / mTempo : mSampleRate / std::max(0.01, mSettings.density);
}

void Cloud::process(int frames, double sampleRate, const Settings& settings, const Transport& transport, MidiSink& out) {
  if (mStopAsked.exchange(false)) {
    mInputs = 0;
    stop(out);
  }

  const double lengthBefore = stepLength();
  const bool rateChanged = settings.rate != mSettings.rate;
  const bool stopped = mPlaying && !transport.playing;
  const bool jumped = transport.playing && (!mPlaying || std::abs(transport.position - mBeat) > 0.02);
  if (settings.outputChannel != mVoiceChannel) {
    for (int note = 0; note < 128 && mVoices > 0; note++) endVoice(note, out);
    mVoiceChannel = settings.outputChannel;
  }
  const bool unlatched = mSettings.latch && !settings.latch;
  mSettings = settings;
  mSampleRate = sampleRate;
  if (transport.tempo > 0) mTempo = transport.tempo;
  mPlaying = transport.playing;
  if (mPlaying) mBeat = transport.position;
  mSourceKnown = false;
  if ((unlatched && !mPedal) || (stopped && settings.latch)) letGoOfHeld();

  if (beatsOf(mSettings.rate) > 0) {
    if (jumped || rateChanged) findStep();
    mStep = static_cast<double>(mNow) + (mStepBeat - mBeat) * mSampleRate * 60 / mTempo;
  } else {
    // A new density counts from now, not from the next grain.
    mStep = static_cast<double>(mNow) + std::max(0.0, mStep - static_cast<double>(mNow)) * stepLength() / lengthBefore;
  }

  const int64_t end = mNow + frames;
  int input = 0;
  while (true) {
    int64_t next = end;
    if (input < mInputs) next = std::min<int64_t>(next, mBlock + std::max(0, mInput[input].offset));
    if (mVoices > 0) next = std::min(next, *std::min_element(mEnds.begin(), mEnds.end()));
    if (mActive) {
      next = std::min(next, static_cast<int64_t>(std::ceil(mStep - 1e-3)));
      if (mWaits > 0) next = std::min(next, mWaiting[0]);
    }
    advance(std::max(next, mNow));
    if (mNow >= end) break;

    for (int note = 0; note < 128 && mVoices > 0; note++)
      if (mEnds[note] <= mNow) endVoice(note, out);
    while (input < mInputs && mBlock + mInput[input].offset <= mNow) handle(mInput[input++], out);
    if (!mActive) continue;
    if (mStep - 1e-3 <= static_cast<double>(mNow)) step();
    while (mWaits > 0 && mWaiting[0] <= mNow) {
      std::pop_heap(mWaiting.begin(), mWaiting.begin() + mWaits--, std::greater<>());
      play(out);
    }
  }
  // Those that say they are later than the block are in the next one.
  int left = 0;
  for (; input < mInputs; input++) {
    mInput[left] = mInput[input];
    mInput[left++].offset -= frames;
  }
  mInputs = left;
  mBlock = end;
  mBeat += frames * mTempo / 60 / mSampleRate;
  show();
}

void Cloud::advance(int64_t to) {
  const double by = static_cast<double>(to - mNow);
  mNow = to;
  if (!mActive || by <= 0) return;
  const double fade = (anySounding() ? mSettings.attack : mSettings.release) * mSampleRate / 1000;
  const double change = fade > 0 ? by / fade : 1;
  mLevel = std::clamp(mLevel + (anySounding() ? change : -change), 0.0, 1.0);
  if (mLevel <= 0) {
    mActive = false;
    mWaits = 0;
    mSourceKnown = false;
  }
}

// --- The keys ---

void Cloud::handle(const MidiEvent& e, MidiSink& out) {
  const int channel = e.status & 0x0F;
  if (mSettings.inputChannel >= 0 && channel != mSettings.inputChannel) return;
  const int kind = e.status >> 4, data1 = e.data1 & 127, data2 = e.data2 & 127;
  if (kind == 9 && data2 > 0) return press(data1, data2);
  if (kind == 8 || kind == 9) return letGo(data1);
  if (kind == 0xB && data1 == kSustainPedal) {
    // The synthesizer doesn't get it: it would hold every grain.
    mPedal = data2 >= 64;
    if (!mPedal && !mSettings.latch) letGoOfHeld();
    return;
  }
  const bool ends = kind == 0xB && (data1 == kAllNotesOff || data1 == kAllSoundOff);
  if (ends) stop(out, offset());
  // Pressure on one key means nothing to grains of other notes.
  if (kind == 0xA || kind == 0xF || (!mSettings.controllers && !ends)) return;
  out.send({offset(), static_cast<uint8_t>(kind << 4 | mSettings.outputChannel), e.data1, e.data2});
}

void Cloud::press(int note, int velocity) {
  // A new chord takes the place of the latched one.
  if (mSettings.latch && !mPedal && std::none_of(mKeys.begin(), mKeys.end(), [](const Key& key) { return key.down; }))
    letGoOfHeld();
  Key& key = mKeys[note];
  if (!key.sounds()) mSounding++;
  key = {true, false, velocity, -1};
  mSourceKnown = false;
  if (!mActive) begin();
}

void Cloud::letGo(int note) {
  Key& key = mKeys[note];
  if (!key.down) return;
  key.down = false;
  if (mSettings.latch || mPedal) {
    key.held = true;
    return;
  }
  key.released = mLastRelease = mNow;
  mSounding--;
  mSourceKnown = false;
}

void Cloud::letGoOfHeld() {
  for (Key& key : mKeys) {
    if (!key.held) continue;
    key.held = false;
    key.released = mLastRelease = mNow;
    mSounding--;
  }
  mSourceKnown = false;
}

void Cloud::stop(MidiSink& out, int at) {
  for (int note = 0; note < 128 && mVoices > 0; note++) {
    if (mEnds[note] == kNever) continue;
    out.send({at, static_cast<uint8_t>(0x80 | mVoiceChannel), static_cast<uint8_t>(note), 0});
    mEnds[note] = kNever;
    mVoices--;
  }
  mKeys.fill({});
  mSounding = mWaits = 0;
  mActive = mPedal = mSourceKnown = false;
  mLevel = 0;
  show();
}

// --- The grains ---

void Cloud::begin() {
  mActive = true;
  mWaits = 0;
  mLevel = mSettings.attack > 0 ? kFirstLevel : 1;
  mFirstStep = true;
  if (mSettings.seed > 0) {
    // The same place in the song sounds the same each time. A quarter of a beat is wide enough for
    // rounding not to matter, wherever notes are likely to be.
    const double beat = mBeat + offset() * mTempo / 60 / mSampleRate;
    const uint64_t place = mPlaying ? static_cast<uint64_t>(std::llround(beat * 4)) : 0;
    mRandom = Random(static_cast<uint64_t>(mSettings.seed) << 40 ^ place);
    mLast = -1;
  }
  if (beatsOf(mSettings.rate) > 0) findStep();
  else mStep = static_cast<double>(mNow);
}

void Cloud::findStep() {
  const double perSample = mTempo / 60 / mSampleRate, beat = mBeat + offset() * perSample;
  const double beats = beatsOf(mSettings.rate);
  // On its own there is no beat to wait for.
  mStepBeat = mPlaying ? std::ceil((beat - kSlack) / beats) * beats : beat;
  mStep = static_cast<double>(mBlock) + (mStepBeat - mBeat) / perSample;
  mStep = std::max(mStep, static_cast<double>(mNow));
}

void Cloud::step() {
  const double length = stepLength();
  // The first grain of a cloud answers the key at once.
  const bool atOnce = mFirstStep && beatsOf(mSettings.rate) <= 0;
  for (int i = 0; i < mSettings.burst; i++) {
    // Always the same number of throws, so one setting doesn't upset the rest.
    const double late = mRandom.next(), spread = mRandom.next();
    const bool comes = mRandom.chance(mSettings.chance / 100);
    if (!comes || mWaits == kWaiting) continue;
    const double wait = (atOnce ? 0 : late * length * mSettings.timeScatter / 100) +
                        (i == 0 ? 0 : spread * mSettings.burstSpread * mSampleRate / 1000);
    mWaiting[mWaits++] = mNow + static_cast<int64_t>(wait);
    std::push_heap(mWaiting.begin(), mWaiting.begin() + mWaits, std::greater<>());
  }
  mFirstStep = false;
  mStepBeat += beatsOf(mSettings.rate);
  mStep += length;
}

void Cloud::findSource() {
  mSourceKnown = true;
  mSources = 0;
  mSourceSet = 0;
  const auto counts = [&](const Key& key) {
    if (anySounding()) return key.sounds();
    return mActive && key.released >= 0 && mLastRelease - key.released <= samples(kTogether);
  };
  const ChordNotes chord = notesOf(mSettings.chord);
  const PitchSet scale = notesOf(mSettings.scale, mSettings.scaleRoot);
  for (int note = 0; note < 128; note++) {
    const Key& key = mKeys[note];
    if (!counts(key)) continue;
    for (int i = 0; i < chord.count; i++) {
      int added = note + chord.notes[i];
      if (i > 0 && mSettings.fit == Fit::Scale) added = nearestIn(scale, added);
      if (added > 127) continue;
      mSource[mSources++] = {added, key.velocity};
      mSourceSet = static_cast<PitchSet>(mSourceSet | 1 << pitchClass(added));
    }
  }
}

int Cloud::chooseNote(int from) {
  int note = from;
  const double octave = mRandom.next(), spread = mRandom.next(), interval = mRandom.next();
  if (spread < mSettings.octaveSpread / 100)
    note += 12 * (static_cast<int>(octave * (mSettings.octavesDown + mSettings.octavesUp + 1)) - mSettings.octavesDown);
  if (mSettings.interval != 0 && interval < mSettings.intervalChance / 100) {
    note += mSettings.interval;
    if (mSettings.fit == Fit::Chord) note = nearestIn(mSourceSet, note);
    if (mSettings.fit == Fit::Scale) note = nearestIn(notesOf(mSettings.scale, mSettings.scaleRoot), note);
  }
  const int low = std::min(mSettings.lowest, mSettings.highest), high = std::max(mSettings.lowest, mSettings.highest);
  while (note < low) note += 12;
  while (note > high) note -= 12;
  // A range of less than an octave may not have the note at all.
  return note < low || note < 0 || note > 127 ? -1 : note;
}

void Cloud::play(MidiSink& out) {
  if (!mSourceKnown) findSource();
  if (mSources == 0) return;

  // Several are drawn, and the one that suits best is played. A note that still sounds is only
  // struck again when there is no other.
  constexpr int kDraws = 6;
  int note = -1, velocity = 0;
  double best = 1e9;
  for (int i = 0; i < kDraws; i++) {
    const Source& source = mSource[mRandom.below(mSources)];
    const int drawn = chooseNote(source.note);
    if (drawn < 0) continue;
    double cost = mEnds[drawn] != kNever ? 1000 : 0;
    if (mSettings.choice != Choice::Any && drawn == mLast) cost += 500;
    if (mSettings.choice == Choice::Near && mLast >= 0) cost += std::abs(drawn - mLast);
    if (cost >= best) continue;
    best = cost;
    note = drawn;
    velocity = source.velocity;
  }
  const double softer = mRandom.next() * mSettings.velocityScatter / 100;
  const double shorter = mRandom.next() * mSettings.lengthScatter / 100;
  if (note < 0) return;
  const int strength = static_cast<int>(std::lround(velocity * mLevel * mSettings.level / 100 * (1 - softer)));
  if (strength < 1) return;

  if (mEnds[note] != kNever) endVoice(note, out);
  while (mVoices >= std::max(1, mSettings.voices))
    endVoice(static_cast<int>(std::min_element(mEnds.begin(), mEnds.end()) - mEnds.begin()), out);

  const double length = std::max(kShortest, mSettings.length * (1 - shorter));
  mEnds[note] = mNow + std::max<int64_t>(1, samples(length));
  mVoices++;
  mLast = note;
  const uint8_t loud = static_cast<uint8_t>(std::min(strength, 127));
  out.send({offset(), static_cast<uint8_t>(0x90 | mVoiceChannel), static_cast<uint8_t>(note), loud});
  mDisplay.add({note, loud, static_cast<int>(length)});
}

void Cloud::endVoice(int note, MidiSink& out) {
  if (mEnds[note] == kNever) return;
  mEnds[note] = kNever;
  mVoices--;
  out.send({offset(), static_cast<uint8_t>(0x80 | mVoiceChannel), static_cast<uint8_t>(note), 0});
}

void Cloud::show() {
  if (!mSourceKnown) findSource();
  std::array<uint64_t, 2> notes{};
  for (int i = 0; i < mSources; i++) notes[mSource[i].note / 64] |= uint64_t{1} << mSource[i].note % 64;
  for (int i = 0; i < 2; i++) mDisplay.source[i].store(notes[i], std::memory_order_relaxed);
  mDisplay.voices.store(mVoices, std::memory_order_relaxed);
  mDisplay.level.store(static_cast<float>(mLevel), std::memory_order_relaxed);
}

}  // namespace spacelizer
