#include <cstdio>
#include <cstring>

#include "midi.h"
#include "platform.h"
#include "dsi_clock.h"

extern "C" {
#include "pal/pal.h"
}

namespace gow {
namespace {
constexpr int slot = 0;
constexpr int volume = 100;
constexpr uint32_t pcmRate = 22050;
constexpr long maxPcmBytes = 2 * 1024 * 1024;
std::vector<NjaEvent> events;
Player* active = nullptr;
double loopEnds = 0;
int loopsRemaining = 0;

std::vector<int16_t> loadPcm(const Arr<int8_t>& midi) {
  uint32_t hash = 2166136261u;
  for (int i = 0; i < midi.length(); ++i)
    hash = (hash ^ uint8_t(midi[i])) * 16777619u;
  char name[32];
  std::snprintf(name, sizeof name, "/%08lx-%d.pcm", static_cast<unsigned long>(hash), midi.length());
  const std::string path = Platform::dataDir + "/../audio" + name;
  std::unique_ptr<FILE, decltype(&std::fclose)> file(std::fopen(path.c_str(), "rb"), std::fclose);
  if (!file || std::fseek(file.get(), 0, SEEK_END) != 0) return {};
  const long size = std::ftell(file.get());
  if (size < 4 || size > maxPcmBytes || size % 4 || std::fseek(file.get(), 0, SEEK_SET) != 0)
    return {};
  std::vector<int16_t> samples(static_cast<size_t>(size) / sizeof(int16_t));
  if (std::fread(samples.data(), sizeof(int16_t), samples.size(), file.get()) != samples.size())
    return {};
  return samples;
}
}

bool Player::isMidi() const {
  return data.length() >= 4 && std::memcmp(data.data(), "MThd", 4) == 0;
}

void Player::prefetch() {
  if (audioPrepared_ || !isMidi()) return;
  try {
    pcm_ = loadPcm(data);
  } catch (const std::bad_alloc&) {
    // Keep the low-memory synthesizer available if the sample cannot fit.
  }
  if (pcm_.empty()) seq_ = parseMidi(data);
  audioPrepared_ = true;
}

void Player::start() {
  prefetch();
  if (pcm_.empty() && (!seq_ || seq_->events.empty() || seq_->lengthMs <= 0)) return;
  if (active) active->stop();
  if (pcm_.empty()) {
    events.reserve(seq_->events.size());
    for (const auto& event : seq_->events)
      events.push_back({uint32_t(event.ms), uint8_t(event.msg), uint8_t(event.msg >> 8),
                        uint8_t(event.msg >> 16), 0});
  }
  active = this;
  loopsRemaining = loops_;
  state_ = 400;
  loopEnds = 0;
  pumpLoops();
}

void Player::stop() {
  if (active == this) {
    pal_audio_stop(slot);
    active = nullptr;
    events.clear();
  }
  state_ = 300;
}

void Player::close() {
  stop();
  seq_.reset();
  std::vector<int16_t>().swap(pcm_);
  audioPrepared_ = false;
  data = {};
  state_ = 0;
}

int Player::getState() {
  pumpLoops();
  return state_;
}

void Player::pumpLoops() {
  if (!active || dsiNowMs() < loopEnds) return;
  if (loopEnds != 0 && loopsRemaining == 1) {
    active->stop();
    return;
  }
  if (loopEnds != 0 && loopsRemaining > 1) --loopsRemaining;
  if (!active->pcm_.empty()) {
    const auto& samples = active->pcm_;
    pal_audio_pcm(slot, samples.data(), samples.size(), pcmRate, 0, volume);
    loopEnds = dsiNowMs() + samples.size() * 1000.0 / pcmRate;
  } else {
    pal_audio_song(slot, events.data(), events.size(), 0, volume);
    loopEnds = dsiNowMs() + active->seq_->lengthMs;
  }
}
}
