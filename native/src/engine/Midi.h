#pragma once

#include <cstdint>

namespace spacelizer {

struct MidiEvent {
  /** Samples into the block. */
  int offset = 0;
  uint8_t status = 0, data1 = 0, data2 = 0;
};

/** Where the engine's MIDI goes. */
class MidiSink {
public:
  virtual ~MidiSink() = default;
  virtual void send(const MidiEvent& e) = 0;
};

constexpr int kSustainPedal = 64, kAllSoundOff = 120, kAllNotesOff = 123;

}  // namespace spacelizer
