#pragma once

#include <chrono>
#include <deque>

#include "../engine/Cloud.h"
#include "Theme.h"

class Spacelizer;

namespace spacelizer::ui {

/** The cloud: each grain where it is in time and pitch, and the held notes it comes from. */
class StageControl final : public IControl {
public:
  StageControl(const IRECT& bounds, Spacelizer& plugin);
  ~StageControl() override { letGo(); }

  void Draw(IGraphics& g) override;
  bool IsDirty() override { return true; }
  /** The mouse holds a note, for trying a sound without a keyboard. */
  void OnMouseDown(float x, float y, const IMouseMod& mod) override;
  void OnMouseDrag(float x, float y, float dX, float dY, const IMouseMod& mod) override;
  void OnMouseUp(float x, float y, const IMouseMod& mod) override { letGo(); }

private:
  using Clock = std::chrono::steady_clock;
  struct Seen {
    Grain grain;
    Clock::time_point time;
  };

  void collect(Clock::time_point now);
  int noteAt(float y) const;
  float heightOf(int note) const;
  void hold(int note);
  void letGo() { hold(-1); }
  bool playsFrom(int note) const;

  Spacelizer& mPlugin;
  std::deque<Seen> mSeen;
  uint32_t mRead = 0;
  int mHeld = -1;
  /** The notes at the bottom and the top, which follow the range that is set. */
  int mLow = 36, mHigh = 96;
};

/** The notes the cloud is made of now. */
class SourceControl final : public IControl {
public:
  SourceControl(const IRECT& bounds, Spacelizer& plugin) : IControl(bounds), mPlugin(plugin) { mIgnoreMouse = true; }
  void Draw(IGraphics& g) override;
  bool IsDirty() override { return true; }

private:
  Spacelizer& mPlugin;
};

/** How dense and how loud the cloud is now. */
class DensityControl final : public IControl {
public:
  DensityControl(const IRECT& bounds, Spacelizer& plugin) : IControl(bounds), mPlugin(plugin) { mIgnoreMouse = true; }
  void Draw(IGraphics& g) override;
  bool IsDirty() override { return true; }

private:
  Spacelizer& mPlugin;
};

}  // namespace spacelizer::ui
