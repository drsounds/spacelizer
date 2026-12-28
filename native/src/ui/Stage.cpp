#include "Stage.h"

#include <algorithm>
#include <cmath>

#include "../plugin/Spacelizer.h"

namespace spacelizer::ui {

namespace {

constexpr float kCorner = 10;
/** Seconds from one side of the stage to the other. */
constexpr double kSpan = 8;
/** Grains drawn at a time. Thousands would only be slower to draw, not to tell apart. */
constexpr size_t kMostDrawn = 1500;

void drawCard(IGraphics& g, const IRECT& bounds, const char* title) {
  g.FillRoundRect(kPanel, bounds, kCorner);
  g.DrawText(letters(13, faded(kCream, 0.5)), title, bounds.GetPadded(-14, -8, -14, 0).GetFromTop(14));
}

IColor mix(const IColor& a, const IColor& b, double share) { return IColor::LinearInterpolateBetween(a, b, static_cast<float>(share)); }

}  // namespace

StageControl::StageControl(const IRECT& bounds, Spacelizer& plugin) : IControl(bounds), mPlugin(plugin) {
  // Those from before the window was opened have no time.
  mRead = plugin.display().written();
}

void StageControl::collect(Clock::time_point now) {
  const Display& display = mPlugin.display();
  const uint32_t written = display.written();
  if (written - mRead > Display::kGrains) mRead = written - Display::kGrains;
  for (; mRead != written; mRead++) mSeen.push_back({display.grain(mRead), now});
  const auto gone = [&](const Seen& seen) {
    return std::chrono::duration<double>(now - seen.time).count() - seen.grain.length / 1000.0 > kSpan;
  };
  mSeen.erase(std::remove_if(mSeen.begin(), mSeen.end(), gone), mSeen.end());
  while (mSeen.size() > kMostDrawn) mSeen.pop_front();
}

int StageControl::noteAt(float y) const {
  const float share = (mRECT.B - 14 - y) / (mRECT.H() - 28);
  return std::clamp(mLow + static_cast<int>(std::lround(share * (mHigh - mLow))), mLow, mHigh);
}

float StageControl::heightOf(int note) const {
  return mRECT.B - 14 - (mRECT.H() - 28) * static_cast<float>(note - mLow) / static_cast<float>(mHigh - mLow);
}

bool StageControl::playsFrom(int note) const {
  return note >= 0 && note < 128 && mPlugin.display().source[note / 64].load(std::memory_order_relaxed) >> note % 64 & 1;
}

void StageControl::Draw(IGraphics& g) {
  const auto now = Clock::now();
  collect(now);
  const Settings s = readSettings(mPlugin);
  const int low = std::min(s.lowest, s.highest), high = std::max(s.lowest, s.highest);
  // Never less than two octaves, or a semitone would be a step on a ladder.
  mLow = std::max(0, std::min(low, high - 24));
  mHigh = std::min(127, std::max(high, mLow + 24));

  fillBands(g, mRECT, {{kNight, 0}, {kViolet, 0.55f}, {kRose, 0.85f}, {kDusk, 1}}, kCorner);
  g.PathClipRegion(mRECT.GetPadded(-1));

  for (int note = (mLow + 11) / 12 * 12; note <= mHigh; note += 12) {
    const float y = heightOf(note);
    g.DrawLine(faded(kCream, 0.09), mRECT.L, y, mRECT.R, y);
    g.DrawText(letters(12, faded(kCream, 0.4)), noteName(note).c_str(), IRECT(mRECT.L + 8, y - 15, mRECT.L + 60, y - 1));
  }
  for (int note = mLow; note <= mHigh; note++)
    if (playsFrom(note)) g.DrawLine(faded(kGold, 0.35), mRECT.L, heightOf(note), mRECT.R, heightOf(note), nullptr, 1.5f);

  // Now is near the right side, so the end of a long note can be seen coming.
  const float nowAt = mRECT.R - mRECT.W() * 0.12f, second = mRECT.W() * 0.88f / static_cast<float>(kSpan);
  for (const Seen& seen : mSeen) {
    const double age = std::chrono::duration<double>(now - seen.time).count(), length = seen.grain.length / 1000.0;
    const double loud = seen.grain.velocity / 127.0;
    const bool sounds = age < length;
    const float x = nowAt - static_cast<float>(age) * second, y = heightOf(seen.grain.note);
    const float end = std::max(x + 2, std::min(x + static_cast<float>(length) * second, nowAt));
    const float size = 3 + 7 * static_cast<float>(loud);
    const double old = std::clamp(1 - (age - length) / kSpan, 0.0, 1.0);
    const IColor color = mix(kVolumeColor, kPitchColor, std::clamp((seen.grain.note - mLow) / double(mHigh - mLow), 0.0, 1.0));
    const double alpha = (sounds ? 0.85 : 0.5 * old) * (0.35 + 0.65 * loud);
    g.FillRoundRect(faded(color, alpha * 0.55), IRECT(x, y - size / 2, end, y + size / 2), size / 2);
    g.FillCircle(faded(color, alpha), x, y, size * 0.75f);
    // A flash as it is struck.
    if (age < 0.5) g.FillCircle(faded(kCream, (0.5 - age) * 0.9 * loud), x, y, size * static_cast<float>(1 + age * 4));
  }
  g.PathClipRegion();

  if (mSeen.empty() && mHeld < 0) {
    const char* hint = "Play a chord in the piano roll, or press here to hold a note.";
    const IRECT box = mRECT.GetCentredInside(430, 36);
    g.FillRoundRect(kPanel, box, 18);
    g.DrawText(letters(16, kCream, EAlign::Center), hint, box);
  }
  g.DrawRoundRect(kLine, mRECT, kCorner);
}

void StageControl::hold(int note) {
  if (note == mHeld) return;
  // The new one first: the cloud goes on.
  const int before = mHeld;
  mHeld = note;
  if (note >= 0) mPlugin.playNote(note, true);
  if (before >= 0) mPlugin.playNote(before, false);
}

void StageControl::OnMouseDown(float, float y, const IMouseMod& mod) {
  if (!mod.R) hold(noteAt(y));
}

void StageControl::OnMouseDrag(float, float y, float, float, const IMouseMod&) {
  if (mHeld >= 0) hold(noteAt(y));
}

// --- SourceControl ---

void SourceControl::Draw(IGraphics& g) {
  drawCard(g, mRECT, "PLAYS FROM");
  std::string names;
  int count = 0;
  for (int note = 0; note < 128; note++) {
    if (!(mPlugin.display().source[note / 64].load(std::memory_order_relaxed) >> note % 64 & 1)) continue;
    if (++count > 10) {
      names += " \u2026";
      break;
    }
    names += (names.empty() ? "" : "  ") + noteName(note);
  }
  const IRECT inside = mRECT.GetPadded(-14, -26, -14, -12);
  if (names.empty()) names = "\u2013";
  g.DrawText(letters(count > 5 ? 22.f : 32.f, count ? kCream : faded(kCream, 0.4), EAlign::Near, kSemiBold), names.c_str(), inside);
}

// --- DensityControl ---

void DensityControl::Draw(IGraphics& g) {
  drawCard(g, mRECT, "SOUNDING NOW");
  const Display& display = mPlugin.display();
  const int voices = display.voices.load(std::memory_order_relaxed), most = mPlugin.GetParam(kVoices)->Int();
  const IRECT inside = mRECT.GetPadded(-14, -26, -14, -14);
  g.DrawText(letters(32, voices ? kCream : faded(kCream, 0.4), EAlign::Near, kSemiBold), std::to_string(voices).c_str(), inside.GetReducedFromBottom(10));
  g.DrawText(letters(15, faded(kCream, 0.5), EAlign::Far), ("of " + std::to_string(most)).c_str(), inside.GetReducedFromBottom(10));
  const IRECT bar = inside.GetFromBottom(5);
  g.FillRoundRect(faded(kCream, 0.12), bar, 2.5f);
  const float level = display.level.load(std::memory_order_relaxed);
  if (level > 0.01f) g.FillRoundRect(kPitchColor, bar.FracRectHorizontal(level), 2.5f);
}

}  // namespace spacelizer::ui
