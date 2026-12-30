// Achievements: see port_achievements.h.
#include "port_achievements.h"

#include "port_disc_verify.h"
#include "port_guest_memory.h"
#include "port_log.h"
#include "port_note_toast.h"
#include "port_overlay_internal.h"
#include "port_randomizer.h"
#include "vr/openxr_integration.h"
#include "vr/vr_host.h"

#include <algorithm>
#include <array>
#include <string>
#include <deque>
#include <memory>

namespace PortAchievements {
namespace {

using namespace PortOverlayState;

bool sCheated = false; // since the game was loaded
std::unique_ptr< PortGuestMemory::Ram > sRam;
std::unique_ptr< PortRetroAch::Client > sClient;
PortGuestMemory::Snapshot sSnapshot;
bool sUnknown = false; // a condition read something Ram doesn't have
std::deque< Notice > sNotices;

// The headset's line.
std::string Line(const PortRetroAch::Event& event) {
  switch (event.kind) {
  case PortRetroAch::kEvent_Challenge:
    return "Challenge: " + event.title;
  case PortRetroAch::kEvent_ChallengeOver:
    return "Challenge over: " + event.title;
  case PortRetroAch::kEvent_Progress:
    return event.title + ": " + event.progress;
  default:
    return "Achievement: " + event.title;
  }
}

void Notify(const Notice& notice) {
  if (PortVr::OpenXRIsRunning()) {
    PortNoteToast::Show(Line(notice.event)); // the overlay isn't there
    return;
  }
  // Counts move often: only the last one waits.
  if (notice.event.kind == PortRetroAch::kEvent_Progress) {
    std::erase_if(sNotices, [](const Notice& other) { return other.event.kind == PortRetroAch::kEvent_Progress; });
  }
  // What's earned goes ahead of the rest.
  auto at = sNotices.end();
  if (notice.event.kind == PortRetroAch::kEvent_Unlocked) {
    at = std::find_if(sNotices.begin(), sNotices.end(),
                      [](const Notice& other) { return other.event.kind != PortRetroAch::kEvent_Unlocked; });
  }
  sNotices.insert(at, notice);
}

// A shuffled game hands items out in another order, and Original experience adds nothing. Nor does
// a game cheated in.
bool Active() {
  return PortOverlay::Achievements() && !PortRandomizer::Enabled() && !CheatUsed();
}

} // namespace

void OnGameLoaded() {
  sCheated = false;
  if (sClient != nullptr) {
    sClient->Reset(); // what the game holds changed at once
  }
}

void OnStateLoaded() {
  if (sClient != nullptr) {
    sClient->Reset();
  }
}

void NoteCheat() {
  if (!sCheated && PortOverlay::Achievements()) {
    PortLog::Write("[achievements] a cheat was used: none until a game is loaded\n");
  }
  sCheated = true;
}

bool CheatUsed() {
  if (!sCheated && PortOverlay::CheatsOn()) {
    NoteCheat();
  }
  return sCheated;
}

PortRetroAch::Client* Client() { return sClient.get(); }

const char* Unsupported() {
  if (sRam != nullptr && !sRam->Supported()) {
    return "This version can show the list, but can't earn them yet: nothing is sent.";
  }
  return sUnknown ? "RetroAchievements changed the set, and this version can't follow it. Update the game." : "";
}

void Tick() {
  if (!PortOverlay::Achievements() || PortVrHost::UserFolder().empty()) {
    return; // nothing is evaluated or sent
  }
  if (sClient == nullptr) {
    std::array< uint8_t, 8 > id = {};
    const std::string error = PortDiscVerify::ReadDiscHeader(PortDiscVerify::ImagePath(), id.data());
    if (!error.empty()) {
      PortLog::Write("[achievements] %s\n", error.c_str());
    }
    sRam = std::make_unique< PortGuestMemory::Ram >();
    sRam->SetDisc(id);
    sClient = std::make_unique< PortRetroAch::Client >(PortRetroAch::MakeHost(
        [](uint32_t address, uint8_t* out, uint32_t size) { return sRam->Read(address, out, size); },
        PortVrHost::UserFolder()));
  }
  sClient->SetModes(sAchievementEncore, sAchievementSpectator || !sRam->Supported());
  const bool active = Active() && sRam->Supported() && !sUnknown;
  if (active && sClient->GetStatus().game) {
    PortGuestMemory::Capture(sSnapshot);
    sRam->Write(sSnapshot);
  }
  sClient->Frame(active);
  if (!sUnknown && sRam->Unknown() != 0) {
    sUnknown = true;
    PortLog::Write("[achievements] the set reads %06x, which isn't known here\n", sRam->Unknown());
  }
  PortRetroAch::Event event;
  while (sClient->TakeEvent(event)) {
    if (event.kind == PortRetroAch::kEvent_Unlocked || sAchievementReminder != PortOverlay::kAchievementReminder_Off) {
      Notify({event, false});
    }
  }
}

Notice Sample(PortRetroAch::EEvent kind) {
  Notice notice;
  notice.sample = true;
  notice.event.title = "Title of the achievement";
  notice.event.description = "What it is earned for.";
  notice.event.points = 5;
  if (sClient != nullptr) {
    for (const PortRetroAch::Row& row : sClient->List()) {
      notice.event.title = row.title;
      notice.event.description = row.description;
      notice.event.points = row.points;
      notice.event.badge = row.badge;
      if (kind == PortRetroAch::kEvent_Unlocked || row.missable) {
        break;
      }
    }
  }
  notice.event.kind = kind;
  return notice;
}

void ShowSample() { Notify(Sample(PortRetroAch::kEvent_Unlocked)); }

bool ChallengeWaiting(const std::string& title) {
  return std::any_of(sNotices.begin(), sNotices.end(), [&title](const Notice& notice) {
    return notice.event.kind == PortRetroAch::kEvent_Challenge && notice.event.title == title;
  });
}

bool TakeNotice(Notice& out, const Notice* shown) {
  if (sNotices.empty()) {
    return false;
  }
  if (shown != nullptr) {
    const PortRetroAch::Event& now = shown->event;
    const PortRetroAch::Event& next = sNotices.front().event;
    const bool sooner = next.kind == PortRetroAch::kEvent_Unlocked && now.kind != PortRetroAch::kEvent_Unlocked;
    const bool on = next.kind == PortRetroAch::kEvent_Progress && now.kind == next.kind;
    if (!sooner && !on) {
      return false;
    }
  }
  out = sNotices.front();
  sNotices.pop_front();
  return true;
}

} // namespace PortAchievements
