/**
 * File: sleepTracker.h
 *
 * Author: Brad Neuman
 * Created: 2018-08-15
 *
 * Description: Behavior component to track sleep and sleepiness
 *
 * Copyright: Anki, Inc. 2018
 *
 **/

#ifndef __Engine_Components_SleepTracker_H__
#define __Engine_Components_SleepTracker_H__
#pragma once

#include "engine/aiComponent/behaviorComponent/behaviorComponents_fwd.h"
#include "json/json-forwards.h"
#include "util/entityComponent/iDependencyManagedComponent.h"
#include "util/helpers/noncopyable.h"
#include "util/signals/simpleSignal_fwd.h"

namespace Anki {
namespace Vector {

class SleepTracker : public IDependencyManagedComponent<BCComponentID>
                   , public Anki::Util::noncopyable
{
public:
  SleepTracker();
  ~SleepTracker();   // WallyOS: saves the anti-repeat state on a clean shutdown

  virtual void InitDependent( Robot* robot, const BCCompMap& dependentComps ) override;
  virtual void GetInitDependencies( BCCompIDSet& dependencies ) const override {
    dependencies.insert(BCComponentID::RobotInfo);
  }
  virtual void GetUpdateDependencies( BCCompIDSet& dependencies ) const override {
    dependencies.insert(BCComponentID::RobotInfo);
  }
  virtual void UpdateDependent(const BCCompMap& dependentComps) override;

  void SetIsSleeping(bool sleeping);

  // true if the robot has accumulated enough "sleep debt" to want to sleep for at least an hour (if not
  // coming from sleep). If coming from sleep, then remain sleepy until sleep debt goes to zero. Does not take
  // stimulation into account at all.
  bool IsSleepy(bool fromSleep) const;

  // check if local time is within the defined "night time" hours (WallyOS: between bedtime and wake-up time
  // when they are set on wire-pod's robot page)
  bool IsNightTime() const;

  // WallyOS: bedtime and wake-up time (persistent/wally/sleep_times, "HH:MM-HH:MM" in his time zone). True only
  // when they are set, he knows the local time, and it is between bedtime and wake-up time now.
  bool IsBedtime() const;
  bool HasSleepTimes() const { int bedMin = -1, wakeMin = -1; return GetSleepTimes(bedMin, wakeMin); }

  // WallyOS: asleep right now, and how long he has been awake (0 while asleep; counts from engine start
  // if he has not slept yet)
  bool IsAsleep() const { return _asleep; }
  float GetTimeAwake_s() const;

  // Add sleep debt if the current debt is below the provided min. This can be useful to make sure the robot
  // wants to say asleep for at least a certain amount of time
  void EnsureSleepDebtAtLeast(float minDebt_s);

private:

  // "sleep debt" tracking
  float _sleepDebt_s = 0.0f;

  float _nextUpdateTime_s = 0.0f;
  bool _asleep = false;
  Robot* _robot = nullptr;          // WallyOS: for the grumpy mood ticker
  float _nextMoodTick_s = 0.0f;
  float _awakeSince_s = 0.0f;

  std::vector<::Signal::SmartHandle> _eventHandles;

  // WallyOS: bedtime and wake-up time in minutes after midnight (-1: not set), re-read every few seconds
  mutable int _bedtimeMin = -1;
  mutable int _wakeupMin = -1;
  mutable float _nextBedtimeRead_s = -1.0f;
  bool GetSleepTimes(int& bedMin, int& wakeMin) const;

  void PopulateWebVizJson(Json::Value& data) const;
};

}
}


#endif
