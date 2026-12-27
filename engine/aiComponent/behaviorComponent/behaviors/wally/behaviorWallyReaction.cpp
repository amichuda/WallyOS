/**
 * File: behaviorWallyReaction.cpp
 *
 * Description: WallyOS 1.3.5. Ticklish, peekaboo and too hot (see the header).
 **/

#include "engine/aiComponent/behaviorComponent/behaviors/wally/behaviorWallyReaction.h"

#include "clad/robotInterface/messageRobotToEngine.h"
#include "coretech/common/engine/utils/timer.h"
#include "engine/actions/animActions.h"
#include "engine/actions/compoundActions.h"
#include "engine/actions/sayTextAction.h"
#include "engine/aiComponent/behaviorComponent/behaviorExternalInterface/behaviorExternalInterface.h"
#include "engine/aiComponent/behaviorComponent/behaviorExternalInterface/beiRobotInfo.h"
#include "engine/aiComponent/behaviorComponent/behaviors/dispatch/helpers/wallyRecall.h"
#include "engine/components/movementComponent.h"
#include "engine/aiComponent/behaviorComponent/userIntentComponent.h"
#include "engine/components/mics/micComponent.h"
#include "engine/components/mics/micDirectionHistory.h"
#include "engine/components/mics/wallyMicFlags.h"
#include "engine/aiComponent/behaviorComponent/sleepTracker.h"
#include "engine/components/sensors/touchSensorComponent.h"
#include "engine/faceWorld.h"
#include "engine/moodSystem/moodManager.h"
#include "util/logging/logging.h"
#include "util/random/randomGenerator.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Anki {
namespace Vector {

namespace {
  const char* kTriggerKey      = "trigger";
  const char* kAnimNamesKey    = "animNames";
  const char* kSpeakAnimKey    = "speakAnimName";
  const char* kTextsKey        = "texts";
  const char* kRestAnimKey     = "restAnimName";
  const char* kEndAnimKey      = "endAnimName";
  const char* kCooldownKey     = "cooldown_s";
  const char* kGrumpyChanceKey = "grumpyChance";
  const char* kRestMaxKey      = "restMax_s";

  const float kFiredWindow_s   = 1.5f;   // react within this time of the trigger
  // tickle: short touches, several of them close together
  const float kTapMax_s        = 0.45f;
  const float kTapWindow_s     = 2.0f;
  const size_t kTapsNeeded     = 3;
  // peekaboo
  const float kWatchMin_s      = 1.5f;   // he was looking at the face at least this long
  const float kSeenGap_s       = 0.8f;   // shorter gaps still count as seeing it
  const float kHiddenMin_s     = 1.2f;
  const float kHiddenMax_s     = 8.0f;
  const u32   kSeenAge_ms      = 400;
  // too hot (m°C)
  const int   kWarnMargin_mC   = -5000;  // within 5 C of the trip point
  const int   kRearmMargin_mC  = -8000;  // 3 C cooler than that
  const float kHotPoll_s       = 5.0f;
  const float kRestPoll_s      = 2.0f;

  float Now() { return BaseStationTimer::getInstance()->GetCurrentTimeInSeconds(); }

  bool ReadInt(const std::string& path, int& out)
  {
    FILE* fp = fopen(path.c_str(), "r");
    if( fp == nullptr ) { return false; }
    char buf[32] = {0};
    const bool ok = fgets(buf, sizeof(buf), fp) != nullptr;
    fclose(fp);
    if( !ok ) { return false; }
    char* end = nullptr;
    const long v = strtol(buf, &end, 10);
    if( end == buf ) { return false; }
    out = (int)v;
    return true;
  }

  bool ReadLine(const std::string& path, std::string& out)
  {
    FILE* fp = fopen(path.c_str(), "r");
    if( fp == nullptr ) { return false; }
    char buf[64] = {0};
    const bool ok = fgets(buf, sizeof(buf), fp) != nullptr;
    fclose(fp);
    if( !ok ) { return false; }
    out = buf;
    while( !out.empty() && (out.back() == '\n' || out.back() == ' ') ) { out.pop_back(); }
    return true;
  }

  std::string PickAlt(const std::string& entry, Util::RandomGenerator& rng)
  {
    if( entry.find('|') == std::string::npos ) { return entry; }
    std::vector<std::string> alts;
    size_t start = 0, bar;
    while( (bar = entry.find('|', start)) != std::string::npos ) { alts.push_back(entry.substr(start, bar - start)); start = bar + 1; }
    alts.push_back(entry.substr(start));
    return alts[ rng.RandInt( (int)alts.size() ) ];
  }
}

BehaviorWallyReaction::BehaviorWallyReaction(const Json::Value& config)
: ICozmoBehavior(config)
{
  const std::string trig = config.get(kTriggerKey, "tickle").asString();
  if( trig == "peekaboo" )  { _iConfig.trigger = Trigger::Peekaboo; }
  else if( trig == "hot" )  { _iConfig.trigger = Trigger::Hot; }
  else if( trig == "social" ) { _iConfig.trigger = Trigger::Social; }
  else {
    ANKI_VERIFY(trig == "tickle", "BehaviorWallyReaction.BadTrigger", "%s: unknown trigger '%s'", GetDebugLabel().c_str(), trig.c_str());
    _iConfig.trigger = Trigger::Tickle;
  }
  for( const auto& a : config[kAnimNamesKey] ) { _iConfig.animNames.push_back(a.asString()); }
  for( const auto& t : config[kTextsKey] )     { _iConfig.texts.push_back(t.asString()); }
  _iConfig.speakAnimName = config.get(kSpeakAnimKey, "").asString();
  _iConfig.restAnimName  = config.get(kRestAnimKey, "").asString();
  _iConfig.endAnimName   = config.get(kEndAnimKey, "").asString();
  _iConfig.cooldown_s    = config.get(kCooldownKey, _iConfig.cooldown_s).asFloat();
  _iConfig.grumpyChance  = config.get(kGrumpyChanceKey, _iConfig.grumpyChance).asFloat();
  _iConfig.restMax_s     = config.get(kRestMaxKey, _iConfig.restMax_s).asFloat();
  SubscribeToTags(std::set<RobotInterface::RobotToEngineTag>{ RobotInterface::RobotToEngineTag::state });
}

void BehaviorWallyReaction::GetBehaviorJsonKeys(std::set<const char*>& expectedKeys) const
{
  expectedKeys.insert({ kTriggerKey, kAnimNamesKey, kSpeakAnimKey, kTextsKey, kRestAnimKey, kEndAnimKey,
                        kCooldownKey, kGrumpyChanceKey, kRestMaxKey });
}

// ---------------------------------------------------------------------------------------------------------------
// watching (in scope)

void BehaviorWallyReaction::AlwaysHandleInScope(const RobotToEngineEvent& event)
{
  if( event.GetData().GetTag() != RobotInterface::RobotToEngineTag::state || IsActivated() ) {
    return;
  }
  const float now = Now();
  switch( _iConfig.trigger ) {
    case Trigger::Tickle:   UpdateTickle(now);   break;
    case Trigger::Peekaboo: UpdatePeekaboo(now); break;
    case Trigger::Hot:      UpdateHot(now);      break;
    case Trigger::Social:   UpdateSocial(now);   break;
  }
}

void BehaviorWallyReaction::Fired(float now, const char* what)
{
  if( now < _cooldownUntil_s ) {
    return;
  }
  if( _iConfig.trigger != Trigger::Hot ) {
    // a cute one: less likely when he is grumpy
    const float grumpy = GetBEI().GetMoodManager().GetEmotionValue(EmotionType::Grumpy);
    if( grumpy >= 0.4f && GetRNG().RandDbl() >= _iConfig.grumpyChance ) {
      LOG_WARNING("WallyReaction.Grumpy", "%s: %s, but too grumpy (%.2f)", GetDebugLabel().c_str(), what, grumpy);
      return;
    }
  }
  // the hot check fires every 5 s while he stays warm (and can't react at night or in the dark): log it now and then
  if( _iConfig.trigger != Trigger::Hot || _firedLogAt_s < 0.f || (now - _firedLogAt_s) >= 300.f ) {
    LOG_WARNING("WallyReaction.Fired", "%s: %s", GetDebugLabel().c_str(), what);
    _firedLogAt_s = now;
  }
  _firedAt_s = now;
}

namespace {
  uint32_t EngineMs() { return (TimeStamp_t)BaseStationTimer::getInstance()->GetCurrentTimeStamp(); }
}

BehaviorWallyReaction::Context BehaviorWallyReaction::SocialContext(float now) const
{
  if (!_socialOptIn) { return Context::Disabled; }
  if (!_socialEnabled) { return Context::Muted; }
  if (!GetBEI().HasMicComponent() || !GetBEI().HasSleepTracker()) { return Context::Unavailable; }
  if (now < _cooldownUntil_s) { return Context::Cooldown; }
  if (GetBEI().GetSleepTracker().IsAsleep()) { return Context::Asleep; }
  const auto& info = GetBEI().GetRobotInfo();
  const auto& intents = GetBehaviorComp<UserIntentComponent>();
  if (info.GetMoveComponent().IsMoving()) { return Context::Moving; }
  if (intents.IsTriggerWordPending() || intents.IsAnyUserIntentPending() ||
      intents.IsAnyUserIntentActive() || intents.IsCloudStreamOpen() ||
      now - GetBEI().GetMicComponent().GetLastVoiceCommandTime() < 4.f) { return Context::Command; }
  Pose3d pose;
  const auto seen = GetBEI().GetFaceWorld().GetLastObservedFace(pose);
  const auto ts = info.GetLastMsgTimestamp();
  return seen > 0 && ts >= seen && (TimeStamp_t)(ts - seen) < kSeenAge_ms ? Context::Open : Context::NoFace;
}

void BehaviorWallyReaction::UpdateDiagnostics(float now, Context state, const char* gateState)
{
  if (now < _nextDiagnostics_s) { return; }
  const bool enabled = WallyMicFlags::FlagIs("/data/data/com.anki.victor/persistent/wally/social_diagnostics", '1');
  _nextDiagnostics_s = now + (enabled ? 0.5f : 1.f);
  _diagnostics.Enable(enabled);
  const auto remaining = state == Context::Cooldown ? static_cast<uint32_t>(_cooldownUntil_s - now + 0.999f) : 0u;
  _snapshot.Write(_diagnostics.Snapshot(state == Context::Open ? gateState :
                                              SocialDiagnostics::Name(state), remaining));
}

void BehaviorWallyReaction::OnBehaviorDeactivated()
{
  if (_iConfig.trigger == Trigger::Social) { _diagnostics.Finish(); }
}

void BehaviorWallyReaction::OnBehaviorLeftActivatableScope()
{
  if (_iConfig.trigger != Trigger::Social) { return; }
  _diagnostics.Enable(false);
  _snapshot.Write({});
  _nextDiagnostics_s = _nextFlagCheck_s = 0.f;
}

void BehaviorWallyReaction::UpdateSocial(float now)
{
  if (now >= _nextFlagCheck_s) {
    _socialOptIn = WallyMicFlags::GreetingOptIn();
    _socialEnabled = _socialOptIn && WallyMicFlags::Unmuted();
    _nextFlagCheck_s = now + (_socialEnabled ? 0.1f : 1.f);
  }
  const auto context = SocialContext(now);
  if (!GetBEI().HasMicComponent()) {
    UpdateDiagnostics(now, context, "unavailable");
    return;
  }
  auto& gate = GetBEI().GetMicComponent().GetMicDirectionHistory().GetSocialGreeting();
  const uint32_t tick = EngineMs();
  const auto stamp = (TimeStamp_t)GetBEI().GetRobotInfo().GetLastMsgTimestamp();
  _diagnostics.Blocked(gate.TakeOutcome());
  if (context != Context::Open && gate.HasCandidate()) {
    _diagnostics.Blocked(SocialDiagnostics::Name(context));
  }
  gate.Allow(tick, stamp, context == Context::Open);
  UpdateDiagnostics(now, context, gate.State(tick, stamp));
}

bool BehaviorWallyReaction::SocialReady(float now) const
{
  return _socialEnabled && GetBEI().HasMicComponent() &&
         GetBEI().GetMicComponent().GetMicDirectionHistory().GetSocialGreeting().Ready(
           EngineMs(), (TimeStamp_t)GetBEI().GetRobotInfo().GetLastMsgTimestamp()) &&
         SocialContext(now) == Context::Open && WallyMicFlags::SocialEnabled();
}

void BehaviorWallyReaction::UpdateTickle(float now)
{
  const bool pressed = GetBEI().GetTouchSensorComponent().GetIsPressed();
  if( pressed && !_pressed ) {
    _pressStart_s = now;
  } else if( !pressed && _pressed ) {
    if( (now - _pressStart_s) <= kTapMax_s ) {
      _taps.push_back(now);
    } else {
      _taps.clear();   // a long touch is petting, not tickling
    }
  }
  _pressed = pressed;
  while( !_taps.empty() && (now - _taps.front()) > kTapWindow_s ) { _taps.pop_front(); }
  if( _taps.size() >= kTapsNeeded ) {
    _taps.clear();
    Fired(now, "quick taps on his back");
  }
}

void BehaviorWallyReaction::UpdatePeekaboo(float now)
{
  if( (now - _lastPoll_s) < 0.1f ) { return; }
  _lastPoll_s = now;
  const auto& info = GetBEI().GetRobotInfo();
  if( info.GetMoveComponent().IsMoving() ) { _lastMoved_s = now; }

  Pose3d pose;
  const RobotTimeStamp_t seen = GetBEI().GetFaceWorld().GetLastObservedFace(pose);
  const RobotTimeStamp_t ts = info.GetLastMsgTimestamp();
  const bool seenNow = (seen > 0) && (ts >= seen) && ((TimeStamp_t)(ts - seen) < kSeenAge_ms);

  if( seenNow ) {
    if( _hiddenSince_s >= 0.f ) {
      const float gap = now - _hiddenSince_s;
      const bool keptStill = _lastMoved_s < (_hiddenSince_s - 0.3f);
      if( gap >= kHiddenMin_s && gap <= kHiddenMax_s && keptStill ) {
        Fired(now, "the face came back");
      }
      _hiddenSince_s = -1.f;
      _faceSince_s = now;
    }
    if( _faceSince_s < 0.f || (now - _faceLast_s) > kSeenGap_s ) { _faceSince_s = now; }
    _faceLast_s = now;
    return;
  }
  if( _hiddenSince_s < 0.f ) {
    const bool watched = (_faceSince_s >= 0.f) && ((_faceLast_s - _faceSince_s) >= kWatchMin_s);
    if( watched && (now - _faceLast_s) > kSeenGap_s ) {
      if( _lastMoved_s < (_faceLast_s - 0.3f) ) {
        _hiddenSince_s = _faceLast_s;      // gone while he kept still: maybe hiding
      } else {
        _faceSince_s = -1.f;               // he moved: lost it himself
      }
    }
  } else if( (now - _hiddenSince_s) > kHiddenMax_s || _lastMoved_s > _hiddenSince_s ) {
    _hiddenSince_s = -1.f;
    _faceSince_s = -1.f;
  }
}

void BehaviorWallyReaction::FindZones()
{
  _zonesRead = true;
  for( int n = 0; n < 32; ++n ) {
    const std::string dir = "/sys/class/thermal/thermal_zone" + std::to_string(n);
    std::string type;
    if( !ReadLine(dir + "/type", type) ) { continue; }
    if( type.size() < 5 || type.compare(type.size() - 5, 5, "-step") != 0 ) { continue; }
    int trip = 0;
    for( int k = 0; k < 10; ++k ) {
      int t = 0;
      if( ReadInt(dir + "/trip_point_" + std::to_string(k) + "_temp", t) && t > 0 && (trip == 0 || t < trip) ) { trip = t; }
    }
    if( trip <= 0 ) { continue; }
    _zones.push_back({ dir + "/temp", type, trip });
    LOG_WARNING("WallyReaction.HotZone", "%s trip %d C, warns at %d C", type.c_str(), trip / 1000, (trip + kWarnMargin_mC) / 1000);
  }
  if( _zones.empty() ) {
    LOG_WARNING("WallyReaction.HotZone", "no thermal zone with a -step trip point found");
  }
}

int BehaviorWallyReaction::HottestMargin_mC(std::string* which) const
{
  int best = -1000000;
  for( const auto& z : _zones ) {
    int t = 0;
    if( !ReadInt(z.path, t) ) { continue; }
    if( t > 1000000 || t < -50000 ) { continue; }   // nonsense reading
    if( t - z.trip_mC > best ) {
      best = t - z.trip_mC;
      if( which != nullptr ) { *which = z.type + " " + std::to_string(t / 1000) + " C"; }
    }
  }
  return best;
}

void BehaviorWallyReaction::UpdateHot(float now)
{
  if( (now - _lastPoll_s) < kHotPoll_s ) { return; }
  _lastPoll_s = now;
  if( !_zonesRead ) { FindZones(); }
  if( _zones.empty() ) { return; }
  std::string which;
  const int margin = HottestMargin_mC(&which);
  if( !_armed ) {
    if( margin < kRearmMargin_mC ) {
      _armed = true;
      LOG_WARNING("WallyReaction.HotRearmed", "cooled down (%s)", which.c_str());
    }
    return;
  }
  if( margin >= kWarnMargin_mC ) {
    if( _firedAt_s < 0.f || (now - _firedAt_s) > kFiredWindow_s ) {
      Fired(now, which.c_str());
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------

bool BehaviorWallyReaction::WantsToBeActivatedBehavior() const
{
  const float now = Now();
  if( _iConfig.trigger == Trigger::Social ) { return !_iConfig.texts.empty() && SocialReady(now); }
  if( !_recalled ) {
    const float remaining_s = WallyRecall::Remaining_s("wally/" + GetDebugLabel());
    if( remaining_s >= 0.f ) {
      _recalled = true;
      _recalledUntil_s = now + remaining_s;
    }
  }
  if( now < _cooldownUntil_s || now < _recalledUntil_s ) { return false; }
  if( _firedAt_s < 0.f || (now - _firedAt_s) > kFiredWindow_s ) { return false; }
  if( _iConfig.trigger == Trigger::Hot && !_armed ) { return false; }
  return !_iConfig.animNames.empty() || !_iConfig.texts.empty();
}

u8 BehaviorWallyReaction::BodyLock() const
{
  return _onCharger ? (u8)AnimTrackFlag::BODY_TRACK : (u8)AnimTrackFlag::NO_TRACKS;
}

void BehaviorWallyReaction::OnBehaviorActivated()
{
  const float now = Now();
  if (_iConfig.trigger == Trigger::Social) {
    if (!SocialReady(now)) { CancelSelf(); return; }
    auto& gate = GetBEI().GetMicComponent().GetMicDirectionHistory().GetSocialGreeting();
    auto* say = new SayTextAction(_iConfig.texts[GetRNG().RandInt((int)_iConfig.texts.size())]);
    const auto requested = EngineMs();
    auto marker = _diagnostics.Start(gate.DecisionMs(requested), requested);
    if (marker) { say->SetPlaybackObserver([marker]() { *marker = EngineMs(); }); }
    gate.Reset();
    _cooldownUntil_s = now + _iConfig.cooldown_s;
    _activatedAt_s = now;
    DelegateIfInControl(say, [this]() { CancelSelf(); });
    return;
  }
  _firedAt_s = -1.f;
  _cooldownUntil_s = now + _iConfig.cooldown_s;
  WallyRecall::SetRemaining("wally/" + GetDebugLabel(), _iConfig.cooldown_s);
  if( _iConfig.trigger == Trigger::Hot ) { _armed = false; }
  _taps.clear();
  _hiddenSince_s = -1.f;
  _faceSince_s = -1.f;
  _step = 0;
  _resting = false;
  _activatedAt_s = now;
  _onCharger = GetBEI().GetRobotInfo().IsOnChargerPlatform();
  LOG_WARNING("WallyReaction.Start", "%s", GetDebugLabel().c_str());
  PlayNext();
}

void BehaviorWallyReaction::PlayNext()
{
  if( _step >= _iConfig.animNames.size() ) {
    Speak();
    return;
  }
  const std::string name = PickAlt(_iConfig.animNames[_step++], GetRNG());
  DelegateIfInControl(new PlayAnimationAction(name, 1, true, BodyLock()), [this]() { PlayNext(); });
}

void BehaviorWallyReaction::Speak()
{
  if( _iConfig.texts.empty() ) {
    Rest();
    return;
  }
  auto* say = new SayTextAction(_iConfig.texts[ GetRNG().RandInt( (int)_iConfig.texts.size() ) ]);
  if( _iConfig.speakAnimName.empty() ) {
    DelegateIfInControl(say, [this]() { Rest(); });
    return;
  }
  auto* anim = new PlayAnimationAction(PickAlt(_iConfig.speakAnimName, GetRNG()), 1, true, BodyLock());
  DelegateIfInControl(new CompoundActionParallel({ say, anim }), [this]() { Rest(); });
}

void BehaviorWallyReaction::Rest()
{
  if( _iConfig.restAnimName.empty() ) {
    Finish();
    return;
  }
  // stays where he is with a slow, droopy loop until he has cooled down (or restMax_s); voice commands come first
  _resting = true;
  _restUntil_s = Now() + _iConfig.restMax_s;
  _lastPoll_s = -1000.f;
  DelegateIfInControl(new PlayAnimationAction(_iConfig.restAnimName, 0, true, (u8)AnimTrackFlag::BODY_TRACK));
}

void BehaviorWallyReaction::Finish()
{
  _resting = false;
  if( _iConfig.endAnimName.empty() ) {
    CancelSelf();
    return;
  }
  DelegateIfInControl(new PlayAnimationAction(_iConfig.endAnimName, 1, true, BodyLock()), [this]() { CancelSelf(); });
}

void BehaviorWallyReaction::BehaviorUpdate()
{
  if( !IsActivated() ) { return; }
  const float now = Now();
  if (_iConfig.trigger == Trigger::Social) {
    UpdateDiagnostics(now, Context::Open, "replying");
    if (!IsControlDelegated() || now - _activatedAt_s > 3.f || !WallyMicFlags::SocialEnabled()) {
      CancelDelegates(false);
      CancelSelf();
    }
    return;
  }
  // never hold on with nothing to do, and never longer than the clips plus the rest
  if( !IsControlDelegated() || (now - _activatedAt_s) > (_iConfig.restMax_s + 45.f) ) {
    LOG_WARNING("WallyReaction.End", "%s: done after %.1f s", GetDebugLabel().c_str(), now - _activatedAt_s);
    CancelSelf();
    return;
  }
  if( !_resting || (now - _lastPoll_s) < kRestPoll_s ) { return; }
  _lastPoll_s = now;
  std::string which;
  const int margin = HottestMargin_mC(&which);
  if( margin < kWarnMargin_mC - 3000 || now >= _restUntil_s ) {
    LOG_WARNING("WallyReaction.HotRested", "rested %.0f s (%s)", now - (_restUntil_s - _iConfig.restMax_s), which.c_str());
    CancelDelegates(false);
    Finish();
  }
}

} // namespace Vector
} // namespace Anki
